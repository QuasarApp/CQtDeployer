//
// Copyright (C) 2026 - 2027 QuasarApp.
// Distributed under the lgplv3 software license, see the accompanying
// Everyone is permitted to copy and distribute verbatim copies
// of this license document, but changing it is not allowed.
//

#include "qifwtest.h"

#include <deploycore.h>

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QTextStream>

namespace {

/**
 * @brief findDeployerExe This function returns the path to the
 *  cqtdeployer executable of the current build tree. The build tree
 *  executable is set by the tests CMakeLists.txt (the
 *  QIFW_TEST_CQT_DEPLOYER_EXE compile definition), so the tests cover the
 *  code under review and not the last stable release installed by the CI
 *  action (issue #738). The cqtdeployer of the system PATH is used as a
 *  fallback.
 */
QString findDeployerExe() {
#ifdef QIFW_TEST_CQT_DEPLOYER_EXE
    const QString buildTreeExe = QString::fromLatin1(QIFW_TEST_CQT_DEPLOYER_EXE);
    if (!buildTreeExe.isEmpty() && QFileInfo::exists(buildTreeExe)) {
        return buildTreeExe;
    }
#endif
    const QStringList names = {
        QStringLiteral("cqtdeployer"),
        QStringLiteral("CQtDeployer")
    };
    for (const auto &name: names) {
        const QString found = QStandardPaths::findExecutable(name);
        if (!found.isEmpty()) {
            return found;
        }
    }

    return QString();
}

/**
 * @brief installerIsNotEmpty Returns true when the created installer
 *  artifact contains data. The Qt Installer Framework binarycreator
 *  creates a single executable file on the Windows and the Linux hosts,
 *  but on the macOS hosts it creates the installer as an .app bundle - a
 *  directory with the ".app" suffix appended to the qifOut name - so a
 *  non-empty check has to work for files and for directories (issue #738).
 *  For the .app bundle the completeness criterion is the bundle executable
 *  in Contents/MacOS - the standard .app layout the macOS binarycreator
 *  creates (the staged IFW binary contains the "Contents/MacOS" and
 *  "Contents/Info.plist" bundle paths).
 */
bool installerIsNotEmpty(const QFileInfo &installer) {
    if (installer.isDir()) {
        const QDir macosDir(installer.filePath() + "/Contents/MacOS");
        return !macosDir.entryList(QDir::Files | QDir::NoDotAndDotDot).isEmpty();
    }
    return installer.isFile() && installer.size() > 0;
}

} // namespace

void QifwTest::initTestCase() {
    _deployerExe = findDeployerExe();

#ifdef QIFW_TEST_QMAKE
    _qmake = QString::fromLatin1(QIFW_TEST_QMAKE);
#endif

    // The test executable itself is a deployed Qt application (the
    // deployTest target of the QuasarApp CMake CI targets), so it is a
    // valid target of the qtifw option: the installer created for it is a
    // real Qt Installer Framework installer of a Qt application.
    _targetBinary = QCoreApplication::applicationFilePath();
    _targetLibDir = QCoreApplication::applicationDirPath();
}

void QifwTest::cleanupTestCase() {
}

QString QifwTest::installerName(const char *base) const {
    // The QIF::installerFile() method of the Deploy library uses the
    // ".run" suffix on the Linux hosts and the ".exe" suffix on every
    // other platform (including macOS). The qifOut option below overrides
    // the default name, the suffix must match the platform.
#ifdef Q_OS_LINUX
    return QString::fromLatin1(base) + QStringLiteral(".run");
#else
    return QString::fromLatin1(base) + QStringLiteral(".exe");
#endif
}

QFileInfo QifwTest::installerInfo(const char *base) const {
    // On the macOS hosts the Qt Installer Framework binarycreator creates
    // the installer as an .app bundle - a directory with the ".app" suffix
    // appended to the qifOut name (the captured output of the macOS CI
    // hosts shows the "QifwTestInstaller.exe.app" directory next to the
    // deployed "Application" directory, issue #738). On the Windows and
    // the Linux hosts the installer is a single executable file with the
    // qifOut name.
    const QString baseDir = _tmp.path() + "/dist/";
#ifdef Q_OS_MACOS
    return QFileInfo(baseDir + installerName(base) + QStringLiteral(".app"));
#else
    return QFileInfo(baseDir + installerName(base));
#endif
}

void QifwTest::runDeployer(const QStringList &distroOptions, const QString &runName,
                           int *exitCode, QString *output) {
    QStringList args = {
        "clear",
        "-bin", _targetBinary,
        "-targetDir", _tmp.path() + "/dist",
        "-libDir", _targetLibDir,
        "-recursiveDepth", "5",
        "-qifOut", installerName()
    };
    if (!_qmake.isEmpty()) {
        args << "-qmake" << _qmake;
    }
    args << distroOptions;

    runDeployerProcess(args, runName, exitCode, output);
}

void QifwTest::runDeployerProcess(const QStringList &args, const QString &runName,
                                  int *exitCode, QString *output) {
    if (exitCode != nullptr) {
        *exitCode = -1;
    }
    if (output != nullptr) {
        *output = QString();
    }

    if (_deployerExe.isEmpty()) {
        if (output != nullptr) {
            *output = QStringLiteral("The cqtdeployer executable is not found");
        }
        return;
    }

    QProcess proc;
    proc.setProcessChannelMode(QProcess::MergedChannels);

    // The deprecation warning of the qif alias is printed by the cqtdeployer
    // while it parses the command line options - before the QALogger handler
    // of the cqtdeployer main() is installed (issue #875). Until that point
    // the default Qt message handler is active and on the Windows hosts it
    // routes the messages to the debugger instead of the console, so the
    // warning (and the working options table) would be lost in the captured
    // process output. QT_LOGGING_TO_CONSOLE=1 makes the default handler use
    // the console (it is ignored on the non-Windows platforms) (issue #738).
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert("QT_LOGGING_TO_CONSOLE", "1");
    proc.setProcessEnvironment(env);

    proc.start(_deployerExe, args);
    QVERIFY2(proc.waitForStarted(30000), "Failed to start the cqtdeployer");
    QVERIFY2(proc.waitForFinished(5 * 60 * 1000),
             "The cqtdeployer did not finish in time");
    if (exitCode != nullptr) {
        *exitCode = proc.exitCode();
    }
    if (output != nullptr) {
        *output = QString::fromLocal8Bit(proc.readAll());
    }

    // The QtTest report truncates the long failure messages, so the full
    // cqtdeployer output of every run is stored in a separate file next to
    // the test report. The CI uploads all the test_report.txt* files of the
    // test directories, so the full output is available for the failed runs
    // (issue #738).
    QFile dump(QStringLiteral("test_report.txt.") + runName);
    if (dump.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        QTextStream stream(&dump);
        stream << *output;
    }
}

QString QifwTest::distDirListing() const {
    QDir dir(_tmp.path() + "/dist");
    QStringList lines;
    const auto entries = dir.entryInfoList(
        QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const auto &entry: entries) {
        const QString size = entry.isDir()
            ? QStringLiteral("<dir>")
            : QString::number(entry.size());
        lines << QStringLiteral("%1 (%2)").arg(entry.fileName(), size);
    }
    return lines.join(QStringLiteral(", "));
}

QString QifwTest::artifactListing() const {
    // A listing of the installer artifact itself for the failure messages:
    // the size for the file artifacts of the Windows and the Linux hosts,
    // the top-level entries plus the "Contents" entries for the .app bundle
    // of the macOS hosts. An incomplete bundle (for example an empty
    // ".app" directory) is then visible in the CI log and in the uploaded
    // test reports (issue #738).
    const QFileInfo artifact = installerInfo();
    if (!artifact.exists()) {
        return QStringLiteral("<missing>");
    }
    if (!artifact.isDir()) {
        return QString::number(artifact.size());
    }
    QStringList lines;
    const auto appendLevel = [&lines](const QDir &dir, const QString &prefix) {
        const auto entries = dir.entryInfoList(
            QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
        for (const auto &entry: entries) {
            const QString size = entry.isDir()
                ? QStringLiteral("<dir>")
                : QString::number(entry.size());
            lines << QStringLiteral("%1%2 (%3)").arg(prefix, entry.fileName(), size);
        }
    };
    appendLevel(QDir(artifact.filePath()), QString());
    const QDir contentsDir(artifact.filePath() + "/Contents");
    if (contentsDir.exists()) {
        appendLevel(contentsDir, QStringLiteral("Contents/"));
    }
    return lines.join(QStringLiteral(", "));
}

bool QifwTest::waitForInstaller(int timeoutMs, const char *base) {
    // The .app bundle of the macOS hosts is populated by a background step
    // of the binarycreator that outlives the cqtdeployer process (on the
    // macOS CI hosts the "Contents" directory appears in the milliseconds
    // after the cqtdeployer exit, issue #738), so the installer artifact is
    // polled until it is complete instead of being checked once right after
    // the process exit. On the Windows and the Linux hosts the file
    // artifact is complete when the process exits, the first poll returns
    // and the wait is a no-op.
    const qint64 deadline = QDateTime::currentMSecsSinceEpoch() + timeoutMs;
    for (;;) {
        const QFileInfo installer = installerInfo(base);
        if (installer.exists() && installerIsNotEmpty(installer)) {
            return true;
        }
        if (QDateTime::currentMSecsSinceEpoch() >= deadline) {
            return false;
        }
        QTest::qWait(250);
    }
}

void QifwTest::optionTableCheck() {
    const auto options = DeployCore::avilableOptions();

    const QuasarAppUtils::OptionData *qtifwOption = nullptr;
    const QuasarAppUtils::OptionData *qifOption = nullptr;
    const QuasarAppUtils::OptionData *qifSignOption = nullptr;
    const QuasarAppUtils::OptionData *licenseOption = nullptr;
    for (const auto &option: options) {
        if (option.names() == (QStringList() << "qtifw" << "-qtifw")) {
            qtifwOption = &option;
        }
        if (option.names() == (QStringList() << "qif" << "-qif")) {
            qifOption = &option;
        }
        if (option.names() == (QStringList() << "qifSign" << "-qifSign")) {
            qifSignOption = &option;
        }
        if (option.names() == (QStringList() << "-license")) {
            licenseOption = &option;
        }
    }

    // The renamed option is registered with the new name and is not
    // deprecated (issue #738).
    QVERIFY2(qtifwOption != nullptr,
             "The qtifw option is not registered in the options table");
    if (qtifwOption != nullptr) {
        QCOMPARE(qtifwOption->names(),
                 (QStringList() << "qtifw" << "-qtifw"));
        QVERIFY(!qtifwOption->isDepricated());
        QVERIFY(qtifwOption->example().contains("qtifw"));
    }

    // The old name is kept as a deprecated alias: it is still registered
    // and marked as deprecated with the message that points to the new
    // name (issue #738).
    QVERIFY2(qifOption != nullptr,
             "The deprecated qif alias is not registered in the options table");
    if (qifOption != nullptr) {
        QCOMPARE(qifOption->names(), (QStringList() << "qif" << "-qif"));
        QVERIFY(qifOption->isDepricated());
        QVERIFY(qifOption->depricatedMsg().contains("qtifw"));
    }

    // The code signing identity option is registered under the qifSign
    // and the -qifSign names in the Qt Installer Framework options
    // group: the single qifSign option without the value and the
    // -qifSign option with the identity value (issue #865, #908).
    QVERIFY2(qifSignOption != nullptr,
             "The qifSign option is not registered in the options table");
    if (qifSignOption != nullptr) {
        QCOMPARE(qifSignOption->names(),
                 (QStringList() << "qifSign" << "-qifSign"));
        QVERIFY(!qifSignOption->isDepricated());
        QVERIFY(qifSignOption->description().contains("macOS", Qt::CaseInsensitive));
        QVERIFY(qifSignOption->example().contains("qifSign"));
    }

    // The license option is registered under the -license name in the
    // control of packages options group: the license file is inserted
    // into the installer and the deb packages (issue #456).
    QVERIFY2(licenseOption != nullptr,
             "The -license option is not registered in the options table");
    if (licenseOption != nullptr) {
        QCOMPARE(licenseOption->names(), (QStringList() << "-license"));
        QVERIFY(!licenseOption->isDepricated());
        QVERIFY(licenseOption->description().contains("installer", Qt::CaseInsensitive));
        QVERIFY(licenseOption->description().contains("deb", Qt::CaseInsensitive));
        QVERIFY(licenseOption->example().contains("license"));
    }
}

void QifwTest::qtifwInstallerCheck() {
    // The Qt Installer Framework tools are stored in the repository for
    // every supported platform and are staged next to the cqtdeployer of
    // the build tree by the copyQIFW target (issue #867), so the qtifw
    // option is tested on every platform, including the macOS hosts
    // (issue #738).
    if (_deployerExe.isEmpty()) {
        QSKIP("The cqtdeployer executable of the build tree is not found, the qtifw installer test cannot run");
    }

    int exitCode = -1;
    QString output;
    runDeployer({"qtifw"}, QStringLiteral("qtifw"), &exitCode, &output);
    QCOMPARE(exitCode, 0);

    const QFileInfo installer = installerInfo();
    QVERIFY2(waitForInstaller(5 * 60 * 1000),
             qPrintable("The qtifw installer is not created (the wait timed out). "
                        "The dist dir content: [" + distDirListing()
                        + "]. The installer artifact (" + installer.filePath() + ") content: ["
                        + artifactListing()
                        + "]. The cqtdeployer output (the full output is stored in "
                          "test_report.txt.qtifw):\n" + output));
}

void QifwTest::qifDeprecatedAliasCheck() {
    // The legacy "qif" name keeps working on every platform, including
    // the macOS hosts (issue #738), but it prints the deprecation warning
    // that points to the new qtifw option.
    if (_deployerExe.isEmpty()) {
        QSKIP("The cqtdeployer executable of the build tree is not found, the qif alias test cannot run");
    }

    int exitCode = -1;
    QString output;
    runDeployer({"qif"}, QStringLiteral("qif"), &exitCode, &output);
    QCOMPARE(exitCode, 0);

    const QFileInfo installer = installerInfo();
    QVERIFY2(waitForInstaller(5 * 60 * 1000),
             qPrintable("The qif (deprecated alias) installer is not created (the wait "
                        "timed out). The dist dir content: [" + distDirListing()
                        + "]. The installer artifact (" + installer.filePath() + ") content: ["
                        + artifactListing()
                        + "]. The cqtdeployer output (the full output is stored in "
                          "test_report.txt.qif):\n" + output));

    QVERIFY2(output.contains("deprecated"),
             qPrintable("The deprecation warning is not printed. The cqtdeployer output "
                        "(the full output is stored in test_report.txt.qif):\n" + output));
    QVERIFY2(output.contains("renamed to 'qtifw'"),
             qPrintable("The deprecation warning does not point to the qtifw option. "
                        "The cqtdeployer output (the full output is stored in "
                          "test_report.txt.qif):\n" + output));
}

void QifwTest::dmgOptionNotQifCheck() {
    // The dmg option is not an alias for the QtIFW installer anymore
    // (issue #884): the dmg option creates the DMG packages with the
    // hdiutil tool of the macOS system (the Dmg distribution, issue
    // #899) and does not trigger the QIF distribution. The qifOut name
    // must not be used by the dmg option, so the Qt Installer Framework
    // installer of the qifOut value is not created for the dmg option
    // on every platform (on the macOS hosts the dmg option creates the
    // real DMG package instead, on the other host platforms the option
    // is skipped with a warning, issue #899).
    if (_deployerExe.isEmpty()) {
        QSKIP("The cqtdeployer executable of the build tree is not found, the dmg option test cannot run");
    }

    // The qifOut name of the old dmg (qtifw alias) installer (the .app
    // bundle of the binarycreator on the macOS hosts, issue #738).
    const QString qifOut = QStringLiteral("QifwDmgAliasInstaller.dmg");

    int exitCode = -1;
    QString output;
    QStringList args = {
        "clear",
        "-bin", _targetBinary,
        "-targetDir", _tmp.path() + "/dist",
        "-libDir", _targetLibDir,
        "-recursiveDepth", "5",
        "dmg",
        "-qifOut", qifOut
    };
    if (!_qmake.isEmpty()) {
        args << "-qmake" << _qmake;
    }

    runDeployerProcess(args, QStringLiteral("dmgNotQif"), &exitCode, &output);
    QCOMPARE(exitCode, 0);

    const QString baseDir = _tmp.path() + "/dist/";
    const QFileInfo installer =
#ifdef Q_OS_MACOS
            QFileInfo(baseDir + qifOut + QStringLiteral(".app"));
#else
            QFileInfo(baseDir + qifOut);
#endif

    // The Qt Installer Framework installer of the qifOut value is not
    // created for the dmg option (issue #899). The .app bundle of the
    // macOS hosts is populated by a background step of the binarycreator
    // that outlives the cqtdeployer process (issue #738), so a short
    // wait is needed before the absence check on the macOS hosts.
    const qint64 deadline = QDateTime::currentMSecsSinceEpoch() + 30 * 1000;
    while (QDateTime::currentMSecsSinceEpoch() < deadline) {
        if (!installer.exists()) {
            break;
        }
        QTest::qWait(250);
    }

    QVERIFY2(!installerIsNotEmpty(QFileInfo(installer.filePath())),
             qPrintable("The Qt Installer Framework installer of the qifOut "
                        "name is created for the dmg option, the dmg option "
                        "is not routed to the DMG distribution (issue #899). "
                        "The dist dir content: [" + distDirListing()
                        + "]. The installer artifact (" + installer.filePath()
                        + "): [" + artifactListing()
                        + "]. The cqtdeployer output (the full output is "
                        "stored in test_report.txt.dmgNotQif):\n" + output));

#ifndef Q_OS_MACOS
    // On the non-macOS host platforms the dmg option is skipped with a
    // warning (the DMG packages are created only on the macOS hosts,
    // issue #899).
    QVERIFY2(output.contains("The dmg option is available only on the macOS host platform"),
             qPrintable("The warning of the dmg option (the macOS host "
                        "platforms only, issue #899) is not printed. The "
                        "cqtdeployer output (the full output is stored "
                        "in test_report.txt.dmgNotQif):\n" + output));
#endif
}

void QifwTest::noQtGeneralFileInstallerCheck() {
    // A plain text file passed via the bin option cannot be parsed as a
    // binary of a known format (the ELF/PE/MACHO scanners fail on it).
    // The deployer must register such a target as a general file, copy
    // the file to the target dir and create the installer with it
    // (issue #883).
    if (_deployerExe.isEmpty()) {
        QSKIP("The cqtdeployer executable of the build tree is not found, the qtifw installer test cannot run");
    }

    const QString textFileName = QStringLiteral("clinerules");
    const QDir srcDir(_tmp.path() + "/src");
    QVERIFY2(srcDir.mkpath(QStringLiteral(".")), "Failed to create the source dir");

    const QString textFilePath = srcDir.absolutePath() + "/" + textFileName;
    {
        QFile f(textFilePath);
        QVERIFY2(f.open(QIODevice::WriteOnly | QIODevice::Text),
                 "Failed to create the general text file");
        f.write("A general text file used by the issue #883 regression test.\n");
    }

    int exitCode = -1;
    QString output;
    // The noQt and the qtifw options are flags without the "-" prefix:
    // every option with the "-" prefix consumes the next token as its
    // value (the QuasarApp Params parser), so "-noQt" would swallow the
    // qtifw flag and no installer would be created (issue #883).
    runDeployerProcess({
        "clear",
        "-bin", textFilePath,
        "noQt",
        "qtifw",
        "-targetDir", _tmp.path() + "/dist",
        "-qifOut", installerName("QifwGeneralFileInstaller")
    }, QStringLiteral("noQtGeneralFile"), &exitCode, &output);
    QCOMPARE(exitCode, 0);

    const QFileInfo installer = installerInfo("QifwGeneralFileInstaller");
    QVERIFY2(waitForInstaller(5 * 60 * 1000, "QifwGeneralFileInstaller"),
             qPrintable("The qtifw installer of the general file target is not created "
                        "(the wait timed out). The dist dir content: [" + distDirListing()
                        + "]. The installer artifact (" + installer.filePath()
                        + "): [" + artifactListing()
                        + "]. The cqtdeployer output (the full output is stored in "
                        "test_report.txt.noQtGeneralFile):\n" + output));

    // The smartMoveTargets() method of the ConfigParser copies every target
    // to <targetDir>/<package><binOutDir>/. The package is the "Application"
    // default package and the bin output dir is "/bin" on the Linux hosts
    // and "/" on the other platforms (the DistroStruct defaults), so the
    // general file target has an exact, known location in the target dir.
    // CQtDeployer does not select general files from folders automatically,
    // the test checks the expected path instead of a recursive search
    // (issue #883).
    QString expectedPath = _tmp.path() + QStringLiteral("/dist/Application");
#ifdef Q_OS_LINUX
    expectedPath += QStringLiteral("/bin");
#endif
    expectedPath += QStringLiteral("/") + textFileName;
    const QFileInfo deployedFile(expectedPath);
    QVERIFY2(deployedFile.exists(),
             qPrintable("The general text file is not copied into the target dir "
                        "to the expected path " + expectedPath + ". "
                        "The dist dir content: [" + distDirListing()
                        + "]. The cqtdeployer output (the full output is stored in "
                        "test_report.txt.noQtGeneralFile):\n" + output));
}

void QifwTest::qifSignIdentityCheck() {
    // The qifSign option sets the code signing identity of the Qt
    // Installer Framework binarycreator (the -s signing identity option,
    // issue #865). The option is given in two forms (issue #908): the
    // single qifSign option without the value (the ad-hoc signature, the
    // macOS CI hosts) and the -qifSign option with the identity value.
    // The -s option is available on the macOS hosts only: on the other
    // platforms the option is ignored and the deploy must succeed the
    // same way.
    if (_deployerExe.isEmpty()) {
        QSKIP("The cqtdeployer executable of the build tree is not found, the qifSign test cannot run");
    }

#ifdef Q_OS_MACOS
    // The ad-hoc signature: the single qifSign option without the
    // identity value creates the ad-hoc signature (the "-" identity of
    // the codesign tool) without the signing certificate, so the test
    // can run on the macOS CI hosts without the Developer ID
    // certificate (issue #865, #908). The command line parser rejects
    // the identity values with the leading "-" character (the single
    // "-" token), so the ad-hoc identity is not passed as the option
    // value (the team lead decision of the QuasarAppLib PR #68).
    QStringList signArgs = {"qifSign"};
#else
    // The identity with the value (the non-macOS platforms): the option
    // is ignored with the warning, the deploy must succeed (issue #865).
    const QString identity = QStringLiteral("Developer ID Application: QifwTest (ABC1234)");
    QStringList signArgs = {"-qifSign", identity};
#endif

    int exitCode = -1;
    QString output;
    QStringList args = {
        "clear",
        "-bin", _targetBinary,
        "-targetDir", _tmp.path() + "/dist",
        "-libDir", _targetLibDir,
        "-recursiveDepth", "5",
        "qtifw"
    };
    args += signArgs;
    args << "-qifOut" << installerName("QifwSignIdentity");
    if (!_qmake.isEmpty()) {
        args << "-qmake" << _qmake;
    }

    runDeployerProcess(args, QStringLiteral("qifSign"), &exitCode, &output);
    QCOMPARE(exitCode, 0);

    const QFileInfo installer = installerInfo("QifwSignIdentity");
    QVERIFY2(waitForInstaller(5 * 60 * 1000, "QifwSignIdentity"),
             qPrintable("The qtifw installer with the qifSign identity is not "
                        "created (the wait timed out). The dist dir content: ["
                        + distDirListing()
                        + "]. The installer artifact (" + installer.filePath()
                        + "): [" + artifactListing()
                        + "]. The cqtdeployer output (the full output is stored in "
                        "test_report.txt.qifSign):\n" + output));

#ifdef Q_OS_MACOS
    // The app bundle is signed with the ad-hoc identity: the command
    // line parser of the binarycreator rejects the identity values with
    // the leading "-" character, so the cqtdeployer signs the bundle
    // with the codesign tool after the bundle is created (issue #865,
    // #908): the code signature of the bundle must be valid after the
    // deploy.
    QProcess codesign;
    codesign.setProcessChannelMode(QProcess::MergedChannels);
    codesign.start(QStringLiteral("codesign"),
                   {QStringLiteral("-v"), QStringLiteral("--verbose=2"),
                    installer.filePath()});
    QVERIFY2(codesign.waitForFinished(60 * 1000),
             "Failed to run the codesign tool");
    const QString codesignOutput = QString::fromLocal8Bit(codesign.readAll());
    QVERIFY2(codesign.exitCode() == 0,
             qPrintable("The code signature of the qtifw installer bundle is not "
                        "valid after the deploy with the qifSign option (issue "
                        "#865). The codesign output:\n" + codesignOutput
                        + ". The cqtdeployer output (the full output is stored in "
                        "test_report.txt.qifSign):\n" + output));
#else
    // The qifSign option is ignored on the non-macOS platforms (issue
    // #865): the deploy prints the warning and the installer is created
    // without the signing step.
    QVERIFY2(output.contains("qifSign option is available on the macOS hosts only"),
             qPrintable("The qifSign ignore warning is not printed on the "
                        "non-macOS platform (issue #865). The cqtdeployer output "
                        "(the full output is stored in test_report.txt.qifSign):\n"
                        + output));
#endif
}

void QifwTest::licenseInstallerCheck() {
    // The -license option inserts the license file into the Qt Installer
    // Framework installer (issue #456): the license file is copied into
    // the meta directory of the package of the installer template and the
    // Licenses element is added to the package.xml of the package, so the
    // installer shows the license agreement before the installation starts.
    //
    // The first run is the standard deploy with the qtifw option: the
    // binarycreator tool of the Qt Installer Framework parses the
    // config.xml of the installer in the strict mode and rejects the
    // unknown elements, so the created installer is the proof that the
    // license insertion does not break the installer creation (issue #456).
    //
    // The second run is the getDefaultTemplate mode of the cqtdeployer:
    // the standard deploy removes the template directory after the
    // binarycreator run, the template mode extracts the template with the
    // license insertion into the target directory without the binarycreator
    // run, so the content of the template is checked below.
    if (_deployerExe.isEmpty()) {
        QSKIP("The cqtdeployer executable of the build tree is not found, the license test cannot run");
    }

    // The license file of the test with the unique marker: the marker is
    // checked in the copy of the meta directory of the package of the
    // installer template after the template extraction.
    const QString marker = QStringLiteral("CQtDeployer QifwTest License Agreement (issue #456)");
    const QString licenseFile = _tmp.path() + "/LICENSE.txt";
    {
        QFile file(licenseFile);
        QVERIFY2(file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text),
                 "Failed to create the license file");
        file.write(marker.toUtf8());
        file.close();
    }

    // The first run: the standard deploy with the qtifw option (issue #456).
    int exitCode = -1;
    QString output;
    QStringList args = {
        "clear",
        "-bin", _targetBinary,
        "-targetDir", _tmp.path() + "/dist",
        "-libDir", _targetLibDir,
        "-recursiveDepth", "5",
        "qtifw",
        "-license", licenseFile
    };
    args << "-qifOut" << installerName("QifwLicense");
    if (!_qmake.isEmpty()) {
        args << "-qmake" << _qmake;
    }

    runDeployerProcess(args, QStringLiteral("license"), &exitCode, &output);
    QCOMPARE(exitCode, 0);

    const QFileInfo installer = installerInfo("QifwLicense");
    QVERIFY2(waitForInstaller(5 * 60 * 1000, "QifwLicense"),
             qPrintable("The qtifw installer with the license is not created (the wait "
                         "timed out). The dist dir content: [" + distDirListing()
                         + "]. The installer artifact (" + installer.filePath() + "): ["
                         + artifactListing()
                         + "]. The cqtdeployer output (the full output is stored in "
                           "test_report.txt.license):\n" + output));

    // The second run: the extraction of the template with the
    // getDefaultTemplate option (issue #456).
    int templateExitCode = -1;
    QString templateOutput;
    QStringList templateArgs = {
        "clear",
        "-bin", _targetBinary,
        "-targetDir", _tmp.path() + "/distTemplate",
        "-libDir", _targetLibDir,
        "-recursiveDepth", "5",
        "getDefaultTemplate",
        "qtifw",
        "-license", licenseFile
    };
    if (!_qmake.isEmpty()) {
        templateArgs << "-qmake" << _qmake;
    }

    runDeployerProcess(templateArgs, QStringLiteral("licenseTemplate"),
                       &templateExitCode, &templateOutput);
    QCOMPARE(templateExitCode, 0);

    // The license file is copied into the meta directory of every package
    // of the installer template with the original file name and the
    // Licenses element is added to the package.xml of the package
    // (issue #456).
    const QString packagesRoot = _tmp.path() + "/distTemplate/defaultQIFWTemplate/packages";
    const QDir packagesDir(packagesRoot);
    const QStringList packages = packagesDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    int checked = 0;
    for (const QString &package : packages) {
        const QString packageXml = packagesRoot + "/" + package + "/meta/package.xml";
        if (!QFile::exists(packageXml)) {
            continue;
        }

        // The license file is copied into the meta directory of the
        // package with the original file name (issue #456).
        const QFileInfo licenseCopy(QFileInfo(packageXml).absolutePath() + "/LICENSE.txt");
        QVERIFY2(licenseCopy.isFile(),
                 qPrintable("The license file is not copied into the meta directory of "
                             "the package (issue #456). The meta dir content: ["
                             + QDir(licenseCopy.absolutePath()).entryList(QDir::Files | QDir::NoDotAndDotDot).join(", ")
                             + "]. The cqtdeployer output (the full output is stored in "
                               "test_report.txt.licenseTemplate):\n" + templateOutput));
        {
            QFile file(licenseCopy.filePath());
            QVERIFY2(file.open(QIODevice::ReadOnly), "Failed to open the license copy");
            QCOMPARE(QString::fromUtf8(file.readAll()), marker);
        }

        // The Licenses element is added to the package.xml of the package:
        // the name value of the License element is the base name of the
        // license file and the file value is the license file of the meta
        // directory of the package (issue #456).
        QFile file(packageXml);
        QVERIFY2(file.open(QIODevice::ReadOnly | QIODevice::Text),
                 qPrintable("Failed to open the package.xml of the package: " + packageXml));
        const QString xml = QString::fromUtf8(file.readAll());
        QVERIFY2(xml.contains("<Licenses>"),
                 qPrintable("The Licenses element is not added to the package.xml of the "
                             "package (issue #456). The package.xml content:\n" + xml
                             + ". The cqtdeployer output (the full output is stored in "
                               "test_report.txt.licenseTemplate):\n" + templateOutput));
        QVERIFY2(xml.contains("<License name=\"LICENSE\" file=\"LICENSE.txt\" />"),
                 qPrintable("The License element of the Licenses block is not added to the "
                             "package.xml of the package (issue #456). The package.xml "
                             "content:\n" + xml));
        QVERIFY2(xml.contains("</Licenses>"),
                 qPrintable("The end tag of the Licenses element is not added to the "
                             "package.xml of the package (issue #456). The package.xml "
                             "content:\n" + xml));
        ++checked;
    }

    QVERIFY2(checked > 0,
             qPrintable("The package.xml of the packages of the installer template is not "
                         "found, the license cannot be checked (issue #456). The packages "
                         "dir content: [" + packages.join(", ")
                         + "]. The cqtdeployer output (the full output is stored in "
                           "test_report.txt.licenseTemplate):\n" + templateOutput));
}

// Standard stand-alone QTest entry point, see the Qt test tutorial:

// https://doc.qt.io/qt-6/qttestlib-tutorial1-example.html
QTEST_GUILESS_MAIN(QifwTest)
