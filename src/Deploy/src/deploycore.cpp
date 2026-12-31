/*
 * Copyright (C) 2018-2027 QuasarApp.
 * Distributed under the lgplv3 software license, see the accompanying
 * Everyone is permitted to copy and distribute verbatim copies
 * of this license document, but changing it is not allowed.
 */

#include "deploycore.h"
#include "defines.h"
#include "pluginsparser.h"

#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QLibraryInfo>
#include <QProcess>
#include <QCommandLineParser>
#include <QCommandLineOption>
#include <QTextStream>
#include <QVector>
#include <deque>
#include <utility>
#include <configparser.h>
#include <iostream>
#include "Utils/qaplatformutils.h"

#include <LIEF/MachO.hpp>

// The system API of the host platform for the resolution of the path of
// the executable file of the process (the DeployCore::executableDir
// method, the fallback for the processes without the QCoreApplication
// instance, the review of the PR #928).
#ifdef Q_OS_DARWIN
#include <mach-o/dyld.h>
#endif

#ifdef Q_OS_WIN
#include <windows.h>
#else
#include <unistd.h>
#endif

#include <QCoreApplication>

#include <vector>

//QString DeployCore::qtDir = "";
//QStringList DeployCore::extraPaths = QStringList();


DeployConfig* DeployCore::_config = nullptr;

QtModuleEntry DeployCore::qtModuleEntries[] = {
    { QtBluetoothModule, "bluetooth", "QtXBluetooth", nullptr },
    { QtConcurrentModule, "concurrent", "QtXConcurrent", "qtbase" },
    { QtCoreModule, "core", "QtXCore", "qtbase" },
    { QtDeclarativeModule, "declarative", "QtXDeclarative", "qtquick1" },
    { QtDesignerModule, "designer", "QtXDesigner", nullptr },
    { QtDesignerComponents, "designercomponents", "QtXDesignerComponents", nullptr },
    { QtEnginioModule, "enginio", "Enginio", nullptr },
    { QtGamePadModule, "gamepad", "QtXGamepad", nullptr },
    { QtGuiModule, "gui", "QtXGui", "qtbase" },
    { QtHelpModule, "qthelp", "QtXHelp", "qt_help" },
    { QtMultimediaModule, "multimedia", "QtXMultimedia", "qtmultimedia" },
    { QtMultimediaWidgetsModule, "multimediawidgets", "QtXMultimediaWidgets", "qtmultimedia" },
    { QtMultimediaQuickModule, "multimediaquick", "QtXMultimediaQuick_p", "qtmultimedia" },
    { QtNetworkModule, "network", "QtXNetwork", "qtbase" },
    { QtNfcModule, "nfc", "QtXNfc", nullptr },
    { QtOpenGLModule, "opengl", "QtXOpenGL", nullptr },
    { QtOpenGLWidgetsModule, "openglwidgets", "QtXOpenGLWidgets", nullptr },
    { QtPositioningModule, "positioning", "QtXPositioning", nullptr },
    { QtPrintSupportModule, "printsupport", "QtXPrintSupport", nullptr },
    { QtQmlModule, "qml", "QtXQml", "qtdeclarative" },
    { QtQmlToolingModule, "qmltooling", "qmltooling", nullptr },
    { QtQuickModule, "quick", "QtXQuick", "qtdeclarative" },
    { QtQuickParticlesModule, "quickparticles", "QtXQuickParticles", nullptr },
    { QtQuickWidgetsModule, "quickwidgets", "QtXQuickWidgets", nullptr },
    { QtScriptModule, "script", "QtXScript", "qtscript" },
    { QtScriptToolsModule, "scripttools", "QtXScriptTools", "qtscript" },
    { QtSensorsModule, "sensors", "QtXSensors", nullptr },
    { QtSerialPortModule, "serialport", "QtXSerialPort", "qtserialport" },
    { QtSqlModule, "sql", "QtXSql", "qtbase" },
    { QtSvgWidgetsModule, "svgwidgets", "QtXSvgWidgets", nullptr },
    { QtSvgModule, "svg", "QtXSvg", nullptr },
    { QtTestModule, "test", "QtXTest", "qtbase" },
    { QtWebKitModule, "webkit", "QtXWebKit", nullptr },
    { QtWebKitWidgetsModule, "webkitwidgets", "QtXWebKitWidgets", nullptr },
    { QtWebSocketsModule, "websockets", "QtXWebSockets", nullptr },
    { QtWidgetsModule, "widgets", "QtXWidgets", "qtbase" },
    { QtWinExtrasModule, "winextras", "QtXWinExtras", nullptr },
    { QtXmlModule, "xml", "QtXXml", "qtbase" },
    { QtXmlPatternsModule, "xmlpatterns", "QtXXmlPatterns", "qtxmlpatterns" },
    { QtWebEngineCoreModule, "webenginecore", "QtXWebEngineCore", nullptr },
    { QtWebEngineModule, "webengine", "QtXWebEngine", "qtwebengine" },
    { QtWebEngineWidgetsModule, "webenginewidgets", "QtXWebEngineWidgets", nullptr },
    { Qt3DCoreModule, "3dcore", "QtX3DCore", nullptr },
    { Qt3DRendererModule, "3drenderer", "QtX3DRender", nullptr },
    { Qt3DQuickModule, "3dquick", "QtX3DQuick", nullptr },
    { Qt3DQuickRendererModule, "3dquickrenderer", "QtX3DQuickRender", nullptr },
    { Qt3DInputModule, "3dinput", "QtX3DInput", nullptr },
    { Qt3DAnimationModule, "3danimation", "QtX3DAnimation", nullptr },
    { Qt3DExtrasModule, "3dextras", "QtX3DExtras", nullptr },
    { QtLocationModule, "geoservices", "QtXLocation", nullptr },
    { QtWebChannelModule, "webchannel", "QtXWebChannel", nullptr },
    { QtTextToSpeechModule, "texttospeech", "QtXTextToSpeech", nullptr },
    { QtSerialBusModule, "serialbus", "QtXSerialBus", nullptr },
    { QtWebViewModule, "webview", "QtXWebView", nullptr },
    { QtVirtualKeyboard, "virtualkeyboard", "QtXVirtualKeyboard", nullptr },
    { QtShaderToolsModule, "shadertools", "QtXShaderTools", nullptr }
};

DeployCore::QtModule DeployCore::getQtModule(const QString& path) {
    auto Qt = DeployCore::isQtLib(path);

    if (!Qt) {
        return DeployCore::QtModule::NONE;
    }

    int modulesCount = sizeof (qtModuleEntries) / sizeof (QtModuleEntry);

    auto lIbName = QFileInfo(path).fileName();

    for (int i = 0; i < modulesCount; ++i) {
        if (containsModule(qtModuleEntries[i].libraryName, lIbName)) {
            return static_cast<DeployCore::QtModule>(qtModuleEntries[i].module);
        }
    }

    return DeployCore::QtModule::NONE;
}

void DeployCore::addQtModule(DeployCore::QtModule &module, const QString &path) {

    qDebug() << "Current module " + QString::number(module);

    auto mod = getQtModule(path);
    qDebug() << "Add new module from path " + path  +
                                " module value " + QString::number(mod);


    module = static_cast<DeployCore::QtModule>(
                static_cast<quint64>(module) | static_cast<quint64>(mod));


}

bool DeployCore::isGui(DeployCore::QtModule module) {
    DeployCore::QtModule guiModules =
            static_cast<DeployCore::QtModule>(DeployCore::QtGuiModule |
                                              DeployCore::QtOpenGLModule |
                                              DeployCore::QtQmlModule |
                                              DeployCore::QtQuickModule);

    return guiModules & module;
}

LibPriority DeployCore::getLibPriority(const QString &lib) {

    if (!QFileInfo(lib).isFile()) {
        return NotFile;
    }

    if (isQtLib(lib)) {
        return QtLib;
    }

    if (isExtraLib(lib)) {
        return ExtraLib;
    }

    if (isAlienLib(lib)) {
        return AlienLib;
    }

    if (isAllowedLib(lib)) {
        return AllowedLib;
    }

    return SystemLib;
}

bool DeployCore::containsModule(const QString& moduleLibrary, const QString& lib) {
    QRegularExpression erfexp(QString(moduleLibrary).replace("QtX", "Qt[4,5,6]"));
    if (lib.contains(erfexp)) {
        return true;
    }

    // macOS frameworks do not contain the Qt major version in the library
    // name (QtCore.framework instead of libQt6Core.dylib), so the
    // version-less module name is matched as well (issue #166).
    return lib.contains(QString(moduleLibrary).replace("QtX", "Qt"));
}

bool DeployCore::isMacOSFrameworkBinary(const QFileInfo &file) {
    if (!file.isFile() || !file.completeSuffix().isEmpty()) {
        return false;
    }

    auto root = macOSFrameworkRoot(file.absoluteFilePath());
    return !root.isEmpty();
}

std::unique_ptr<LIEF::MachO::FatBinary>
DeployCore::parseMachOFile(const QString &file) {
    QFileInfo info(file);
    if (!info.isFile()) {
        return nullptr;
    }

    // The LIEF magic pre-filter runs before the full file parsing, because
    // the LIEF MachO parser logs an error message for every non Mach-O file
    // and the parsed files are checked in the loops of the dependency scan
    // and the deploy step (issue #166).
    if (!LIEF::MachO::is_macho(info.absoluteFilePath().toStdString())) {
        return nullptr;
    }

    // Full file parsing on the LIEF backend (issue #166). The LIEF MachO
    // parser accepts the thin (32/64-bit, both byte orders) and the
    // fat/fat64 binaries and rejects every other file, so the file suffix
    // is not required. The quick configuration skips the dyld opcode parsing
    // that is not needed - the load commands are always parsed.
    return LIEF::MachO::Parser::parse(
                info.absoluteFilePath().toStdString(),
                LIEF::MachO::ParserConfig::quick());
}

bool DeployCore::isMacOBinary(const LIEF::MachO::FatBinary *binary) {
    if (binary == nullptr || binary->empty()) {
        return false;
    }

    // LIEF 1.0.0 keeps a slice in the parse result even when its header
    // could not be read (truncated file) - such slices have an UNKNOWN
    // header magic and the file is not a valid Mach-O binary.
    for (const auto &slice : *binary) {
        if (slice.header().magic() == LIEF::MachO::MACHO_TYPES::UNKNOWN) {
            return false;
        }
    }

    return true;
}

bool DeployCore::isMacOBinary(const QFileInfo &file) {
    return isMacOBinary(parseMachOFile(file.absoluteFilePath()).get());
}

QStringList DeployCore::machORPaths(const LIEF::MachO::FatBinary *binary) {
    QStringList rpaths;
    QSet<QString> seen;

    if (!isMacOBinary(binary)) {
        return rpaths;
    }

    // The parser handles the thin (both byte orders) and the fat/fat64
    // binaries, so the entries are collected from all architecture slices.
    for (const LIEF::MachO::Binary &slice : *binary) {
        // The LIEF accessor is checked first, so this method keeps working
        // without the raw data fallback if a future LIEF release maps
        // LC_RPATH to the real 0x1C01 constant of the macOS ABI.
        for (const LIEF::MachO::RPathCommand &rpath : slice.rpaths()) {
            auto path = QString::fromStdString(rpath.path());
            if (!path.isEmpty() && !seen.contains(path)) {
                seen.insert(path);
                rpaths << path;
            }
        }

        // The LIEF 1.0.0 submodule maps LC_RPATH to 0x8000001C instead of
        // the macOS ABI constant 0x1C01, so the real LC_RPATH commands are
        // parsed as unknown commands. LIEF keeps the raw command bytes in
        // data(), and the path string follows the 8 byte command header in
        // both byte orders, so only the string itself is read here.
        for (const LIEF::MachO::LoadCommand &cmd : slice.commands()) {
            if (!LIEF::MachO::UnknownCommand::classof(&cmd)
                    || static_cast<const LIEF::MachO::UnknownCommand &>(cmd)
                       .original_command() != 0x1C01u) { // LC_RPATH
                continue;
            }

            auto raw = cmd.data();
            if (raw.size() <= 8) {
                continue;
            }

            auto path = QString();
            for (const auto *byte = raw.data() + 8; *byte != 0; ++byte) {
                path.append(static_cast<QChar>(*byte));
            }

            if (!path.isEmpty() && !seen.contains(path)) {
                seen.insert(path);
                rpaths << path;
            }
        }
    }

    return rpaths;
}

QStringList DeployCore::machORPaths(const QString &file) {
    return machORPaths(parseMachOFile(file).get());
}

QString DeployCore::macOSFrameworkRoot(const QString &path) {
    QFileInfo info(path);
    auto full = info.isDir() ? info.absoluteFilePath() : info.absolutePath();

    if (info.isDir() && info.fileName().endsWith(".framework", Qt::CaseSensitive)) {
        return info.absoluteFilePath();
    }

    // Walk up the path components and return the first directory that has
    // the .framework suffix. Works with relative paths (resolved against
    // the current working dir) and with non existing files.
    QDir dir(full);
    while (!dir.isRoot()) {
        if (dir.dirName().endsWith(".framework", Qt::CaseSensitive)) {
            return dir.absolutePath();
        }
        dir.cdUp();
    }

    return {};
}

QString DeployCore::macOSFrameworkBinary(const QString &frameworkDir) {
    QFileInfo fw(frameworkDir);
    if (!fw.isDir() || !fw.fileName().endsWith(".framework", Qt::CaseSensitive)) {
        return {};
    }

    auto baseName = QFileInfo(fw.fileName()).baseName();

    // Prefer the binary of the real version directory (for example A). The
    // Versions/Current symlink points to that directory, but the dyld
    // install names of the Qt frameworks are built from the real version
    // directory (QtCore.framework/Versions/A/QtCore), so the reference that
    // is used for the deployment layout must use the real path (issue #166).
    QDir versions(fw.absoluteFilePath() + "/Versions");
    for (const auto &v : versions.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot
                                                | QDir::System)) {
        if (QFileInfo(v.absoluteFilePath()).isSymLink()) {
            continue;
        }
        auto candidate = v.absoluteFilePath() + "/" + baseName;
        if (QFileInfo(candidate).isFile()) {
            return candidate;
        }
    }

    // Fallback: the Versions/Current symlink (frameworks without a real
    // version directory) or the bundle root itself.
    auto current = fw.absoluteFilePath() + "/Versions/Current/" + baseName;
    if (QFileInfo(current).isFile()) {
        return current;
    }

    auto rootBin = fw.absoluteFilePath() + "/" + baseName;
    if (QFileInfo(rootBin).isFile()) {
        return rootBin;
    }

    return {};
}

QString DeployCore::normalizeMacOSLibName(const QString &name) {
    auto n = name;

    // Remove the dyld specific prefixes.
    static const QStringList dyldPrefixes = {
        "@rpath/", "@loader_path/", "@executable_path/", "@relocated/"
    };
    for (const auto &prefix : dyldPrefixes) {
        if (n.startsWith(prefix, Qt::CaseSensitive)) {
            n = n.mid(prefix.size());
            break;
        }
    }

    // Framework references keep the full Name.framework/... tail,
    // because this is the layout that must exist in the deployed dir.
    auto fwSuffix = n.indexOf(".framework", Qt::CaseSensitive);
    if (fwSuffix != -1) {
        auto start = n.lastIndexOf('/', fwSuffix);
        return n.mid(start + 1);
    }

    // Plain dylibs are referenced by the file name only.
    return QFileInfo(n).fileName();
}

#define C(X) QuasarAppUtils::Params::isEndable(X)
RunMode DeployCore::getMode() {
    if (C("help") || C("h") || C("v") || C("version")) {
        return RunMode::Info;
    }

    if (C("init")) {
        return RunMode::Init;
    }

    if (C("getDefaultTemplate")) {
        return RunMode::Template;
    }

    if (C("bin") || C("extraData")) {
        return RunMode::Deploy;
    }

    if (C("clear") || C("force-clear")) {
        return RunMode::Clear;
    }

    return RunMode::Info;
}

QList<QCommandLineOption> DeployCore::avilableOptions() {
    // The options table of the tool is the QCommandLineOption list: the
    // updated QuasarAppLib submodule (issue #931) describes the available
    // options with the standard Qt QCommandLineOption class (the
    // QuasarAppUtils::OptionData class and the OptionsDataList type are
    // removed from the library), so this method returns the
    // QList<QCommandLineOption> that the QuasarAppUtils::Params::parseParams
    // method takes for the command line parsing and that the DeployCore::help
    // method uses for the help page generation.
    //
    // The makeOption helper builds one QCommandLineOption from the fields of
    // the old OptionData: the leading dash of the option names is stripped
    // (the QCommandLineOption names must not start with a dash and the
    // Params class accepts the single dash form of the name as well), the
    // example of the option is folded into the description (the
    // QCommandLineOption class has no example field) and the arguments field
    // of the OptionData is the value name of the option. An option with the
    // empty value name is a boolean option (a flag of the QCommandLineParser):
    // the boolean options of the CQtDeployer command line are used as the
    // bare (the positional) tokens and the dashed form of the name works as
    // the flag too.
    auto makeOption = [](const QStringList &names,
                         const QString &description,
                         const QString &example,
                         const QString &arguments) {
        QStringList cleanNames;
        for (const QString &rawName : names) {
            const QString name = rawName.startsWith(QLatin1Char('-'))
                                     ? rawName.mid(1)
                                     : rawName;
            if (!name.isEmpty() && !cleanNames.contains(name))
                cleanNames.append(name);
        }

        QString desc = description;
        const QString trimmedExample = example.trimmed();
        if (!trimmedExample.isEmpty())
            desc += QLatin1Char(' ') + trimmedExample;

        QString valueName = arguments.trimmed();
        if (valueName.startsWith(QLatin1Char('(')) && valueName.endsWith(QLatin1Char(')')))
            valueName = valueName.mid(1, valueName.size() - 2);

        if (valueName.isEmpty())
            return QCommandLineOption(cleanNames, desc);

        return QCommandLineOption(cleanNames, desc, valueName);
    };

    QList<QCommandLineOption> options;

    options.append(makeOption({"init"},
                              "will initialize cqtdeployer.json file (configuration file).",
                              "'cqtdeployer init' - for initialize base package configuration. "
                              "'cqtdeployer -init multi' - for initialize multi package configuration "
                              "'cqtdeployer -init single' - for initialize singel package configuration",
                              "multi|single"));
    options.append(makeOption({"clear"},
                              "Deletes deployable files of the previous session.", "", ""));
    options.append(makeOption({"force-clear"},
                              "Deletes the destination directory before deployment.", "", ""));
    options.append(makeOption({"noStrip"},
                              "Skips strip step", "", ""));
    options.append(makeOption({"noTranslations"},
                              "Skips the translations files. It doesn't work without qmake.", "", ""));
    options.append(makeOption({"noOverwrite"},
                              "Prevents replacing existing files.", "", ""));
    options.append(makeOption({"noCheckRPATH"},
                              "Disables automatic search of paths to qmake in executable files.", "", ""));
    options.append(makeOption({"noCheckPATH"},
                              "Disables automatic search of paths to qmake in system PATH.", "", ""));
    options.append(makeOption({"noRecursiveiIgnoreEnv"},
                              "Disables recursive ignore for ignoreEnv option.", "", ""));
    options.append(makeOption({"v", "version"},
                              "Shows compiled version", "", ""));
    options.append(makeOption({"h", "help"},
                              "Shows all help. The help page is printed according "
                              "to the rules of the QCommandLineParser class: the "
                              "options list of the help page is the options table "
                              "of the tool (the QCommandLineOption list), the "
                              "boolean options (the bare tokens of the command "
                              "line) are shown without values and the other "
                              "options are shown with their value placeholders.",
                              "", ""));
    options.append(makeOption({"qtifw"},
                              "Create the QIF installer for deployment programm"
                              " You can specify the path to your own installer template.",
                              "Examples: cqtdeployer -qtifw path/to/myCustom/qifw.",
                              "path/to/template"));
    options.append(makeOption({"qifFromSystem"},
                              "force use system binarycreator tool of qif from path or qt", "", ""));
    options.append(makeOption({"zip"},
                              "Create the ZIP arhive for deployment programm", "", ""));
    options.append(makeOption({"appimage"},
                              "Create the AppImage package for deployment programm (issue #898). "
                              "The AppImage packages are created with the appimagetool, which is "
                              "bundled within the CQtDeployer package (the AppImage folder next to "
                              "the executable) or installed on the system (for example the appimage "
                              "package of the Debian distributions). "
                              "This option is available only on the Linux host platforms. "
                              "For more info see documentation page "
                              "https://quasarapp.github.io/CQtDeployer/md/AppImage/",
                              "", ""));
    options.append(makeOption({"deb"},
                              "Create the deb package for deployment programm"
                              " You can specify the path to your own debian template.",
                              " cqtdeployer -deb path/to/myCustom/templates"
                              " Where: the custom path should point to a folder with your packages templates, and template name should match with real package name."
                              " For Exmaple: cqtdeployer -deb path/to/tempalates -name appnameOrPackageName "
                              " path/to/tempalates/appnameOrPackageName/DEBIAN"
                              " To get more information see documentation page "
                              "https://quasarapp.ddns.net:3031/docs/QuasarApp/CQtDeployer/latest/md_md_2en_2DEB.html",
                              "path/to/templates"));
    options.append(makeOption({"dmg"},
                              "Create the DMG package for deployment programm (issue #899). "
                              "The DMG packages are created with the hdiutil tool "
                              "of the macOS system (the same way the deb backend "
                              "uses the dpkg-deb tool of the Linux system). "
                              "The DMG volume contains the deployed package (the "
                              "ready-to-use application), the application icon, "
                              "the README file with the name/description/version/"
                              "publisher of the package and the Applications "
                              "symbolic link of the standard drag-to-install UX. "
                              "The name of the volume is the name of the package "
                              "(the name option), the name of the output file is "
                              "set by the dmgOut option. "
                              "This option is available only on the macOS host "
                              "platforms. "
                              "For more info see documentation page "
                              "https://quasarapp.github.io/CQtDeployer/md/DMG/",
                              "", ""));
    options.append(makeOption({"deploySystem"},
                              "Deploys all libraries."
                              " Not recomendet because there may be conflicts with system libraries"
                              " (on snap version you need to turn on permission)", "", ""));
    options.append(makeOption({"noQt"},
                              "Ignors the error of initialize of a qmake. Use only if your application does not use the qt framework.", "", ""));
    options.append(makeOption({"allowEmptyPackages"},
                              "Allows configure the empty packages.", "", ""));
    options.append(makeOption({"getDefaultTemplate"},
                              "Extracts defaults deb or qtifw templates."
                              " All templates extract into targetDirectory."
                              " For change target directory use the targetDir option.",
                              "cqtdeployer -bin myExecutable getDefaultTemplate qtifw deb.", ""));
    options.append(makeOption({"noHashSum"},
                              "This option disable computation of a packages hash sum", "", ""));

    options.append(makeOption({"bin"},
                              "Files to deploy or folders that contain files to deploy.",
                              "-bin ~/my/project/bin/,~/my/project/bin.exe,~/my/project/runtimeLinking/lib.dll."
                              " For files: These files will be unconditional copied to the destination directory,"
                              " regardless of their format or suffix."
                              " For folders:"
                              " CCQtDeployer will enter these folders and non-recursively copy all executable files to the destination directory."
                              " Then, CQtDeployer will extract all dependencies of the copied files and search dependencies in system environments and libDir paths."
                              "**Note**: If CQtDeployer can't find required file then"
                              " CQtDeployer try find required file in the system PATH enviroment."
                              " The option value supports the '*' glob pattern (issue #311): a value that contains the"
                              " '*' character is expanded to the files and the folders that match the pattern"
                              " (example: -bin 'bin/*.exe'), the shell expansion of the unquoted pattern is merged"
                              " by the tool automatically.",
                              "{list,params}"));

    options.append(makeOption({"binPrefix"},
                              "Sets prefix path for bin option.",
                              "-bin path/MyExecutable is some as -bin MyExecutable -binPrefix path",
                              "{prefixPath}"));

    options.append(makeOption({"confFile"},
                              "The path to the json file with all deployment configurations. Using this file,"
                              " you can add the necessary options, thereby simplifying the command invocation in the console."
                              " However, the parameters in Kansol have a higher priority than in the file."
                              " For more info about this flag see https://github.com/QuasarApp/CQtDeployer/wiki/DeployConfigFileEn",
                              "", "{params}"));

    options.append(makeOption({"qmlDir"},
                              "Sets path to Qml data dir. "
                              "The package name is a package selector: without the '*' character it must equal the package "
                              "name exactly (case-insensitive) and a selector that contains the '*' character is a glob "
                              "pattern that can select several packages (issue #311).",
                              "-qmlDir ~/my/project/qml", "{params}"));

    options.append(makeOption({"qmake"},
                              "Sets path to the qmake executable.",
                              "-qmake ~/Qt/bin/qmake or -qmake ~/Qt/bin/qmake.exe", "{params}"));

    options.append(makeOption({"qtRootDir"},
                              "Sets the root path of the Qt installation. "
                              "CQtDeployer will try to detect the qmake or qmake6 "
                              "executable from this path and use it to parse the Qt "
                              "module locations. If the qmake executable is not found "
                              "the Qt paths are reconstructed from the root path.",
                              "-qtRootDir ~/Qt/6.5.2/gcc_64 or "
                              "-qtRootDir D:/Qt/6.5.2/mingw_64", "{params}"));

    options.append(makeOption({"ignore"},
                              "Sets the list of libs to ignore.",
                              "-ignore libicudata.so.56,libicudata2.so.56", "{list,params}"));

    options.append(makeOption({"ignoreEnv"},
                              "Sets the list of the environment to ignore.",
                              "-ignoreEnv /bad/dir,/my/bad/Dir", "{list,params}"));

    options.append(makeOption({"libDir"},
                              "Sets additional paths for extra libs of an app.",
                              "-libDir ~/myLib,~/newLibs", "{list,params}"));

    options.append(makeOption({"extraLibs"},
                              "Sets the mask of the library name for forced copying.",
                              "\"-extraLibs mySql\" - forces to copy all libraries whose names contain mySql to the project folder."
                              " This option is case-insensitive on Windows and case-sensitive on other platforms."
                              " This option will only search libraries in system environments similar to **deploySystem**.",
                              "{list,params}"));

    options.append(makeOption({"customScript"},
                              "Insert extra code inTo All run script."
                              " This option will be removed into next release cqtdeployer."
                              " Please use the runScript option",
                              "", "{scriptCode}"));

    options.append(makeOption({"recursiveDepth"},
                              "Sets the Depth of recursive search of libs and depth for ignoreEnv option (default 0)",
                              "", "{params}"));

    options.append(makeOption({"installDirQIFW"},
                              "Sets install target directory for installers (by default it is /home path)",
                              "", "{params}"));

    options.append(makeOption({"runScript"},
                              "forces cqtdeployer swap default run script to new from the arguments of option."
                              " This option copy all content from input file and insert all code into runScript.sh or .bat. "
                              "The target is a target selector: without the '*' character it must equal the target name exactly "
                              "(case-insensitive) and a selector that contains the '*' character is a glob pattern that can select "
                              "several targets (issue #311).",
                              "cqtdeployer -runScript \"myTargetMame;path/to/my/myCustomLaunchScript.sh,myTargetSecondMame;path/to/my/mySecondCustomLaunchScript.sh\"",
                              "{list,params}"));

    options.append(makeOption({"platform"},
                              "Force deploy only one selected platforms. "
                              "If this option is enabled then CQtDeployer will deploy only binaries of a selected platform. Supported values: "
                              "[win_x86 win_x86_64 win_arm win_arm64 linux_x86 linux_x86_64 linux_ARM linux_ARM64]",
                              "", "{platforms,list}"));

    options.append(makeOption({"targetPackage"},
                              "Creates a new package and adds 'tar1 and tar2' to it. "
                              "If you want configure the package that do not have any targets use the allowEmptyPackages option. "
                              "The target name is a target selector: without the '*' character it must equal the target name exactly "
                              "(case-insensitive) and a selector that contains the '*' character is a glob pattern that can select "
                              "several targets (issue #311).",
                              "", "{package;tar1,package;tar2}"));

    options.append(makeOption({"qmlOut"},
                              "Sets path to qml out directory. "
                              "The package name is a package selector: without the '*' character it must equal the package "
                              "name exactly (case-insensitive) and a selector that contains the '*' character is a glob "
                              "pattern that can select several packages (issue #311).", "", "{package;path,path}"));

    options.append(makeOption({"libOut"},
                              "Sets path to libraries out directory. "
                              "The package name is a package selector: without the '*' character it must equal the package "
                              "name exactly (case-insensitive) and a selector that contains the '*' character is a glob "
                              "pattern that can select several packages (issue #311).", "", "{package;path,path}"));

    options.append(makeOption({"trOut"},
                              "Sets path to Sets path to translations out directory. "
                              "The package name is a package selector: without the '*' character it must equal the package "
                              "name exactly (case-insensitive) and a selector that contains the '*' character is a glob "
                              "pattern that can select several packages (issue #311).", "", "{package;path,path}"));

    options.append(makeOption({"pluginOut"},
                              "Sets path to plugins out directory. "
                              "The package name is a package selector: without the '*' character it must equal the package "
                              "name exactly (case-insensitive) and a selector that contains the '*' character is a glob "
                              "pattern that can select several packages (issue #311).", "", "{package;path,path}"));

    options.append(makeOption({"binOut"},
                              "Sets path to binary out directory. "
                              "The package name is a package selector: without the '*' character it must equal the package "
                              "name exactly (case-insensitive) and a selector that contains the '*' character is a glob "
                              "pattern that can select several packages (issue #311).", "", "{package;path,path}"));

    options.append(makeOption({"recOut"},
                              "Sets path to recurses out directory. "
                              "The package name is a package selector: without the '*' character it must equal the package "
                              "name exactly (case-insensitive) and a selector that contains the '*' character is a glob "
                              "pattern that can select several packages (issue #311).", "", "{package;path,path}"));

    options.append(makeOption({"extraDataOut"},
                              "Sets path to extra data files out directory. By Default it is root dir of the distribution. "
                              "The package name is a package selector: without the '*' character it must equal the package "
                              "name exactly (case-insensitive) and a selector that contains the '*' character is a glob "
                              "pattern that can select several packages (issue #311).",
                              "", "{package;path,path}"));

    options.append(makeOption({"name"},
                              "Sets name for a package."
                              "If this if you do not specify a package, the value will be assigned to the default package (\"\"). "
                              "The package name is a package selector: without the '*' character it must equal the package "
                              "name exactly (case-insensitive) and a selector that contains the '*' character is a glob "
                              "pattern that can select several packages (issue #311).",
                              "", "{package;val,val}"));

    options.append(makeOption({"description"},
                              "Sets description for a package. "
                              "The package name is a package selector: without the '*' character it must equal the package "
                              "name exactly (case-insensitive) and a selector that contains the '*' character is a glob "
                              "pattern that can select several packages (issue #311).", "", "{package;val,val}"));

    options.append(makeOption({"deployVersion"},
                              "Sets version for a package. "
                              "The package name is a package selector: without the '*' character it must equal the package "
                              "name exactly (case-insensitive) and a selector that contains the '*' character is a glob "
                              "pattern that can select several packages (issue #311).", "", "{package;val,val}"));

    options.append(makeOption({"releaseDate"},
                              "Sets release date for a package. "
                              "The package name is a package selector: without the '*' character it must equal the package "
                              "name exactly (case-insensitive) and a selector that contains the '*' character is a glob "
                              "pattern that can select several packages (issue #311).", "", "{package;val,val}"));

    options.append(makeOption({"publisher"},
                              "Sets publisher for a package. "
                              "The package name is a package selector: without the '*' character it must equal the package "
                              "name exactly (case-insensitive) and a selector that contains the '*' character is a glob "
                              "pattern that can select several packages (issue #311).", "", "{package;val,val}"));

    options.append(makeOption({"homePage"},
                              "Sets the home page url for a package. "
                              "The package name is a package selector: without the '*' character it must equal the package "
                              "name exactly (case-insensitive) and a selector that contains the '*' character is a glob "
                              "pattern that can select several packages (issue #311).", "", "{package;val,val}"));

    options.append(makeOption({"prefix"},
                              "Sets the prefix for the package relatively a target directory. "
                              "The package name is a package selector: without the '*' character it must equal the package "
                              "name exactly (case-insensitive) and a selector that contains the '*' character is a glob "
                              "pattern that can select several packages (issue #311).",
                              "", "{package;val,val}"));

    options.append(makeOption({"extraData"},
                              "Adds the extra files or directories like a target. The selected directory will be copy to the extraDataOut location with save own structure. "
                              "The package name is a package selector: without the '*' character it must equal the package "
                              "name exactly (case-insensitive) and a selector that contains the '*' character is a glob "
                              "pattern that can select several packages (issue #311).",
                              "", "{package;val,val}"));

    options.append(makeOption({"tr"},
                              "Adds qm files into the translations folder. "
                              "The package name is a package selector: without the '*' character it must equal the package "
                              "name exactly (case-insensitive) and a selector that contains the '*' character is a glob "
                              "pattern that can select several packages (issue #311).", "", "{package;val,val}"));

    options.append(makeOption({"license"},
                              "Sets the license file that is inserted into the installer and the deb packages (issue #456). "
                              "The Qt Installer Framework installer (the qtifw option) shows the license as an agreement "
                              "before the installation: the file is copied into the meta directory of the package of the "
                              "installer template and the Licenses element is added to the package.xml of the package. "
                              "The deb packages get the license into the usr/share/doc/<package>/copyright file "
                              "(the standard location of the license text of the Debian policy).",
                              "cqtdeployer -bin myApp -license ./LICENSE.txt qtifw deb",
                              "{path/to/licenseFile}"));

    options.append(makeOption({"icon"},
                              "Sets path to icon for a targets. "
                              "The target is a target selector: without the '*' character it must equal the target name exactly "
                              "(case-insensitive) and a selector that contains the '*' character is a glob pattern that can select "
                              "several targets (issue #311).", "", "{target;val,val}"));

    options.append(makeOption({"disableRunScript"},
                              "Disables a generation of run script for selected targets. "
                              "The target is a target selector: without the '*' character it must equal the target name exactly "
                              "(case-insensitive) and a selector that contains the '*' character is a glob pattern that can select "
                              "several targets (issue #311).", "", "{target;val,val}"));

    options.append(makeOption({"disableShortCut"},
                              "Disables a generation of shortcut for selected targets. "
                              "The target is a target selector: without the '*' character it must equal the target name exactly "
                              "(case-insensitive) and a selector that contains the '*' character is a glob pattern that can select "
                              "several targets (issue #311).", "", "{target;val,val}"));

    options.append(makeOption({"extraDepends"},
                              "Adds extra dependencies for target, if target is skipped then for rest of all targets. "
                              "The target is a target selector: without the '*' character it must equal the target name exactly "
                              "(case-insensitive) and a selector that contains the '*' character is a glob pattern that can select "
                              "several targets (issue #311).",
                              "Example -extraDepends libssl.so (all targets) or -extraDepends myExecutable;libssl.so "
                              "or -extraDepends win*;libssl.so (all the targets that match the 'win*' pattern)",
                              "{target;val,val}"));

    options.append(makeOption({"extraPlugin"},
                              "Sets an additional path to third-party application plug-in. "
                              "The package name is a package selector: without the '*' character it must equal the package "
                              "name exactly (case-insensitive) and a selector that contains the '*' character is a glob "
                              "pattern that can select several packages (issue #311).",
                              "", "{package;val1;val2,SingeleVal}"));

    options.append(makeOption({"enablePlugins"},
                              "Enables additional plugins for distribution. "
                              "The package name is a package selector: without the '*' character it must equal the package "
                              "name exactly (case-insensitive) and a selector that contains the '*' character is a glob "
                              "pattern that can select several packages (issue #311)."
                              " By default disabled next plugins: " + PluginsParser::defaultForbidenPlugins().join(',') + " if you want enable"
                              " it then use '-enablePlugins " + PluginsParser::defaultForbidenPlugins().join(',') + "' option",
                              "", "{package;val1;val2,SingeleVa}"));

    options.append(makeOption({"disablePlugins"},
                              "Disables plugins for distribution. "
                              "The package name is a package selector: without the '*' character it must equal the package "
                              "name exactly (case-insensitive) and a selector that contains the '*' character is a glob "
                              "pattern that can select several packages (issue #311)."
                              "You can disable any plugin of your Qt build, just see the yourQtFolder/plugins forlder for available plugins."
                              " Example if you want disable qxcb plugin: -disablePlugins qxcb."
                              " Note that the name of the plugin is indicated without its extension",
                              "", "{package;val1;val2,SingeleVal}"));

    options.append(makeOption({"qifStyle"},
                              "Sets the path to the CSS style file or sets the default style."
                              " Available styles: quasar, quasarDark",
                              "", "{path/to/style.css}"));

    options.append(makeOption({"qifBanner"},
                              "Sets path to the banner png file.", "", "{path/to/banner.png}"));

    options.append(makeOption({"qifLogo"},
                              "Sets path to the logo png file.", "", "{path/to/logo.png}"));

    options.append(makeOption({"qifOut"},
                              "Sets name of output qifw installer. Note: on Windows, the exe suffix will be added to the installer automatically.",
                              "", "{nameOfOutputInstallerFile}"));

    options.append(makeOption({"qifConfig"},
                              "Sets a custom path to the configure file of the qt ifw installer. By default it is qif/config/config.xml. Note This path sets releative target folder (sets by TargetDir option).",
                              "", "{path/to/config.xml}"));

    options.append(makeOption({"qifPackages"},
                              "Sets a custom path to the packages directories. By default it is qif/packages. Note This path sets releative target folder (sets by TargetDir option).",
                              "", "{path/to/packagesFolder}"));

    options.append(makeOption({"qifResources"},
                              "Sets a custom path to the resources files. By default this option is skipped. Note This path sets releative target folder (sets by TargetDir option).",
                              "", "{path/to/resources1.qrc,path/to/resources2.qrc}"));

    options.append(makeOption({"qifSign"},
                              "Sets the code signing identity of the Qt Installer Framework "
                              "binarycreator (the -s option). Available only on the macOS hosts: "
                              "the generated app bundle of the installer is signed with the "
                              "specified identity (issue #865). The single qifSign option "
                              "without the identity value creates the ad-hoc signature (no "
                              "signing certificate required, issue #908).",
                              "cqtdeployer -bin myApp qtifw -qifSign 'Developer ID Application: "
                              "QuasarApp (ABC1234)'",
                              "{code-signing-identity}"));

    options.append(makeOption({"targetDir"},
                              "Sets target directory(by default it is the path to the first deployable file)",
                              "", "{params}"));

    options.append(makeOption({"qifArchiveFormat"},
                              "Sets the format used when packaging new component data archives."
                              " If you omit this option, the 7z format will be used as a default. ",
                              "", "[7z|zip|tar|tar.gz|tar.bz2|tar.xz]"));

    options.append(makeOption({"binarycreator"},
                              "Sets new binarycreator command.",
                              "cqtdeployer -bin my.exe qifw -binarycreator 'wine path/to/binarycreator.exe'",
                              "{binarycreator command}"));

    options.append(makeOption({"debOut"},
                              "Sets name of the output debian file. This option can be work with multiple packages. "
                              "The package name is a package selector: without the '*' character it must equal the package "
                              "name exactly (case-insensitive) and a selector that contains the '*' character is a glob "
                              "pattern that can select several packages (issue #311).",
                              "", "{package;name}"));

    options.append(makeOption({"installDirDeb"},
                              "Sets install target directory fordebian package (by default it is /opt path). "
                              "The package name is a package selector: without the '*' character it must equal the package "
                              "name exactly (case-insensitive) and a selector that contains the '*' character is a glob "
                              "pattern that can select several packages (issue #311).",
                              "", "{params}"));

    options.append(makeOption({"zipOut"},
                              "Sets name of the output zip arrhive. This option can be work with multiple packages. "
                              "The package name is a package selector: without the '*' character it must equal the package "
                              "name exactly (case-insensitive) and a selector that contains the '*' character is a glob "
                              "pattern that can select several packages (issue #311).",
                              "", "{package;name}"));

    options.append(makeOption({"appimageOut"},
                              "Sets name of the output AppImage file. This option can be work with multiple packages. "
                              "The package name is a package selector: without the '*' character it must equal the package "
                              "name exactly (case-insensitive) and a selector that contains the '*' character is a glob "
                              "pattern that can select several packages (issue #311).",
                              "", "{package;name}"));

    options.append(makeOption({"dmgOut"},
                              "Sets name of the output DMG file. This option can be work with multiple packages. "
                              "The package name is a package selector: without the '*' character it must equal the package "
                              "name exactly (case-insensitive) and a selector that contains the '*' character is a glob "
                              "pattern that can select several packages (issue #311).",
                              "", "{package;name}"));

    return options;
}

QStringList DeployCore::fixShellExpandedGlobs(const QStringList &args) {

    // The names of the options of the tool: every argument of the command
    // line that matches one of the names is an option (the QCommandLineOption
    // names of the options table have no leading dash and the bare token
    // form of the boolean options of the command line is stored with the
    // empty value by the Params::parseParams method of the QuasarAppLib
    // library), the rest of the arguments without the '-' prefix are the
    // file arguments of the shell-expanded globs.
    QSet<QString> knownOptions;

    auto addOptionNames = [&knownOptions](const QList<QCommandLineOption> &list) {
        for (const auto &option : list) {
            // QCommandLineOption::names() returns the list by value, so the
            // names are stored in the local variable first (the
            // std::as_const(option.names()) form does not compile).
            const QStringList names = option.names();
            for (const QString &name : names) {
                knownOptions.insert(name);
            }
        }
    };

    addOptionNames(avilableOptions());
    addOptionNames(QuasarAppUtils::Params::availableArguments());

    auto isKnownOption = [&knownOptions](const QString &arg) {
        return knownOptions.contains(arg) || knownOptions.contains('-' + arg);
    };

    QStringList result;

    // The index of the value argument of the last option in the @a result
    // list. The file argument that is not the option of the tool is merged
    // into this value (the value slot is valid until the next boolean
    // option or the option without the value).
    int valueSlot = -1;

    for (int i = 0; i < args.size(); ++i) {
        const QString &arg = args[i];

        if (!arg.startsWith('-')) {

            if (isKnownOption(arg)) {
                // A boolean option of the tool (the options without the
                // '-' prefix are passed as the single argument).
                result.append(arg);
                valueSlot = -1;
            } else if (valueSlot != -1) {
                // A file argument of the shell-expanded glob: merge it
                // into the value of the option that the file belongs to.
                result[valueSlot] += getSeparator(0) + arg;
            } else {
                // An argument without the known option: keep it as is
                // (the parser of the tool will handle it).
                result.append(arg);
            }

            continue;
        }

        if (arg.contains('=')) {
            // The value is inlined into the option argument (the parser of
            // the tool splits the argument by the '=' separator).
            result.append(arg);
            valueSlot = result.size() - 1;
            continue;
        }

        // A dash option: the parser of the tool takes the next argument
        // (that does not start with the '-' prefix) as its value.
        if (i + 1 < args.size() && !args[i + 1].startsWith('-')) {
            result.append(arg);
            result.append(args[i + 1]);
            valueSlot = result.size() - 1;
            i++;
        } else {
            // The option is passed without the value (the parser of the
            // tool will report the missing argument).
            result.append(arg);
            valueSlot = -1;
        }
    }

    return result;
}

QStringList DeployCore::fixOptionalValueOptions(const QStringList &args) {

    // The optional value options of the tool (issue #938): the deb and the
    // qtifw options create the package with the default template of the tool
    // when the option has no value (the flag form of the command line, the
    // 'cqtdeployer -bin app --noQt --deb --qtifw' command of the issue #938)
    // and with the custom template when the option has the path value
    // ('-deb path/to/templates'). The QCommandLineOption class has no
    // "optional value" mode, so the options are registered in the options
    // table as the value options of the QCommandLineParser (the parser takes
    // the next argument of the command line as the value of them even when
    // the argument is another option, so the '--deb --qtifw' command line
    // stored the '--qtifw' argument as the value of the deb option and the
    // qtifw option was lost), and the flag form of the command line is
    // repaired here: the option token that is not followed by the value is
    // rewritten to the empty value form ('-deb=' / '--deb='), so the
    // QCommandLineParser stores the empty value of the option (the isEndable
    // form of the option, the default template of the package) and the next
    // argument of the command line is parsed as the option. The '-deb=path'
    // and '--deb=path' forms (the inlined value) are not changed: they carry
    // the value already, so they also accept the template paths that start
    // with the '-' character.
    static const QStringList optionalValueOptions{QStringLiteral("deb"),
                                                  QStringLiteral("qtifw")};

    QStringList result;
    result.reserve(args.size());

    for (int i = 0; i < args.size(); ++i) {
        const QString &arg = args.at(i);

        // The option token without the inlined '=' value of the argument
        // (the '-deb', '--deb', '-qtifw' and '--qtifw' forms of the command
        // line; the '-deb=path' and '--deb=path' forms carry the value
        // already and they are not changed).
        const bool isOptionToken = arg.startsWith(QLatin1Char('-')) && arg.size() > 1;
        const bool hasInlinedValue = arg.contains(QLatin1Char('='));

        QString name;
        if (isOptionToken && !hasInlinedValue) {
            name = arg.startsWith(QLatin1String("--")) ? arg.mid(2) : arg.mid(1);
        }

        if (!isOptionToken || hasInlinedValue || !optionalValueOptions.contains(name)) {
            result.append(arg);
            continue;
        }

        // The value of the option is the next argument only when it is
        // present and it is not another option token (the arguments that
        // start with the '-' prefix and the '--' separator of the command
        // line). When the value is missing, the option token is rewritten to
        // the empty value form, so the QCommandLineParser stores the empty
        // value of the option and the next argument is parsed as the option.
        const bool hasValue = (i + 1 < args.size())
                && !args.at(i + 1).startsWith(QLatin1Char('-'));

        result.append(hasValue ? arg : arg + QLatin1Char('='));
    }

    return result;
}

QStringList DeployCore::expandGlob(const QString &pattern) {

    if (!pattern.contains('*')) {
        return {pattern};
    }

    // The pattern is matched against the name of the last path component in
    // the directory of the pattern (in the current working directory when
    // the pattern is a plain file name).
    int dirSeparator = -1;
    for (int i = pattern.size() - 1; i >= 0; --i) {
        if (pattern[i] == '/' || pattern[i] == '\\') {
            dirSeparator = i;
            break;
        }
    }

    QString dirPath = ".";
    QString fileName = pattern;
    if (dirSeparator != -1) {
        dirPath = pattern.left(dirSeparator);
        fileName = pattern.mid(dirSeparator + 1);
    }

    QDir dir(dirPath);
    if (!dir.exists()) {
        return {};
    }

    QStringList matches;
    for (const auto &file : dir.entryList({fileName},
                                          QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot,
                                          QDir::Name)) {
        matches.append(dirPath == "." ? file : dir.filePath(file));
    }

    return matches;
}

QString DeployCore::executableDir() {

    // The QCoreApplication::applicationDirPath method of the Qt (the
    // ready-made Qt solution for the directory of the executable file,
    // the review of the PR #928): the method is used when the
    // QCoreApplication instance of the process is available. The
    // QCoreApplication::instance check is required: for the processes
    // without the instance the applicationDirPath method prints the
    // "Please instantiate the QApplication object first" warning and
    // returns the empty string, and the empty value of the appDir
    // variable of the deploy configuration puts the current working
    // directory (the empty path of the QDir class) into the ignore
    // environment of the deploy and rejects the libDir options that
    // point to the child directories of the working directory.
    if (QCoreApplication::instance()) {
        const QString dir = QCoreApplication::applicationDirPath();
        if (!dir.isEmpty()) {
            return dir;
        }
    }

    // The fallback for the processes without the QCoreApplication
    // instance: the path of the executable file is resolved with the
    // system API of the host platform (the /proc/self/exe link of the
    // Linux, the _NSGetExecutablePath function of the macOS and the
    // GetModuleFileName function of the Windows, the same mechanism of
    // the Params::getCurrentExecutableDir method of the QuasarAppLib
    // library that the parseParams method of the new parser fills).
    QString exePath;

#ifdef Q_OS_WIN
    {
        wchar_t buffer[MAX_PATH] = {};
        const DWORD size = GetModuleFileNameW(nullptr, buffer, MAX_PATH);
        if (size > 0) {
            exePath = QString::fromWCharArray(buffer, int(size));
        }
    }
#elif defined(Q_OS_DARWIN)
    {
        uint32_t size = 0;
        _NSGetExecutablePath(nullptr, &size);
        std::vector<char> buffer(size);
        if (size > 0 && _NSGetExecutablePath(buffer.data(), &size) == 0) {
            exePath = QString::fromUtf8(buffer.data(), int(size));
        }
    }
#else
    {
        char buffer[2048] = {};
        const ssize_t size = readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
        if (size > 0) {
            buffer[size] = '\0';
            exePath = QString::fromUtf8(buffer, int(size));
        }
    }
#endif

    return QFileInfo(exePath).absolutePath();
}

void DeployCore::help() {

    // The help page is printed strictly according to the QCommandLineParser
    // rules (the review of the issue #931): the available options and the
    // help text are generated from the options list - the same
    // QCommandLineOption table (DeployCore::avilableOptions()) that the
    // QuasarAppUtils::Params::parseParams method uses for the command line
    // parsing, merged with the QuasarAppLib base options (the same way as
    // in the parseParams method) - so the help page always matches the real
    // command line behavior. The boolean options (the options with the empty
    // value name) take no value: according to the rules of the
    // QCommandLineParser they are flags, and the boolean options of the
    // CQtDeployer command line are used as the bare (the positional) tokens.
    // The other options take a value and the value name of the option is the
    // placeholder of the value in the help page.
    QCommandLineParser parser;
    // The Usage line of the help text is generated from the executable name
    // of the QCoreApplication arguments: the QCoreApplication instance of the
    // tool is created in the main function (issue #931).
    parser.setApplicationDescription(QString(
            "CQtDeployer version: %1\n"
            "Support for you: If you have any questions or problems with "
            "cqtdeployer you can write to us about the problem on the GitHub "
            "page: https://github.com/QuasarApp/CQtDeployer/issues\n"
            "Support for us: If you liked cqtdeployer, then you can join any "
            "patreon plan of your choice for support us: "
            "https://www.patreon.com/QuasarApp").arg(getAppVersion()));

    // The options list of the QCommandLineParser: the QCommandLineOption
    // objects of the options table merged with the QuasarAppLib base options
    // (the same order as in the parseParams method of the Params class).
    // The QCommandLineParser keeps the added options as pointers, so the
    // option copies are stored in a local deque that stays alive while the
    // parser is in use. The first definition of an option name wins, as in
    // the parseParams method.
    std::deque<QCommandLineOption> optionStorage;
    QSet<QString> addedNames;
    const QList<QCommandLineOption> options =
            avilableOptions() + QuasarAppUtils::Params::availableArguments();
    for (const QCommandLineOption &option : std::as_const(options)) {
        // The QCommandLineOption::names method returns the names by value,
        // so the list is stored in a local variable for the loop.
        const QStringList optionNames = option.names();
        QStringList names;
        for (const QString &rawName : std::as_const(optionNames)) {
            const QString name = rawName.startsWith(QLatin1Char('-'))
                                     ? rawName.mid(1)
                                     : rawName;
            if (name.isEmpty() || addedNames.contains(name) || names.contains(name))
                continue; // the first definition of the name wins
            names.append(name);
        }

        if (names.isEmpty())
            continue;

        QCommandLineOption optionCopy(names, option.description(),
                                      option.valueName());
        if (!parser.addOption(optionCopy))
            continue;

        optionStorage.push_back(std::move(optionCopy));

        for (const QString &name : std::as_const(names))
            addedNames.insert(name);
    }

    QTextStream out(stdout);
    out << parser.helpText();
    out.flush();
}

QStringList DeployCore::extractTranslation(const QSet<QString> &libs) {
    QSet<QString> res;
    const size_t qtModulesCount = sizeof(qtModuleEntries) / sizeof(QtModuleEntry);

    for (const auto &lib: libs) {
        for (size_t i = 0; i < qtModulesCount; ++i) {
            if (containsModule(qtModuleEntries[i].libraryName, lib) && qtModuleEntries[i].translation) {
                res.insert(qtModuleEntries[i].translation);
            }
        }
    }
    return res.values();
}

QString DeployCore::getAppVersion() {
    return CQT_DEPLOYER_VERSION;
}

QString DeployCore::getAppVersionName() {
    if (QuasarAppUtils::PlatformUtils::isSnap()) {
        return "*** Cool Core (snap) ***";
    }
    return "*** Cool Core ***";
}

QString DeployCore::getQtVersion() {
#ifdef QT_VERSION_STR
    return QT_VERSION_STR;
#else
    return "without qt";
#endif
}

void DeployCore::printVersion() {
    std::cout << QString{"CQtDeployer: " + getAppVersion() + " " +  getAppVersionName()}.toStdString() << std::endl;
    std::cout << QString{"Qt: " +  getQtVersion()}.toStdString() << std::endl;
}

bool DeployCore::isExecutable(const QFileInfo& file) {
    auto sufix = file.completeSuffix();
    return sufix.contains("exe", Qt::CaseInsensitive) || sufix.contains("run", Qt::CaseInsensitive) || sufix.isEmpty();
}

bool DeployCore::isContainsArraySeparators(const QString &val, int lastLvl) {
    while (lastLvl) {
        if (val.contains(getSeparator(--lastLvl)))
            return true;
    }

    return false;
}

QString DeployCore::findProcess(const QString &env, const QString& proc, bool ignoreSymLinks) {
    auto list = env.split(DeployCore::getEnvSeparator());

    auto findEntries = QDir::NoDotAndDotDot | QDir::Files | QDir::Hidden;
    if (ignoreSymLinks) {
        findEntries = findEntries | QDir::NoSymLinks;
    }

    for (const auto& path : list) {
        auto files = QDir(path).entryInfoList(findEntries);

        for (const auto& bin : files) {
            if (bin.baseName().compare(proc, DeployCore::getCaseSensitivity()) == 0 && bin.isExecutable()) {
                return bin.absoluteFilePath();
            }
        }
    }

    // working only for the snap version of cqtdeployer ...
    if (QuasarAppUtils::PlatformUtils::isSnap()) {
        for (const auto& path : list) {
            auto files = QDir(QuasarAppUtils::PlatformUtils::transportPathToSnapRoot(path)).
                         entryInfoList(findEntries);

            for (const auto& bin : files) {
                if (bin.baseName().compare(proc, DeployCore::getCaseSensitivity()) == 0) {
                    return bin.absoluteFilePath();
                }
            }
        }
    }

    return "";
}

QString DeployCore::findQmakeInQtRoot(const QString &qtRootDir) {
    QFileInfo rootInfo(qtRootDir);
    if (!rootInfo.isDir()) {
        return "";
    }

    // Qt 5 kits provide the `qmake` executable and Qt 6 kits the `qmake6`
    // executable. On Windows the executables have the .exe suffix
    // (issue #788).
    static const QStringList qmakeNames = {"qmake", "qmake6",
                                           "qmake.exe", "qmake6.exe"};

    // The qmake executable lives in <qtRootDir>/bin. If the given
    // directory has no bin sub-directory, the user most likely passed
    // the bin directory itself, so it is checked as a fallback.
    const QStringList dirs = {rootInfo.absoluteFilePath() + "/bin",
                              rootInfo.absoluteFilePath()};

    for (const auto &dirPath : dirs) {
        QDir dir(dirPath);
        if (!dir.exists()) {
            continue;
        }

        // First pass: executable qmake files (the normal case).
        // Second pass: any regular qmake file (for example a qmake of
        // the snap root FS, that cannot be executed directly).
        for (int pass = 0; pass < 2; ++pass) {
            for (const auto &name : qmakeNames) {
                auto file = QFileInfo(dir.filePath(name));
                if (!file.isFile()) {
                    continue;
                }
                if (pass == 0 && !file.isExecutable()) {
                    continue;
                }
                return file.absoluteFilePath();
            }
        }
    }

    return "";
}

QStringList DeployCore::debugExtensions() {
    // from 6.5 windows version of Qt use a "gebug" extension too.
    return {".debug", ".pdb"};
}

bool DeployCore::isDebugFile(const QString &file) {
    auto debug = debugExtensions();
    for (const auto& debugEx: debug) {
        if (file.contains(debugEx, Qt::CaseInsensitive)) {
            return true;
        }
    }

    return false;
}

int DeployCore::find(const QString &str, const QStringList &list) {
    for (int i = 0 ; i < list.size(); ++i) {
        if (list[i].contains(str))
            return i;
    }
    return -1;
}

bool DeployCore::isLib(const QFileInfo &file) {
    return file.completeSuffix().contains("so", Qt::CaseInsensitive)
            || file.completeSuffix().contains("dll", Qt::CaseInsensitive)
            || file.completeSuffix().contains("dylib", Qt::CaseInsensitive)
            // macOS framework binaries have no suffix
            // (QtCore.framework/Versions/A/QtCore), see issue #166.
            || isMacOSFrameworkBinary(file);
}

MSVCVersion DeployCore::getMSVC(const QString &_qtBin) {
    int res = MSVCVersion::MSVC_Unknown;

    QDir dir = QFileInfo(_qtBin).absoluteFilePath();

    if (!dir.cdUp()) {
        qDebug() << "is not a standard qt repo";
        return static_cast<MSVCVersion>(res);
    }

    auto msvcPath = dir.absolutePath();

    if (!(dir.cdUp() && dir.cdUp())) {
        qDebug() << "is not a standard qt repo";
        return static_cast<MSVCVersion>(res);
    }

    if (!msvcPath.contains("msvc")) {
        qDebug() << "vcredist not defined";
        return static_cast<MSVCVersion>(res);
    }

    auto base = msvcPath.mid(msvcPath.indexOf("msvc"), 11);
    auto version = base.mid(4 , 4);
    auto type = base.right(2);

    if (version == "2013") {
        res |= MSVC_13;
    }
    else if (version == "2015") {
        res |= MSVC_15;
    }
    else if (version == "2017") {
        res |= MSVC_17;
    }
    else if (version == "2019") {
        res |= MSVC_19;
    }
    else if (version == "2022") {
        res |= MSVC_22;
    }

    if (type == "32") {
        res |= MSVC_x32;
    }
    else if (type == "64") {
        res |= MSVC_x64;
    }

    return static_cast<MSVCVersion>(res);
}

QString DeployCore::getVCredist(const QString &_qtbinDir) {
    auto msvc = getMSVC(_qtbinDir);

    if (msvc == MSVCVersion::MSVC_Unknown) {
        return "";
    }

    QDir dir = _qtbinDir;

    if (!(dir.cdUp() && dir.cdUp() && dir.cdUp() && dir.cd("vcredist"))) {
        qDebug() << "vcredist not found!";
        return "";
    }

    auto infoList = dir.entryInfoList(QDir::Files | QDir::NoDotAndDotDot | QDir::Hidden);

    auto name = getMSVCName(msvc);
    auto version = getMSVCVersion(msvc);

    for (const auto &info: infoList) {
        auto file = info.fileName();
        if (file.contains(name, Qt::CaseInsensitive) &&
                file.contains(version, Qt::CaseInsensitive)) {

            return info.absoluteFilePath();
        }
    }

    return "";
}

QString DeployCore::getMSVCName(MSVCVersion msvc) {
    if (msvc & MSVCVersion::MSVC_13) {
        return "msvc2013";
    } else if (msvc & MSVCVersion::MSVC_15) {
        return "msvc2015";
    } else if (msvc & MSVCVersion::MSVC_17) {
        return "msvc2017";
    } else if (msvc & MSVCVersion::MSVC_19) {
        return "msvc2019";
    } else if (msvc & MSVCVersion::MSVC_22) {
        return "msvc2022";
    }

    return "";
}

QString DeployCore::getMSVCVersion(MSVCVersion msvc) {
    if (msvc & MSVCVersion::MSVC_x32) {
        return "x86";
    } else if (msvc & MSVCVersion::MSVC_x64) {
        return "x64";
    }

    return "";
}

QtMajorVersion DeployCore::isQtLib(const QString &lib) {
    QFileInfo info(lib);

    QtMajorVersion isQt = isQtLibName(lib);

    if (_config && !_config->qtDir.isQt(info.absoluteFilePath())) {
        return QtMajorVersion::NoQt;
    }

    return isQt;
}

QtMajorVersion DeployCore::isQtLibName(const QString &lib) {
    QFileInfo info(lib);

    /*
     * Task https://github.com/QuasarApp/CQtDeployer/issues/422
     * All qt libs need to contains the Qt label.
    */
    QtMajorVersion isQt = QtMajorVersion::NoQt;

    if (!isLib(info)) {
        return isQt;
    }

    QString fileName = info.fileName();
    if (fileName.contains("Qt4", getCaseSensitivity(fileName))) {
        isQt = QtMajorVersion::Qt4;
    } else if (fileName.contains("Qt5", getCaseSensitivity(fileName))) {
        isQt = QtMajorVersion::Qt5;
    } else if (fileName.contains("Qt6", getCaseSensitivity(fileName))) {
        isQt = QtMajorVersion::Qt6;
    }

    if (!isQt) {
        // macOS Qt frameworks do not contain the major version in the
        // library name (QtCore.framework instead of libQt6Core.dylib), so
        // the version of the configured Qt installation is used as a
        // fallback (issue #166).
        auto frameworkRoot = macOSFrameworkRoot(info.absoluteFilePath());
        if (!frameworkRoot.isEmpty() && _config &&
            _config->qtDir.getQtVersion() != QtMajorVersion::NoQt) {
            isQt = _config->qtDir.getQtVersion();
        }
    }

    if (isQt && QuasarAppUtils::Params::isEndable("noQt")) {
        return QtMajorVersion::NoQt;
    }

    return isQt;
}

bool DeployCore::isExtraLib(const QString &lib) {
    QFileInfo info(lib);
    return _config->extraPaths.contains(info.absoluteFilePath());
}

bool DeployCore::isAlienLib(const QString &lib) {
    return lib.contains("/opt/", Qt::CaseSensitive) ||
            lib.contains("/PROGRAM FILES", Qt::CaseInsensitive);
}

bool DeployCore::isAllowedLib(const QString &lib) {
    QFileInfo info(lib);
    return _config->allowedPaths.contains(info.absoluteFilePath());
}

QStringList DeployCore::Qt3rdpartyLibs(Platform platform) {

    QStringList result;

    result << QStringList {
              // SQL LIBS
              // See task https://github.com/QuasarApp/CQtDeployer/issues/367
              "libpq",
              "mysqlclient",

              // SLL Libs
              // See task https://github.com/QuasarApp/CQtDeployer/issues/620
              "libcrypto",
              "libssl",
              "libeay32",
              "ssleay32",

};

    if (platform & Platform::Win) {
        result << QStringList {
                  // Qml Gl driver wraper
                  "d3dcompiler_47",
                  "libEGL",
                  "libGLESv2",

                  // gcc runtime libs ow mingw
                  "libgcc_s_seh",
                  "libgcc_s_dw2",
                  "libstdc++",
                  "libwinpthread",

                  // OpenglES libs
                  "opengl32sw",
    };
    }

    if (platform & Platform::Unix) {
        result << QStringList {
                  // Begin  Unicode libs

                  "libicudata",
                  "libicui18n",
                  "libicuio",
                  "libicule",
                  "libiculx",
                  "libicutest",
                  "libicutu",
                  "libicuuc",

                  // End Unicode libs

                  // xcb plugin
                  "libxcb-xinerama",

                  // qt GUI
                  "libpng",
                  "libjpeg"
    };
    }

    return result;
}

QString DeployCore::platformToString(Platform platform) {
    int platformVal = 1;
    QString result;

    QHash<int, QString> platformsMap = {
        {Platform::Win32, "win_x86"},
        {Platform::Win64, "win_x86_64"},
        {Platform::Win_ARM_32, "win_arm"},
        {Platform::Win_ARM_64, "win_arm64"},
        {Platform::MinGW_Msvcrt, "MinGW_Msvcrt"},
        {Platform::MinGW_Ucrt, "MinGW_Ucrt"},
        {Platform::MSVC, "MSVC"},
        {Platform::Unix_x86_32, "linux_x86"},
        {Platform::Unix_x86_64, "linux_x86_64"},
        {Platform::Unix_ARM_32, "linux_ARM"},
        {Platform::Unix_ARM_64, "linux_ARM64"},
        {Platform::Mac_X86_64, "mac_x86_64"},
        {Platform::Mac_ARM_64, "mac_arm64"},
        {Platform::WebGl, "WebGl"},
        {Platform::WebRemote, "WebRemote"},
        {Platform::GeneralFile, "GeneralFile"}
    };

    while (platformVal <= Platform::Mac_ARM_64) {

        if (platformVal & platform) {
            result.push_back((result.size()? ", " : "") + platformsMap.value(platformVal, " Unknown"));
        }

        platformVal = platformVal << 1;


    }

    return result;
}

Platform DeployCore::getPlatformFromString(const QString &platformName) {

    if (platformName == "auto") {
        return Platform(0);
    }

    QHash<QString, Platform> platformsMap = {
        {"win_x86", Platform::Win32},
        {"win_x86_64", Platform::Win64},
        {"win_arm", Platform::Win_ARM_32},
        {"win_arm64", Platform::Win_ARM_64},
        {"win_x86_msvcrt", Platform::Win32_MinGW_Msvcrt},
        {"win_x86_64_msvcrt", Platform::Win64_MinGW_Msvcrt},
        {"win_x86_ucrt", Platform::Win32_MinGW_Ucrt},
        {"win_x86_64_ucrt", Platform::Win64_MinGW_Ucrt},
        {"win_x86_msvc", Platform::Win32_MSVC},
        {"win_x86_64_msvc", Platform::Win64_MSVC},
        {"linux_x86", Platform::Unix_x86_32},
        {"linux_x86_64", Platform::Unix_x86_64},
        {"linux_ARM", Platform::Unix_ARM_32},
        {"linux_ARM64", Platform::Unix_ARM_64},
        {"mac_x86_64", Platform::Mac_X86_64},
        {"mac_arm64", Platform::Mac_ARM_64},
        {"WebGl", Platform::WebGl},
        {"WebRemote", Platform::WebRemote},
        {"GeneralFile", Platform::GeneralFile}
    };

    return platformsMap.value(platformName, Platform(0));
}

namespace {
    // The concrete platform types that can be the members of the package
    // platform pool. The Platform enum is a bit mask, so the pool is a
    // single Platform type that is a result of the | bit operation over
    // these concrete values (issue #855, #889).
    const Platform packagePoolPlatforms[] = {
        Platform::Win32, Platform::Win64,
        Platform::Win_ARM_32, Platform::Win_ARM_64,
        Platform::Win32_MinGW_Msvcrt, Platform::Win64_MinGW_Msvcrt,
        Platform::Win32_MinGW_Ucrt, Platform::Win64_MinGW_Ucrt,
        Platform::Win32_MSVC, Platform::Win64_MSVC,
        static_cast<Platform>(Platform::Win_ARM_32 | Platform::MinGW_Msvcrt),
        static_cast<Platform>(Platform::Win_ARM_32 | Platform::MinGW_Ucrt),
        static_cast<Platform>(Platform::Win_ARM_32 | Platform::MSVC),
        static_cast<Platform>(Platform::Win_ARM_64 | Platform::MinGW_Msvcrt),
        static_cast<Platform>(Platform::Win_ARM_64 | Platform::MinGW_Ucrt),
        static_cast<Platform>(Platform::Win_ARM_64 | Platform::MSVC),
        Platform::Unix_x86_32, Platform::Unix_x86_64,
        Platform::Unix_ARM_32, Platform::Unix_ARM_64,
        Platform::Mac_X86_64, Platform::Mac_ARM_64,
        Platform::WebGl, Platform::WebRemote,
        Platform::GeneralFile
    };

    // The single platform comparison: the library must be fully compatible
    // with the platform, see issue #870. A plain (non flavored) Windows
    // library is compatible with a flavored platform of the same base
    // platform (issue #889): a library without a MinGW/MSVC runtime marker
    // in its import table (for example the plain C library libzip.dll) has
    // no runtime of its own and runs next to every Windows runtime set of
    // the same bitness, so a dependency that only has a generic candidate
    // must not be dropped by the comparison. Flavored candidates keep the
    // strict exact-match semantics, so a foreign flavored runtime set
    // (issue #870) is never a substitute for the library of the target
    // toolchain.
    bool isPlatformCompatibleSingle(Platform candidate, Platform wanted) {
        if (candidate == wanted) {
            return true;
        }

        const int winBase = Win32 | Win64 | Win_ARM_32 | Win_ARM_64;
        const int winFlavor = MinGW_Msvcrt | MinGW_Ucrt | MSVC;

        return (candidate & ~winBase) == 0 &&   // plain Windows library
               (wanted & winFlavor) != 0 &&      // flavored pool platform
               (wanted & winBase) == candidate;  // same base platform
    }
}

bool DeployCore::isPlatformCompatible(Platform candidate, Platform wanted) {
    // `wanted` is the pool of the platform types of the whole package (app
    // bundle) - a single Platform bit mask (the Platform enum is a bit mask,
    // so the pool is accessed with the & bit operation and grown with the |
    // bit operation, issue #889). The candidate is compatible when it is
    // compatible with at least one platform of the pool; a single platform
    // is just a pool with one element.
    for (const auto &platform : packagePoolPlatforms) {
        if ((wanted & platform) == platform &&
            isPlatformCompatibleSingle(candidate, platform)) {
            return true;
        }
    }

    return false;
}

QChar DeployCore::getSeparator(int lvl) {
    switch (lvl) {
    case 0:  return ',';
    case 1:  return ';';
    default:
        return '\0';
    }
}

char DeployCore::getEnvSeparator() {
#ifdef  Q_OS_UNIX
    return ':';
#else
    return ';';
#endif
}

void DeployCore::printInternalError(const char * function, const char* file, int line ) {
    qCritical() << QString("Internal error ocurred in %0 (%1:%2).").arg(function, file).arg(line);
    qCritical() << QString("If you see this message please create a new issue"
                                        " about this problem on the official github page"
                                        " https://github.com/QuasarApp/CQtDeployer/issues/new/choose. ");
}

QFileInfo DeployCore::findItem(const QString &bin) {
    auto prefixes = QuasarAppUtils::Params::getArg("binPrefix").
            split(DeployCore::getSeparator(0), splitbehavior);

    for (const QString& prefix :std::as_const(prefixes)) {
        QFileInfo info(prefix + "/" + bin);

        if (info.exists()) {
            return info;
        }
    }

    return QFileInfo(bin);
}

Qt::CaseSensitivity DeployCore::getCaseSensitivity(const QString &checkedFile) {

    if (checkedFile.isEmpty()) {
#ifdef Q_OS_WIN
        return Qt::CaseInsensitive;
#else
        return Qt::CaseSensitive;
#endif
    }

    QString sufix = QFileInfo(checkedFile).completeSuffix();
    if (sufix.contains("dll", Qt::CaseInsensitive) ||
            sufix.contains("exe", Qt::CaseInsensitive)) {
        return Qt::CaseInsensitive;
    }

    return Qt::CaseSensitive;
}



QString DeployCore::getPlatformLibPrefix(Platform plarform) {

    if (plarform & Platform::Unix_x86_64) {
        return "x86_64-linux-gnu";
    } else if (plarform & Platform::Unix_ARM_64) {
        return "aarch64-linux-gnu";
    } else if (plarform & Platform::Unix_x86_32) {
        return "x86_32-linux-gnu";
    } else if (plarform & Platform::Unix_ARM_32) {
        return "arm-linux-gnu";
    } else if (plarform & Platform::Win64) {
        return "";
    } else if (plarform & Platform::Win32) {
        return "";
    } else if (plarform & Platform::Win_ARM_64) {
        return "";
    } else if (plarform & Platform::Win_ARM_32) {
        return "";
    } else if (plarform & Platform::Mac) {
        return "";
    }

    // not supported
    return "";
}

int DeployCore::qtVersionToString(QtMajorVersion qtVersion) {
    if (qtVersion & QtMajorVersion::Qt6) {
        return 6;
    } else if (qtVersion & QtMajorVersion::Qt5) {
        return 5;
    } else if (qtVersion & QtMajorVersion::Qt4) {
        return 4;
    }

    return 0;
}

bool DeployCore::isDebianQt(const QString &qtRoot) {
    return qtRoot.contains("/usr/lib/") || qtRoot.contains("/usr/bin");
}

QString DeployCore::systemLibsFolderName() {
    return "systemLibs";
}

QString DeployCore::getLibCoreName(const QFileInfo &info) {
    auto baseName = info.baseName();
    QString result;    if (baseName.left(3) == "lib") {
        result = baseName.mid(3);
    } else {
        result = baseName;
    }

    return result;
}

uint qHash(WinAPI i) {
    return static_cast<uint>(i);
}
