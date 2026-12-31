//
// Copyright (C) 2026 QuasarApp.
// Distributed under the lgplv3 software license, see the accompanying
// Everyone is permitted to copy and distribute verbatim copies
// of this license document, but changing it is not allowed.
//

#include "deployselectortest.h"
#include "configparser.h"
#include "deployconfig.h"
#include "deploycore.h"
#include "distromodule.h"
#include "filemanager.h"
#include "packing.h"
#include "pluginsparser.h"
#include "dependenciesscanner.h"
#include "targetinfo.h"

#include "Params/params.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <memory>

namespace {

/**
 * @brief createParser - creates a ConfigParser with the real dependencies of
 *  the Deploy library (the same way as the other option pipeline tests of the
 *  tool). The dependencies are not used by the option pipeline under test,
 *  but the ConfigParser constructor checks that all the pointers are not
 *  null.
 */
ConfigParser *createParser() {
    static FileManager fileManager;
    static PluginsParser pluginsParser;
    static DependenciesScanner scanner;
    static Packing packing(&fileManager);

    return new ConfigParser(&fileManager, &pluginsParser, &scanner, &packing);
}

/**
 * @brief makeTarget - creates the target with the @a name in the /opt/apps
 *  folder (the key of a target in the config of the tool is the full path of
 *  the target executable).
 */
TargetInfo makeTarget(const QString &name) {
    TargetInfo target;
    target.setPath(QStringLiteral("/opt/apps"));
    target.setName(name);
    target.setPlatform(Unix_x86_64);
    return target;
}

/**
 * @brief writeConfigFile - writes the @a json string into the deploy.json
 *  file of the @a dir folder and returns the path of the file (the
 *  configuration file of the tool, the -confFile option).
 */
QString writeConfigFile(const QString &dir, const QString &json) {
    const QString path = QDir(dir).filePath(QStringLiteral("deploy.json"));

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return {};
    }

    file.write(json.toUtf8());
    file.close();

    return path;
}

// The names of the targets of the default test config.
const QStringList defaultTargets{QStringLiteral("win32"),
                                 QStringLiteral("win64"),
                                 QStringLiteral("win64_gcc"),
                                 QStringLiteral("linux")};

// The names of the packages of the default test config.
const QStringList defaultPackages{QStringLiteral("win32Package"),
                                  QStringLiteral("win64Package"),
                                  QStringLiteral("win64GccPackage"),
                                  QStringLiteral("linuxPackage")};

} // namespace

void DeploySelectorTest::initTestCase() {
    // The QuasarAppUtils::Params object is a process-wide singleton, so the
    // tests must not leak the options between the slots.
    QuasarAppUtils::Params::clearParsedData();
}

void DeploySelectorTest::cleanupTestCase() {
    QuasarAppUtils::Params::clearParsedData();
}

void DeploySelectorTest::addDefaultTargets(ConfigParser &parser) {
    for (const auto &name : defaultTargets) {
        const auto target = makeTarget(name);
        parser._config.targetsEdit().insert(target.fullPath(), target);
    }
}

void DeploySelectorTest::addDefaultPackages(ConfigParser &parser) {
    for (const auto &name : defaultPackages) {
        parser._config.packagesEdit().insert(name, DistroModule{name});
    }
}

TargetInfo DeploySelectorTest::targetOf(ConfigParser &parser, const QString &name) {
    return parser._config.targets().value(QStringLiteral("/opt/apps/") + name);
}

QHash<QString, QString> DeploySelectorTest::targetPackages(const ConfigParser &parser) {
    QHash<QString, QString> result;

    for (auto it = parser._config.targets().cbegin();
         it != parser._config.targets().cend(); ++it) {
        result.insert(QFileInfo(it.key()).fileName(), it.value().getPackage());
    }

    return result;
}

bool DeploySelectorTest::runTargetPipeline(ConfigParser &parser) {
    // The real option pipeline of the tool for the target options: the
    // initPackages method (the -targetPackage option) and the
    // configureTargets method (the -icon, -runScript, -extraDepends,
    // -disableShortCut and -disableRunScript options).
    if (!parser.initPackages()) {
        return false;
    }

    return parser.configureTargets();
}

bool DeploySelectorTest::runPackagePipeline(ConfigParser &parser) {
    // The real option pipeline of the tool for the package options: the
    // initDistroStruct method reads the options with the package selector
    // (the -name, -description, -binOut, -qmlOut, ... options) and it runs
    // the initPackages method too.
    return parser.initDistroStruct();
}

bool DeploySelectorTest::parseConsole(const QStringList &args) {
    // The real command line pipeline of the tool: the main function of the
    // CQtDeployer console tool merges the file arguments of the shell
    // expanded '*' globs back into the single value of the option (the issue
    // #311 manual testing of the PR #928) and parses the
    // command line with the QCommandLineParser based Params::parseParams
    // method with the options table of the DeployCore class and the
    // singleOption list of the deb and the qtifw options (the issue #938)
    // for the flag form of their optional value. The parsed
    // options are stored in the QuasarAppUtils::Params storage that the
    // ConfigParser reads.
    return QuasarAppUtils::Params::parseParams(
                DeployCore::fixShellExpandedGlobs(args),
                DeployCore::avilableOptions(), {},
                QStringList{QStringLiteral("deb"), QStringLiteral("qtifw")});
}

bool DeploySelectorTest::readConfigFile(ConfigParser &parser, const QString &path) {
    // The real configuration file pipeline of the tool: the loadFromFile
    // method of the ConfigParser class reads the JSON keys of the file into
    // the single QuasarAppUtils::Params storage (the same storage that the
    // command line parser fills), so the option pipeline of the tool uses
    // the selectors of the configuration file in the same way as the
    // selectors of the command line.
    return parser.loadFromFile(path);
}

// Case 1 of the review of the PR #928: the user types the selector as the
// value of an argument of the command line.

void DeploySelectorTest::consoleTargetSelector() {
    QuasarAppUtils::Params::clearParsedData();

    std::unique_ptr<ConfigParser> parser{createParser()};
    addDefaultTargets(*parser);

    // The user types the target selector as the value of the -targetPackage
    // argument: the command line is parsed with the real pipeline of the tool
    // (the fixShellExpandedGlobs merge and the QCommandLineParser based
    // Params::parseParams method with the options table of the tool) and the
    // ConfigParser reads the parsed option with the initPackages method (the
    // single DeployConfig::getTargetsListByFilter selector).
    QVERIFY(parseConsole({QStringLiteral("-targetPackage"),
                          QStringLiteral("winPackage;win*,linuxPackage;linux")}));
    QCOMPARE(QuasarAppUtils::Params::getArg("targetPackage"),
             QString("winPackage;win*,linuxPackage;linux"));
    QVERIFY(runTargetPipeline(*parser));

    QVERIFY(parser->_config.packagesEdit().contains("winPackage"));
    QVERIFY(parser->_config.packagesEdit().contains("linuxPackage"));
    QCOMPARE(targetOf(*parser, "win32").getPackage(), QString("winPackage"));
    QCOMPARE(targetOf(*parser, "win64").getPackage(), QString("winPackage"));
    QCOMPARE(targetOf(*parser, "win64_gcc").getPackage(), QString("winPackage"));
    QCOMPARE(targetOf(*parser, "linux").getPackage(), QString("linuxPackage"));

    // A plain selector of the command line is not a substring match anymore
    // (issue #311): it must equal the target name exactly and the comparison
    // is case-insensitive, so the 'WIN32' selector selects only the 'win32'
    // target and the 'win' substring selects nothing.
    QuasarAppUtils::Params::clearParsedData();
    parser = std::unique_ptr<ConfigParser>{createParser()};
    addDefaultTargets(*parser);

    QVERIFY(parseConsole({QStringLiteral("-targetPackage"),
                          QStringLiteral("WinPackage;WIN32,LinPackage;LiNuX")}));
    QVERIFY(runTargetPipeline(*parser));

    QCOMPARE(targetOf(*parser, "win32").getPackage(), QString("WinPackage"));
    QCOMPARE(targetOf(*parser, "linux").getPackage(), QString("LinPackage"));
    QCOMPARE(targetOf(*parser, "win64").getPackage(), QString("Application"));
    QCOMPARE(targetOf(*parser, "win64_gcc").getPackage(), QString("Application"));

    // The selector can be the full path of the target too.
    QuasarAppUtils::Params::clearParsedData();
    parser = std::unique_ptr<ConfigParser>{createParser()};
    addDefaultTargets(*parser);

    QVERIFY(parseConsole({QStringLiteral("-targetPackage"),
                          QStringLiteral("FullPathPackage;/opt/apps/win64_gcc")}));
    QVERIFY(runTargetPipeline(*parser));

    QCOMPARE(targetOf(*parser, "win64_gcc").getPackage(), QString("FullPathPackage"));
    QCOMPARE(targetOf(*parser, "win32").getPackage(), QString("Application"));

    // The same selector is used by the target options of the
    // configureTargets method: the plain 'linux' selector of the -icon
    // option selects only the linux target.
    QuasarAppUtils::Params::clearParsedData();
    parser = std::unique_ptr<ConfigParser>{createParser()};
    addDefaultTargets(*parser);

    QVERIFY(parseConsole({QStringLiteral("-icon"), QStringLiteral("linux;linux.png")}));
    QVERIFY(runTargetPipeline(*parser));

    QCOMPARE(targetOf(*parser, "linux").getIcon(), QString("linux.png"));
    QCOMPARE(targetOf(*parser, "win32").getIcon(),
             QString(":/shared/Distributions/Templates/Icon.png"));
    QCOMPARE(targetOf(*parser, "win64").getIcon(),
             QString(":/shared/Distributions/Templates/Icon.png"));
}

void DeploySelectorTest::consoleTargetSelectorWildcard() {
    QuasarAppUtils::Params::clearParsedData();

    std::unique_ptr<ConfigParser> parser{createParser()};
    addDefaultTargets(*parser);

    // Every argument of the tool that selects a target takes the '*' glob
    // pattern of the issue #311 in a single command line: every '*' matches
    // any sequence of characters (including an empty one), all the other
    // characters are matched literally and the comparison is
    // case-insensitive.
    QVERIFY(parseConsole({QStringLiteral("-targetPackage"),
                          QStringLiteral("winPackage;*gcc*,linuxPackage;linux*"),
                          QStringLiteral("-icon"),
                          QStringLiteral("WIN*;icon.png"),
                          QStringLiteral("-runScript"),
                          QStringLiteral("win*;custom.sh"),
                          QStringLiteral("-extraDepends"),
                          QStringLiteral("*gcc;libssl.so"),
                          QStringLiteral("-disableShortCut"),
                          QStringLiteral("win*"),
                          QStringLiteral("-disableRunScript"),
                          QStringLiteral("linux")}));
    QVERIFY(runTargetPipeline(*parser));

    // The -targetPackage option.
    QCOMPARE(targetOf(*parser, "win64_gcc").getPackage(), QString("winPackage"));
    QCOMPARE(targetOf(*parser, "linux").getPackage(), QString("linuxPackage"));
    QCOMPARE(targetOf(*parser, "win32").getPackage(), QString("Application"));
    QCOMPARE(targetOf(*parser, "win64").getPackage(), QString("Application"));

    // The -icon option.
    QCOMPARE(targetOf(*parser, "win32").getIcon(), QString("icon.png"));
    QCOMPARE(targetOf(*parser, "win64").getIcon(), QString("icon.png"));
    QCOMPARE(targetOf(*parser, "win64_gcc").getIcon(), QString("icon.png"));
    QCOMPARE(targetOf(*parser, "linux").getIcon(),
             QString(":/shared/Distributions/Templates/Icon.png"));

    // The -runScript option.
    QCOMPARE(targetOf(*parser, "win32").getRunScript(), QString("custom.sh"));
    QCOMPARE(targetOf(*parser, "linux").getRunScript(),
             QString(":/Scripts/ScriptsTemplates/linux.sh"));

    // The -extraDepends option.
    QVERIFY(targetOf(*parser, "win64_gcc").getDependncies().contains("libssl.so"));
    QVERIFY(!targetOf(*parser, "win32").getDependncies().contains("libssl.so"));
    QVERIFY(!targetOf(*parser, "linux").getDependncies().contains("libssl.so"));

    // The -disableShortCut option.
    QCOMPARE(targetOf(*parser, "win32").getShortCut(), false);
    QCOMPARE(targetOf(*parser, "win64").getShortCut(), false);
    QCOMPARE(targetOf(*parser, "win64_gcc").getShortCut(), false);
    QCOMPARE(targetOf(*parser, "linux").getShortCut(), true);

    // The -disableRunScript option.
    QCOMPARE(targetOf(*parser, "linux").fEnableRunScript(), false);
    QCOMPARE(targetOf(*parser, "win32").fEnableRunScript(), true);
    QCOMPARE(targetOf(*parser, "win64").fEnableRunScript(), true);
}

void DeploySelectorTest::consoleTargetSelectorRegularExpression() {
    QuasarAppUtils::Params::clearParsedData();

    std::unique_ptr<ConfigParser> parser{createParser()};
    addDefaultTargets(*parser);

    // The user types a regular expression as the value of an argument of the
    // command line. The pattern syntax of the selector of the tool is the
    // '*' glob (issue #311): the regular expression special characters of the
    // selector are escaped with the QRegularExpression::escape method before
    // the match, so they are matched literally ('.' of the selector is a dot,
    // not a "any character" wildcard) and a regular expression selects
    // nothing. The user must write the '*' glob (win*) instead of the regular
    // expression (win.*) or the exact name of the target (win32).

    // The 'win.*' regular expression: the '.' is a literal dot, so no target
    // of the config matches it and the package is not created (the tool
    // prints the "no matches were found for this pattern" warning).
    QVERIFY(parseConsole({QStringLiteral("-targetPackage"),
                          QStringLiteral("winPackage;win.*")}));
    QVERIFY(runTargetPipeline(*parser));

    QVERIFY(!parser->_config.packagesEdit().contains("winPackage"));
    QCOMPARE(targetOf(*parser, "win32").getPackage(), QString("Application"));
    QCOMPARE(targetOf(*parser, "win64").getPackage(), QString("Application"));
    QCOMPARE(targetOf(*parser, "win64_gcc").getPackage(), QString("Application"));

    // The 'win.64*' regular expression: the literal dot does not match the
    // 'win64' names (a regular expression engine would match them with the
    // "any character" '.' wildcard).
    QuasarAppUtils::Params::clearParsedData();
    parser = std::unique_ptr<ConfigParser>{createParser()};
    addDefaultTargets(*parser);

    QVERIFY(parseConsole({QStringLiteral("-targetPackage"),
                          QStringLiteral("dotPackage;win.64*")}));
    QVERIFY(runTargetPipeline(*parser));

    QVERIFY(!parser->_config.packagesEdit().contains("dotPackage"));
    QCOMPARE(targetOf(*parser, "win64").getPackage(), QString("Application"));

    // The 'win*' glob of the same option selects the three win targets.
    QuasarAppUtils::Params::clearParsedData();
    parser = std::unique_ptr<ConfigParser>{createParser()};
    addDefaultTargets(*parser);

    QVERIFY(parseConsole({QStringLiteral("-targetPackage"),
                          QStringLiteral("globPackage;win*")}));
    QVERIFY(runTargetPipeline(*parser));

    QCOMPARE(targetOf(*parser, "win32").getPackage(), QString("globPackage"));
    QCOMPARE(targetOf(*parser, "win64").getPackage(), QString("globPackage"));
    QCOMPARE(targetOf(*parser, "win64_gcc").getPackage(), QString("globPackage"));
    QCOMPARE(targetOf(*parser, "linux").getPackage(), QString("Application"));

    // A regular expression without the '*' character is an exact selector:
    // the 'win\d+', the '^win', the 'win[0-9]+' and the 'win|linux'
    // expressions do not match any target of the config.
    for (const auto &expression : {QStringLiteral("win\\d+"),
                                   QStringLiteral("^win"),
                                   QStringLiteral("win[0-9]+"),
                                   QStringLiteral("win|linux")}) {
        QuasarAppUtils::Params::clearParsedData();
        parser = std::unique_ptr<ConfigParser>{createParser()};
        addDefaultTargets(*parser);

        QVERIFY(parseConsole({QStringLiteral("-targetPackage"),
                              QStringLiteral("regexPackage;") + expression}));
        QVERIFY(runTargetPipeline(*parser));

        QVERIFY(!parser->_config.packagesEdit().contains("regexPackage"));
        QCOMPARE(targetOf(*parser, "win32").getPackage(), QString("Application"));
        QCOMPARE(targetOf(*parser, "linux").getPackage(), QString("Application"));
    }

    // The regular expression of the -icon option selects no target either:
    // no target gets a custom icon.
    QuasarAppUtils::Params::clearParsedData();
    parser = std::unique_ptr<ConfigParser>{createParser()};
    addDefaultTargets(*parser);

    QVERIFY(parseConsole({QStringLiteral("-icon"), QStringLiteral("win.*;icon.png")}));
    QVERIFY(runTargetPipeline(*parser));

    QCOMPARE(targetOf(*parser, "win32").getIcon(),
             QString(":/shared/Distributions/Templates/Icon.png"));
    QCOMPARE(targetOf(*parser, "linux").getIcon(),
             QString(":/shared/Distributions/Templates/Icon.png"));
}

void DeploySelectorTest::consoleTargetSelectorWithoutMatch() {
    QuasarAppUtils::Params::clearParsedData();

    std::unique_ptr<ConfigParser> parser{createParser()};
    addDefaultTargets(*parser);

    // The old 'contains' substring match of the selector is gone (issue
    // #311): the plain 'win' selector of the command line argument must
    // equal the target name exactly, so it selects nothing, the tool prints
    // the "no matches were found for this pattern" warning, the package is
    // not created and all the targets stay in the default package.
    QVERIFY(parseConsole({QStringLiteral("-targetPackage"), QStringLiteral("pkg;win")}));
    QVERIFY(runTargetPipeline(*parser));

    QVERIFY(!parser->_config.packagesEdit().contains("pkg"));
    QCOMPARE(targetOf(*parser, "win32").getPackage(), QString("Application"));
    QCOMPARE(targetOf(*parser, "win64_gcc").getPackage(), QString("Application"));

    // The '*' glob without a match selects nothing too.
    QuasarAppUtils::Params::clearParsedData();
    parser = std::unique_ptr<ConfigParser>{createParser()};
    addDefaultTargets(*parser);

    QVERIFY(parseConsole({QStringLiteral("-targetPackage"), QStringLiteral("pkg;nope*")}));
    QVERIFY(runTargetPipeline(*parser));

    QVERIFY(!parser->_config.packagesEdit().contains("pkg"));
    QCOMPARE(targetOf(*parser, "linux").getPackage(), QString("Application"));

    // The -icon option with a selector without a match changes nothing.
    QuasarAppUtils::Params::clearParsedData();
    parser = std::unique_ptr<ConfigParser>{createParser()};
    addDefaultTargets(*parser);

    QVERIFY(parseConsole({QStringLiteral("-icon"), QStringLiteral("nope*;icon.png")}));
    QVERIFY(runTargetPipeline(*parser));

    QCOMPARE(targetOf(*parser, "win32").getIcon(),
             QString(":/shared/Distributions/Templates/Icon.png"));
    QCOMPARE(targetOf(*parser, "linux").getIcon(),
             QString(":/shared/Distributions/Templates/Icon.png"));
}

void DeploySelectorTest::consolePackageSelector() {
    QuasarAppUtils::Params::clearParsedData();

    std::unique_ptr<ConfigParser> parser{createParser()};
    addDefaultPackages(*parser);

    const auto nameOf = [&parser](const QString &name) {
        return parser->_config.packagesEdit().value(name, DistroModule{name}).name();
    };

    // Case 1 of the review of the PR #928: the user types the package
    // selector as the value of the -name argument of the command line. The
    // initDistroStruct method of the ConfigParser reads the option with the
    // single DeployConfig::getPackagesListByFilter selector: a plain selector
    // must equal the package name exactly (case-insensitive).
    QVERIFY(parseConsole({QStringLiteral("-name"),
                          QStringLiteral("WIN32PACKAGE;Win 32 Name")}));
    QVERIFY(runPackagePipeline(*parser));

    QCOMPARE(nameOf("win32Package"), QString("Win 32 Name"));
    QVERIFY(nameOf("win64Package").isEmpty());
    QVERIFY(nameOf("win64GccPackage").isEmpty());
    QVERIFY(nameOf("linuxPackage").isEmpty());

    // The '*' glob of the -description argument selects all the packages
    // that match the pattern and the other packages stay unchanged.
    QuasarAppUtils::Params::clearParsedData();
    parser = std::unique_ptr<ConfigParser>{createParser()};
    addDefaultPackages(*parser);

    QVERIFY(parseConsole({QStringLiteral("-description"),
                          QStringLiteral("win*Package;Windows Description")}));
    QVERIFY(runPackagePipeline(*parser));

    QCOMPARE(parser->_config.packagesEdit()
                 .value("win32Package", DistroModule{"win32Package"}).description(),
             QString("Windows Description"));
    QCOMPARE(parser->_config.packagesEdit()
                 .value("win64Package", DistroModule{"win64Package"}).description(),
             QString("Windows Description"));
    QCOMPARE(parser->_config.packagesEdit()
                 .value("win64GccPackage", DistroModule{"win64GccPackage"}).description(),
             QString("Windows Description"));
    QVERIFY(parser->_config.packagesEdit()
                .value("linuxPackage", DistroModule{"linuxPackage"}).description().isEmpty());
}

void DeploySelectorTest::consolePackageSelectorRegularExpression() {
    // The user types a regular expression as the value of a package option
    // of the command line: the regular expression special characters of the
    // selector are matched literally, so the expression selects no package
    // and the option is failed (the glob pattern cannot name the package to
    // create and a plain selector without a match is not an on-the-fly
    // package name).
    const auto runWith = [this](const QString &value) {
        QuasarAppUtils::Params::clearParsedData();

        std::unique_ptr<ConfigParser> parser{createParser()};
        addDefaultPackages(*parser);

        const bool result = parseConsole({QStringLiteral("-name"), value}) &&
                runPackagePipeline(*parser);

        const bool renamed = !parser->_config.packagesEdit()
                                     .value("win32Package", DistroModule{"win32Package"})
                                     .name().isEmpty();

        QuasarAppUtils::Params::clearParsedData();
        return qMakePair(result, renamed);
    };

    // The 'win.*Package' regular expression: the literal dot does not match
    // the 'win32Package' name, the glob without a match is a hard error.
    const auto dotExpression = runWith(QStringLiteral("win.*Package;Win Name"));
    QCOMPARE(dotExpression.first, false);
    QCOMPARE(dotExpression.second, false);

    // The '^win' regular expression without the '*' character is an exact
    // selector: it does not match the 'win32Package' name.
    const auto caretExpression = runWith(QStringLiteral("^win;Win Name"));
    QCOMPARE(caretExpression.first, false);
    QCOMPARE(caretExpression.second, false);

    // The 'win\d+' regular expression selects no package either.
    const auto digitsExpression = runWith(QStringLiteral("win\\d+Package;Win Name"));
    QCOMPARE(digitsExpression.first, false);
    QCOMPARE(digitsExpression.second, false);

    // The '*' glob of the same argument selects the three win packages.
    QuasarAppUtils::Params::clearParsedData();

    std::unique_ptr<ConfigParser> parser{createParser()};
    addDefaultPackages(*parser);

    QVERIFY(parseConsole({QStringLiteral("-name"),
                          QStringLiteral("win*Package;Windows Packages")}));
    QVERIFY(runPackagePipeline(*parser));

    QCOMPARE(parser->_config.packagesEdit()
                 .value("win32Package", DistroModule{"win32Package"}).name(),
             QString("Windows Packages"));
    QCOMPARE(parser->_config.packagesEdit()
                 .value("win64GccPackage", DistroModule{"win64GccPackage"}).name(),
             QString("Windows Packages"));
    QVERIFY(parser->_config.packagesEdit()
                .value("linuxPackage", DistroModule{"linuxPackage"}).name().isEmpty());
}

// Case 2 of the review of the PR #928: the user puts the selector into the
// configuration file of the tool (the -confFile option).

void DeploySelectorTest::configFileTargetSelector() {
    QuasarAppUtils::Params::clearParsedData();

    std::unique_ptr<ConfigParser> parser{createParser()};
    addDefaultTargets(*parser);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    // The JSON configuration file of the tool: the target selector is the
    // first element of the value of the targetPackage key (the same format
    // as the command line value of the -targetPackage option).
    const auto path = writeConfigFile(dir.path(), QStringLiteral(R"({
        "targetPackage": [
            ["winPackage", "win*"],
            ["linuxPackage", "linux"]
        ]
    })"));
    QVERIFY(!path.isEmpty());
    QVERIFY(readConfigFile(*parser, path));

    // The loadFromFile method of the ConfigParser class stores the values of
    // the file in the single QuasarAppUtils::Params storage, so the option
    // pipeline of the tool uses the selector of the file in the same way as
    // the selector of the command line.
    QCOMPARE(QuasarAppUtils::Params::getArg("targetPackage"),
             QString("winPackage;win*,linuxPackage;linux"));
    QVERIFY(runTargetPipeline(*parser));

    QVERIFY(parser->_config.packagesEdit().contains("winPackage"));
    QVERIFY(parser->_config.packagesEdit().contains("linuxPackage"));
    QCOMPARE(targetOf(*parser, "win32").getPackage(), QString("winPackage"));
    QCOMPARE(targetOf(*parser, "win64").getPackage(), QString("winPackage"));
    QCOMPARE(targetOf(*parser, "win64_gcc").getPackage(), QString("winPackage"));
    QCOMPARE(targetOf(*parser, "linux").getPackage(), QString("linuxPackage"));

    // The plain selector of the configuration file is not a substring match
    // (issue #311): it must equal the target name exactly (the comparison is
    // case-insensitive) and the selector can be the full path of the target.
    QuasarAppUtils::Params::clearParsedData();
    parser = std::unique_ptr<ConfigParser>{createParser()};
    addDefaultTargets(*parser);

    const auto plainPath = writeConfigFile(dir.path(), QStringLiteral(R"({
        "targetPackage": "WinPackage;WIN32,LinPackage;/opt/apps/win64_gcc"
    })"));
    QVERIFY(!plainPath.isEmpty());
    QVERIFY(readConfigFile(*parser, plainPath));
    QVERIFY(runTargetPipeline(*parser));

    QCOMPARE(targetOf(*parser, "win32").getPackage(), QString("WinPackage"));
    QCOMPARE(targetOf(*parser, "win64_gcc").getPackage(), QString("LinPackage"));
    QCOMPARE(targetOf(*parser, "linux").getPackage(), QString("Application"));

    // The target options of the configureTargets method take the selector of
    // the configuration file too.
    QuasarAppUtils::Params::clearParsedData();
    parser = std::unique_ptr<ConfigParser>{createParser()};
    addDefaultTargets(*parser);

    const auto iconPath = writeConfigFile(dir.path(), QStringLiteral(R"({
        "icon": [["WIN*", "icon.png"]],
        "disableShortCut": "linux"
    })"));
    QVERIFY(!iconPath.isEmpty());
    QVERIFY(readConfigFile(*parser, iconPath));
    QVERIFY(runTargetPipeline(*parser));

    QCOMPARE(targetOf(*parser, "win32").getIcon(), QString("icon.png"));
    QCOMPARE(targetOf(*parser, "win64_gcc").getIcon(), QString("icon.png"));
    QCOMPARE(targetOf(*parser, "linux").getIcon(),
             QString(":/shared/Distributions/Templates/Icon.png"));
    QCOMPARE(targetOf(*parser, "linux").getShortCut(), false);
    QCOMPARE(targetOf(*parser, "win32").getShortCut(), true);
}

void DeploySelectorTest::configFileTargetSelectorRegularExpression() {
    QuasarAppUtils::Params::clearParsedData();

    std::unique_ptr<ConfigParser> parser{createParser()};
    addDefaultTargets(*parser);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    // The user puts a regular expression into the configuration file. The
    // regular expression special characters of the selector are matched
    // literally (they are escaped before the match), so the expressions
    // select no target: the 'win.*' and the 'win.64*' selectors do not match
    // the 'win32', the 'win64' and the 'win64_gcc' targets and no package is
    // created.
    const auto path = writeConfigFile(dir.path(), QStringLiteral(R"({
        "targetPackage": [
            ["winPackage", "win.*"],
            ["dotPackage", "win.64*"],
            ["digitsPackage", "win\\d+"]
        ]
    })"));
    QVERIFY(!path.isEmpty());
    QVERIFY(readConfigFile(*parser, path));
    QVERIFY(runTargetPipeline(*parser));

    QVERIFY(!parser->_config.packagesEdit().contains("winPackage"));
    QVERIFY(!parser->_config.packagesEdit().contains("dotPackage"));
    QVERIFY(!parser->_config.packagesEdit().contains("digitsPackage"));
    QCOMPARE(targetOf(*parser, "win32").getPackage(), QString("Application"));
    QCOMPARE(targetOf(*parser, "win64_gcc").getPackage(), QString("Application"));

    // The '*' glob of the configuration file selects the three win targets.
    QuasarAppUtils::Params::clearParsedData();
    parser = std::unique_ptr<ConfigParser>{createParser()};
    addDefaultTargets(*parser);

    const auto globPath = writeConfigFile(dir.path(), QStringLiteral(R"({
        "targetPackage": [["globPackage", "win*"]]
    })"));
    QVERIFY(!globPath.isEmpty());
    QVERIFY(readConfigFile(*parser, globPath));
    QVERIFY(runTargetPipeline(*parser));

    QCOMPARE(targetOf(*parser, "win32").getPackage(), QString("globPackage"));
    QCOMPARE(targetOf(*parser, "win64").getPackage(), QString("globPackage"));
    QCOMPARE(targetOf(*parser, "win64_gcc").getPackage(), QString("globPackage"));
    QCOMPARE(targetOf(*parser, "linux").getPackage(), QString("Application"));
}

void DeploySelectorTest::configFileTargetSelectorWithoutMatch() {
    QuasarAppUtils::Params::clearParsedData();

    std::unique_ptr<ConfigParser> parser{createParser()};
    addDefaultTargets(*parser);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    // The plain 'win' selector of the configuration file is not a substring
    // match (issue #311) and the 'nope*' glob has no match: no package is
    // created, the tool prints the warnings and all the targets stay in the
    // default package.
    const auto path = writeConfigFile(dir.path(), QStringLiteral(R"({
        "targetPackage": [
            ["pkg", "win"],
            ["globPackage", "nope*"]
        ],
        "icon": [["nope*", "icon.png"]]
    })"));
    QVERIFY(!path.isEmpty());
    QVERIFY(readConfigFile(*parser, path));
    QVERIFY(runTargetPipeline(*parser));

    QVERIFY(!parser->_config.packagesEdit().contains("pkg"));
    QVERIFY(!parser->_config.packagesEdit().contains("globPackage"));
    QCOMPARE(targetOf(*parser, "win32").getPackage(), QString("Application"));
    QCOMPARE(targetOf(*parser, "linux").getPackage(), QString("Application"));
    QCOMPARE(targetOf(*parser, "win32").getIcon(),
             QString(":/shared/Distributions/Templates/Icon.png"));
}

void DeploySelectorTest::configFilePackageSelector() {
    QuasarAppUtils::Params::clearParsedData();

    std::unique_ptr<ConfigParser> parser{createParser()};
    addDefaultPackages(*parser);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    // Case 2 of the review of the PR #928: the user puts the package
    // selectors into the configuration file. The name key takes the plain
    // (exact, case-insensitive) selector and the description key takes the
    // '*' glob pattern: both values are read by the loadFromFile method of
    // the ConfigParser class into the single QuasarAppUtils::Params storage
    // and the initDistroStruct method of the option pipeline uses the single
    // DeployConfig::getPackagesListByFilter selector.
    const auto path = writeConfigFile(dir.path(), QStringLiteral(R"({
        "name": "WIN32PACKAGE;Win 32 Name",
        "description": [["win*Package", "Windows Description"]]
    })"));
    QVERIFY(!path.isEmpty());
    QVERIFY(readConfigFile(*parser, path));
    QVERIFY(runPackagePipeline(*parser));

    QCOMPARE(parser->_config.packagesEdit()
                 .value("win32Package", DistroModule{"win32Package"}).name(),
             QString("Win 32 Name"));
    QCOMPARE(parser->_config.packagesEdit()
                 .value("win32Package", DistroModule{"win32Package"}).description(),
             QString("Windows Description"));
    QCOMPARE(parser->_config.packagesEdit()
                 .value("win64GccPackage", DistroModule{"win64GccPackage"}).description(),
             QString("Windows Description"));
    QVERIFY(parser->_config.packagesEdit()
                .value("win64Package", DistroModule{"win64Package"}).name().isEmpty());
    QVERIFY(parser->_config.packagesEdit()
                .value("linuxPackage", DistroModule{"linuxPackage"}).description().isEmpty());
}

void DeploySelectorTest::configFilePackageSelectorRegularExpression() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    const auto runWith = [&dir](const QString &name) {
        QuasarAppUtils::Params::clearParsedData();

        std::unique_ptr<ConfigParser> parser{createParser()};
        addDefaultPackages(*parser);

        const auto path = writeConfigFile(
                    dir.path(),
                    QStringLiteral(R"({
        "name": "%0"
    })").arg(name));

        if (path.isEmpty()) {
            return qMakePair(false, false);
        }

        if (!parser->loadFromFile(path)) {
            return qMakePair(false, false);
        }

        const bool result = runPackagePipeline(*parser);
        const bool renamed = !parser->_config.packagesEdit()
                                     .value("win32Package", DistroModule{"win32Package"})
                                     .name().isEmpty();

        QuasarAppUtils::Params::clearParsedData();
        return qMakePair(result, renamed);
    };

    // The user puts a regular expression into the configuration file: the
    // regular expression special characters are matched literally, so the
    // expression selects no package and the option is failed.
    const auto dotExpression = runWith(QStringLiteral("win.*Package;Win Name"));
    QCOMPARE(dotExpression.first, false);
    QCOMPARE(dotExpression.second, false);

    const auto caretExpression = runWith(QStringLiteral("^win;Win Name"));
    QCOMPARE(caretExpression.first, false);
    QCOMPARE(caretExpression.second, false);

    // The '*' glob of the configuration file selects the three win packages.
    const auto globExpression = runWith(QStringLiteral("win*Package;Windows Packages"));
    QCOMPARE(globExpression.first, true);
    QCOMPARE(globExpression.second, true);
}

void DeploySelectorTest::consoleAndConfigFileAreEquivalent() {
    // The single selector entry point of the tool: the same selector gives
    // the same result on the command line and in the configuration file.
    // Both channels store the options in the single QuasarAppUtils::Params
    // storage and the option pipeline of the tool reads them with the single
    // DeployConfig::getTargetsListByFilter selector, so the selectors of the
    // command line arguments and of the configuration file are the same
    // selectors (issue #311).
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    const auto path = writeConfigFile(dir.path(), QStringLiteral(R"({
        "targetPackage": [
            ["winPackage", "win*"],
            ["linuxPackage", "linux"]
        ],
        "icon": [["WIN*", "icon.png"]]
    })"));
    QVERIFY(!path.isEmpty());

    const auto iconsOf = [](const ConfigParser &parser) {
        QHash<QString, QString> result;

        for (auto it = parser._config.targets().cbegin();
             it != parser._config.targets().cend(); ++it) {
            result.insert(QFileInfo(it.key()).fileName(), it.value().getIcon());
        }

        return result;
    };

    // The command line channel of the tool.
    QuasarAppUtils::Params::clearParsedData();
    QHash<QString, QString> packagesFromConsole;
    QHash<QString, QString> iconsFromConsole;
    {
        std::unique_ptr<ConfigParser> parser{createParser()};
        addDefaultTargets(*parser);

        QVERIFY(parseConsole({QStringLiteral("-targetPackage"),
                              QStringLiteral("winPackage;win*,linuxPackage;linux"),
                              QStringLiteral("-icon"),
                              QStringLiteral("WIN*;icon.png")}));
        QVERIFY(runTargetPipeline(*parser));

        packagesFromConsole = targetPackages(*parser);
        iconsFromConsole = iconsOf(*parser);
    }

    // The configuration file channel of the tool.
    QuasarAppUtils::Params::clearParsedData();
    QHash<QString, QString> packagesFromConfig;
    QHash<QString, QString> iconsFromConfig;
    {
        std::unique_ptr<ConfigParser> parser{createParser()};
        addDefaultTargets(*parser);

        QVERIFY(readConfigFile(*parser, path));
        QVERIFY(runTargetPipeline(*parser));

        packagesFromConfig = targetPackages(*parser);
        iconsFromConfig = iconsOf(*parser);
    }

    // The selector of the command line argument and the selector of the
    // configuration file select the same targets: the packages and the icons
    // of the two channels are equal.
    QVERIFY(!packagesFromConsole.isEmpty());
    QCOMPARE(packagesFromConsole.size(), defaultTargets.size());
    QCOMPARE(packagesFromConsole, packagesFromConfig);
    QCOMPARE(iconsFromConsole, iconsFromConfig);

    QCOMPARE(packagesFromConsole.value("win32"), QString("winPackage"));
    QCOMPARE(packagesFromConsole.value("win64_gcc"), QString("winPackage"));
    QCOMPARE(packagesFromConsole.value("linux"), QString("linuxPackage"));
    QCOMPARE(iconsFromConsole.value("win32"), QString("icon.png"));
    QCOMPARE(iconsFromConsole.value("win64_gcc"), QString("icon.png"));
    QCOMPARE(iconsFromConsole.value("linux"),
             QString(":/shared/Distributions/Templates/Icon.png"));
}

// Standard stand-alone QTest entry point, see the Qt test tutorial:
// https://doc.qt.io/qt-6/qttestlib-tutorial1-example.html
QTEST_GUILESS_MAIN(DeploySelectorTest)