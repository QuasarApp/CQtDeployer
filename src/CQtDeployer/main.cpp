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
