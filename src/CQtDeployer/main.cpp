/*
 * Copyright (C) 2018-2027 QuasarApp.
 * Distributed under the lgplv3 software license, see the accompanying
 * Everyone is permitted to copy and distribute verbatim copies
 * of this license document, but changing it is not allowed.
 */

#include "deploycore.h"
#include <QCoreApplication>
#include <deploy.h>
#include "Params/params.h"
#include "Utils/qalogger.h"

int main(int argc, char *argv[]) {

    QCoreApplication::setOrganizationName("QuasarApp");
    QCoreApplication::setOrganizationDomain("https://github.com/QuasarApp");
    QCoreApplication::setApplicationName("CQtDeployer");

    // The QCoreApplication instance is required for the help page of the
    // tool: the Usage line of the QCommandLineParser help text is generated
    // from the executable name of the QCoreApplication arguments (issue #931).
    QCoreApplication coreApplication(argc, argv);

    // The command line arguments of the tool (without the name of the
    // executable file). The arguments are captured after the construction
    // of the QCoreApplication instance (the constructor removes the Qt
    // specific options of the argv array of the process).
    QStringList params;
    for (int i = 1; i < argc; ++i) {
        params.append(QString::fromUtf8(argv[i]));
    }

    // The shell expands the unquoted '*' globs of the command line (the
    // '-bin *.deb qif' command of the manual testing of the PR #928) into
    // the separate file arguments before the tool starts, while the list
    // options of the tool expect the single value with the ',' separator,
    // so the file arguments of the shell-expanded glob are merged back into
    // the single value of the option before the parse (the
    // DeployCore::fixShellExpandedGlobs function, issue #311): the
    // 'cqtdeployer -bin *.deb qif' command works the same way as the
    // quoted 'cqtdeployer -bin "*.deb" qif' command (every file of the
    // glob is deployed).
    params = DeployCore::fixShellExpandedGlobs(params);

    // The deb and the qtifw options take an optional value: the path to the
    // custom template of the package (issue #938). The QCommandLineOption
    // class has no "optional value" mode, so the options are registered in
    // the options table as the value options of the QCommandLineParser and
    // the flag form of the command line (the 'cqtdeployer -bin app --noQt
    // --deb --qtifw' command of the issue #938) is repaired by the
    // singleOption list of the Params::parseParams method of the
    // QuasarAppLib library: the bare token of such an option that is not
    // followed by the value is rewritten to the empty value form
    // ('--deb=' / '--qtifw='), so the parser stores the empty value of
    // the option (the default template of the package) and the next
    // argument of the command line is parsed as the option.
    // The command line of the tool is parsed with the QCommandLineParser
    // based Params::parseParams method of the QuasarAppLib library (the
    // official Qt command line parser, issues #931 and #311): the options
    // table of the DeployCore class (the QCommandLineOption list) is the
    // single source of the command line options, the bare tokens of the
    // command line (the 'qtifw', 'deb', ... flags) are stored with the
    // empty value as the positional arguments of the parser and the
    // unknown dashed options are rejected by the parser.
    if (!QuasarAppUtils::Params::parseParams(params, DeployCore::avilableOptions(), {},
                                             QStringList{QStringLiteral("deb"),
                                                         QStringLiteral("qtifw")})) {
        qWarning() << "Wrong parameters. Please use the 'help' of 'h' option to show the help page.";
        exit(4);
    }

    // Route all qt log messages (qDebug, qInfo, qWarning, qCritical) through
    // the QALogger handler, which filters them according to the verbose
    // level (issue #875).
    QuasarAppUtils::QALogger logger;
    logger.init();

    Deploy deploy;

    deploy.init();

    int code = deploy.run();

    if (code) {
        qCritical() << Deploy::codeString(code);
    }

    return code;
}