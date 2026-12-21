//
// Copyright (C) 2026 QuasarApp.
// Distributed under the lgplv3 software license, see the accompanying
// Everyone is permitted to copy and distribute verbatim copies
// of this license document, but changing it is not allowed.
//

#ifndef DEPLOYSELECTORTEST_H
#define DEPLOYSELECTORTEST_H

#include <QtTest>

class ConfigParser;
class TargetInfo;

/**
 * @brief The DeploySelectorTest class
 *
 * Tests for the selector of the cqtdeployer tool (issue #311, the review
 * comment of the PR #928 "please rewrite tests for this functionality. we
 * must test next cases: user uses regular expression for in the console as
 * a value of argument, user uses regular expression for the config").
 *
 * The tests run the real input channels of the tool with the real option
 * pipeline of the ConfigParser class (the friend access of the
 * DeploySelectorTest class is declared in the configparser.h):
 *
 *  - the console channel: the command line of the tool (the
 *    DeployCore::fixShellExpandedGlobs merge of the file arguments of the
 *    shell-expanded '*' globs and the QCommandLineParser based
 *    Params::parseParams method with the options table of the DeployCore
 *    class), after that the ConfigParser reads the parsed options with the
 *    initPackages, the configureTargets and the initDistroStruct methods;
 *  - the configuration file channel: the JSON configuration file of the tool
 *    (the -confFile option, the loadFromFile method of the ConfigParser
 *    class), after that the same option pipeline runs.
 *
 * Both channels store the options in the single QuasarAppUtils::Params
 * storage, so the selectors of the tool (the single
 * DeployConfig::getTargetsListByFilter and the single
 * DeployConfig::getPackagesListByFilter entry points) are used for the
 * command line and for the configuration file in the same way.
 *
 * The tested selector semantics (issue #311): a selector that does not
 * contain the '*' character must equal the name of the target (the file name
 * of the target path or the full path) or of the package exactly
 * (case-insensitive), a selector that contains the '*' character is a glob
 * pattern where every '*' matches any sequence of characters, all the other
 * characters of the selector (including the regular expression special
 * characters, they are escaped with the QRegularExpression::escape method)
 * are matched literally and an empty selector selects every target and every
 * package.
 */
class DeploySelectorTest : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase();
    void cleanupTestCase();

    // Case 1 of the review: the user types the selector as the value of an
    // argument of the command line.
    void consoleTargetSelector();
    void consoleTargetSelectorWildcard();
    void consoleTargetSelectorRegularExpression();
    void consoleTargetSelectorWithoutMatch();
    void consolePackageSelector();
    void consolePackageSelectorRegularExpression();

    // Case 2 of the review: the user puts the selector into the
    // configuration file of the tool.
    void configFileTargetSelector();
    void configFileTargetSelectorRegularExpression();
    void configFileTargetSelectorWithoutMatch();
    void configFilePackageSelector();
    void configFilePackageSelectorRegularExpression();

    // The single selector entry point of the tool: the same selector value
    // gives the same result on the command line and in the configuration
    // file.
    void consoleAndConfigFileAreEquivalent();

private:
    /**
     * @brief addDefaultTargets - fills the config of the @a parser with the
     *  win32, win64, win64_gcc and the linux targets (the key of a target is
     *  the full path of the target executable, the same way as in the real
     *  configuration of the tool).
     */
    static void addDefaultTargets(ConfigParser &parser);

    /**
     * @brief addDefaultPackages - fills the config of the @a parser with the
     *  win32Package, win64Package, win64GccPackage and the linuxPackage
     *  packages.
     */
    static void addDefaultPackages(ConfigParser &parser);

    /**
     * @brief targetOf - returns the target with the @a name of the
     *  /opt/apps folder from the config of the @a parser.
     */
    static TargetInfo targetOf(ConfigParser &parser, const QString &name);

    /**
     * @brief targetPackages - returns the map of the target names to the
     *  names of the packages that the targets belong to (the comparison of
     *  the console channel and of the configuration file channel).
     */
    static QHash<QString, QString> targetPackages(const ConfigParser &parser);

    /**
     * @brief runTargetPipeline - runs the real option pipeline of the tool
     *  for the target options (the initPackages method of the -targetPackage
     *  option and the configureTargets method of the -icon, -runScript,
     *  -extraDepends, -disableShortCut and -disableRunScript options).
     */
    static bool runTargetPipeline(ConfigParser &parser);

    /**
     * @brief runPackagePipeline - runs the real option pipeline of the tool
     *  for the package options (the initDistroStruct method of the options
     *  with the package selector: the -name, -description, -binOut, ...
     *  options).
     */
    static bool runPackagePipeline(ConfigParser &parser);

    /**
     * @brief parseConsole - parses the @a args of the command line with the
     *  real command line pipeline of the tool (the main function of the
     *  CQtDeployer console tool).
     */
    static bool parseConsole(const QStringList &args);

    /**
     * @brief readConfigFile - reads the JSON configuration file of the @a
     *  path with the real configuration file pipeline of the tool (the
     *  loadFromFile method of the ConfigParser class).
     */
    static bool readConfigFile(ConfigParser &parser, const QString &path);
};

#endif // DEPLOYSELECTORTEST_H