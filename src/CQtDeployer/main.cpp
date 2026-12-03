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
#include <QSet>
#include <deploy.h>
#include "Params/params.h"
#include "Utils/qalogger.h"

// The Params API of the updated QuasarAppLib (issue #931) parses the command
// line with the QCommandLineParser class, in which every registered option
// takes a value. The CQtDeployer command line uses the boolean options as the
// bare (the positional) tokens (for example the "clear" or the "qtifw" tokens
// of the "cqtdeployer -bin myApp clear" command). The old QuasarAppLib parser
// checked every token against the options table: it printed the deprecation
// warning of the used options, rejected the tokens that are not the names of
// the registered options and stored the boolean options in the parameters map
// with the empty value. The QCommandLineParser based parser treats the bare
// tokens as the positional arguments and skips the options table checks, so
// the bare tokens that are the names of the registered options are converted
// to the dashed form with the empty value before the parsing (the "clear"
// token becomes the "-clear" option with the empty value, so the getArg
// method of the Params class keeps returning the empty string for the boolean
// options as in the old parser), and the bare token that is not the name of
// the registered option is rejected as in the old parser.
static bool prepareCommandArgs(int argc, char *argv[], QStringList *normalized) {

    const QuasarAppUtils::OptionsDataList options =
            QuasarAppUtils::Params::availableArguments()
                    .unite(DeployCore::avilableOptions());

    QSet<QString> optionNames;
    for (const auto &option : options) {
        for (const auto &name : std::as_const(option.names())) {
            optionNames.insert(name.startsWith(QLatin1Char('-'))
                                  ? name.mid(1)
                                  : name);
        }
    }

    QStringList args;
    bool valueExpected = false; // the previous token is a dashed option that takes a value
    for (int i = 1; i < argc; ++i) {
        const QString token = QString::fromLocal8Bit(argv[i]);

        if (token == QLatin1String("--")) {
            // the tokens after the separator are the positional arguments
            for (int j = i + 1; j < argc; ++j) {
                args.append(QString::fromLocal8Bit(argv[j]));
            }
            return true;
        }

        if (token.startsWith(QLatin1Char('-')) && token.size() > 1) {
            args.append(token);
            valueExpected = !token.contains(QLatin1Char('='));
            continue;
        }

        if (valueExpected) {
            // the value of the previous dashed option
            args.append(token);
            valueExpected = false;
            continue;
        }

        if (optionNames.contains(token)) {
            // the boolean option: the dashed form with the empty value
            args.append(QStringLiteral("-%1").arg(token));
            args.append(QString());
            continue;
        }

        qCritical() << QString("The '%0' option not exists! "
                               "You use wrong option name, "
                               "please check the help before run your commnad.").arg(token);
        return false;
    }

    *normalized = args;
    return true;
}

int main(int argc, char *argv[]) {

    QCoreApplication::setOrganizationName("QuasarApp");
    QCoreApplication::setOrganizationDomain("https://github.com/QuasarApp");
    QCoreApplication::setApplicationName("CQtDeployer");


    QStringList normalizedArgs;
    if (!prepareCommandArgs(argc, argv, &normalizedArgs)) {
        exit(4);
    }

    if (!QuasarAppUtils::Params::parseParams(normalizedArgs, DeployCore::avilableOptions())) {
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
