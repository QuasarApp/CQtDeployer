/*
 * Copyright (C) 2018-2027 QuasarApp.
 * Distributed under the lgplv3 software license, see the accompanying
 * Everyone is permitted to copy and distribute verbatim copies
 * of this license document, but changing it is not allowed.
 */

#include "deploycore.h"
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QList>
#include <deploy.h>
#include "Params/params.h"
#include "Utils/qalogger.h"

// The QCommandLineParser-based Params API (issue #931) parses the command
// line with the QCommandLineParser class: the bare (positional) tokens of
// the command line (the boolean options of the CQtDeployer command line,
// for example the "clear" token of the "cqtdeployer -bin myApp clear"
// command) are stored in the parsed parameters with the empty value and
// the deprecation check of the parser runs only for the options that are
// parsed with the dashed form. The deprecation warnings of the deprecated
// options that are used as the bare tokens (for example the "qif" alias of
// the "qtifw" option) are printed here according to the options list (the
// OptionData table) of the tool, in the same form as the parseParams method
// prints them for the dashed options.
static void printDeprecatedOptionWarnings(int argc, char *argv[],
                                          const QuasarAppUtils::OptionsDataList &options) {
    const auto params = QuasarAppUtils::Params::getUserParamsMap();
    for (const auto &option : options) {
        if (!option.isDeprecated() || option.isRemoved())
            continue;

        for (const QString &rawName : option.names()) {
            const QString name = rawName.startsWith(QLatin1Char('-'))
                                     ? rawName.mid(1)
                                     : rawName;
            if (name.isEmpty() || !params.contains(name)
                    || !params.value(name).isEmpty())
                continue; // the option is not used or it is used with the
                          // dashed form (its deprecation warning is printed
                          // by the parseParams method already)

            // The warning is printed only if the name of the option is
            // really used as the bare token of the command line: the token
            // that is the value of the previous dashed option is not a bare
            // token.
            bool bareToken = false;
            for (int i = 1; i < argc; ++i) {
                if (QString::fromLocal8Bit(argv[i]) == name) {
                    bareToken = true;
                    break;
                }
            }

            if (!bareToken)
                continue;

            qWarning() << QString("The %0 option(s) marked as deprecated! "
                                  "And most likely will be removed in next release.")
                              .arg(option.names().join(QStringLiteral("/")));
            qWarning() << QString("Option message: %0").arg(option.deprecatedMsg());
            break;
        }
    }
}

int main(int argc, char *argv[]) {

    QCoreApplication::setOrganizationName("QuasarApp");
    QCoreApplication::setOrganizationDomain("https://github.com/QuasarApp");
    QCoreApplication::setApplicationName("CQtDeployer");

    // The QCoreApplication instance is required for the help page of the
    // tool: the Usage line of the QCommandLineParser help text is generated
    // from the executable name of the QCoreApplication arguments (issue #931).
    QCoreApplication coreApplication(argc, argv);

    if (!QuasarAppUtils::Params::parseParams(argc, argv, DeployCore::avilableOptions())) {
        qWarning() << "Wrong parameters. Please use the 'help' of 'h' option to show the help page.";
        exit(4);
    }

    // Print the deprecation warnings of the deprecated options that are used
    // as the bare tokens of the command line (issue #931).
    printDeprecatedOptionWarnings(argc, argv, DeployCore::avilableOptions());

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
