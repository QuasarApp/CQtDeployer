//
// Copyright (C) 2027 QuasarApp.
// Distributed under the lgplv3 software license, see the accompanying
// Everyone is permitted to copy and distribute verbatim copies
// of this license document, but changing it is not allowed.
//

#include "deploycoretest.h"
#include "deploycore.h"
#include "deployconfig.h"
#include "libinfo.h"

#include <QTemporaryDir>
#include <QDir>
#include <QFile>
#include <QFileInfo>

namespace {

// The message handler of the unknown option error pins of the
// commandLineParser test: it collects the qCritical messages of the
// Params::parseParams method (the QCommandLineParser error text of the
// failed parse) into the buffer the pointer names. QtMessageHandler is a
// function pointer type, so the handler can not capture the buffer (a
// capturing lambda does not convert to it).
QString *capturedCriticalMessages = nullptr;

void captureCriticalMessage(QtMsgType type, const QMessageLogContext &,
                            const QString &message) {
    if (type == QtCriticalMsg && capturedCriticalMessages != nullptr) {
        *capturedCriticalMessages += message + QLatin1Char('\n');
    }
}

} // namespace

void DeployCoreTest::initTestCase() {
}

void DeployCoreTest::cleanupTestCase() {
}

void DeployCoreTest::platformCompatibility() {
    // The platform comparison is a strong (exact) comparison: a candidate
    // library satisfies a dependency only when it is built for exactly the
    // same platform as the requesting library (issue #870).
    //
    // Identical platforms are always compatible.
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win64_MinGW_Msvcrt,
                                              Platform::Win64_MinGW_Msvcrt), true);
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win64_MinGW_Ucrt,
                                              Platform::Win64_MinGW_Ucrt), true);
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win64,
                                              Platform::Win64), true);
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win64_MSVC,
                                              Platform::Win64_MSVC), true);
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win32_MSVC,
                                              Platform::Win32_MSVC), true);
    // MSVCRT and UCRT MinGW runtime sets must never be mixed
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win64_MinGW_Ucrt,
                                              Platform::Win64_MinGW_Msvcrt), false);
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win64_MinGW_Msvcrt,
                                              Platform::Win64_MinGW_Ucrt), false);
    // A flavored candidate never substitutes a generic (or different)
    // flavored platform: this stays the strong comparison of issue #870.
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win64_MinGW_Msvcrt,
                                              Platform::Win64), false);
    // The MSVC family does not match the generic platform of the same bitness
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win64_MSVC,
                                              Platform::Win64), false);
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win32_MSVC,
                                              Platform::Win32), false);
    // A plain (non flavored) Windows library IS a valid candidate for a
    // flavored parent of the same base platform (issue #889): a plain C
    // dependency (for example libzip.dll) has no runtime of its own and runs
    // next to every Windows runtime set of the same bitness. The #870
    // protection (a foreign generic runtime set is not selected while the
    // toolchain library exists) is provided by the library priority ordering
    // of the dependency scanner, see PeTest::genericDependencySelection.
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win64,
                                              Platform::Win64_MinGW_Msvcrt), true);
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win64,
                                              Platform::Win64_MinGW_Ucrt), true);
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win64,
                                              Platform::Win64_MSVC), true);
    // Different base bitness stays incompatible
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win32,
                                              Platform::Win64_MinGW_Msvcrt), false);
    // MSVC and MinGW runtime sets must never be mixed
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win64_MinGW_Msvcrt,
                                              Platform::Win64_MSVC), false);
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win64_MSVC,
                                              Platform::Win64_MinGW_Msvcrt), false);
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win64_MinGW_Ucrt,
                                              Platform::Win64_MSVC), false);
    // Different bitness or architecture stays incompatible
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win32_MinGW_Msvcrt,
                                              Platform::Win64_MinGW_Msvcrt), false);
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win64_MinGW_Msvcrt,
                                              Platform::Win_ARM_64), false);
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win64,
                                              Platform::Win32), false);
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win32_MSVC,
                                              Platform::Win64_MSVC), false);
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win64_MSVC,
                                              Platform::Win_ARM_64), false);
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::UnknownPlatform,
                                              Platform::Win64), false);
}

void DeployCoreTest::foreignRuntimeNotSelected() {
    // Reproduces the selection scenario of issue #870: a target application
    // built with the Qt MinGW UCRT toolchain has two candidate libraries for
    // one of its runtime dependencies in the deploy environment:
    //   * the library shipped with the Qt MinGW toolchain (same platform),
    //   * a foreign library (e.g. the MinGW runtime shipped by Strawberry
    //     Perl) that is only a generic Win64 library.
    //
    // The dependency scanner filters the candidates with
    // DeployCore::isPlatformCompatible(candidate, wanted) where `wanted` is
    // one of the platform types of the whole package (app bundle) pool
    // (which contains the platform of the parent library, the application)
    // and `candidate` is the platform of each candidate. The flavored
    // toolchain library is the only candidate the platform comparison
    // accepts unconditionally; the generic Strawberry Perl library is
    // accepted as a plain Windows candidate (issue #889), so it is excluded
    // from the selection by the library priority ordering
    // (toolchain/extra libraries rank above system libraries), see
    // PeTest::genericDependencySelection. A foreign library with a
    // different MinGW flavor is rejected by the platform comparison
    // itself.
    DeployConfig config;
    DeployCore::_config = &config;

    const Platform targetPlatform = Platform::Win64_MinGW_Ucrt; // the app

    // Candidate built by the target (Qt MinGW UCRT) toolchain.
    LibInfo qtToolchainLib;
    qtToolchainLib.setName("libstdc++-6.dll");
    qtToolchainLib.setPath("C:/Qt/6.10.3/mingw_64/bin/libstdc++-6.dll");
    qtToolchainLib.setPlatform(Platform::Win64_MinGW_Ucrt);

    // Foreign candidate from a third party distribution (Strawberry Perl)
    // whose MinGW runtime is detected as a generic Win64 library.
    LibInfo perlLib;
    perlLib.setName("libstdc++-6.dll");
    perlLib.setPath("C:/STRAWBERRY/PERL/BIN/libstdc++-6.dll");
    perlLib.setPlatform(Platform::Win64);

    // The Qt toolchain library is compatible with the target application.
    QCOMPARE(DeployCore::isPlatformCompatible(qtToolchainLib.getPlatform(),
                                              targetPlatform), true);
    // The Strawberry Perl library is a plain (generic) Windows library, so
    // the platform comparison accepts it as a candidate (issue #889). It is
    // not selected in the #870 scenario by the priority ordering, not by
    // this comparison.
    QCOMPARE(DeployCore::isPlatformCompatible(perlLib.getPlatform(),
                                              targetPlatform), true);

    // A foreign library with a different MinGW flavor (Msvcrt) is rejected as
    // well.
    LibInfo perlMsvcrtLib;
    perlMsvcrtLib.setName("libgcc_s_seh-1.dll");
    perlMsvcrtLib.setPath("C:/STRAWBERRY/PERL/BIN/libgcc_s_seh-1.dll");
    perlMsvcrtLib.setPlatform(Platform::Win64_MinGW_Msvcrt);
    QCOMPARE(DeployCore::isPlatformCompatible(perlMsvcrtLib.getPlatform(),
                                              targetPlatform), false);

    DeployCore::_config = nullptr;
}

void DeployCoreTest::genericWindowsFallback() {
    // The strong platform comparison (DeployCore::isPlatformCompatible)
    // accepts a plain (non flavored) Windows candidate for a flavored parent
    // of the same base platform (issue #889), so a plain C dependency (for
    // example libzip.dll, classified as a generic Win64 library) is not
    // silently dropped. Flavored candidates and non-Windows platforms keep
    // the exact-match semantics (issue #870).
    //
    // Generic candidate for a flavored parent of the same bitness.
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win64,
                                              Platform::Win64_MinGW_Msvcrt),
             true);
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win64,
                                              Platform::Win64_MinGW_Ucrt),
             true);
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win64,
                                              Platform::Win64_MSVC),
             true);
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win32,
                                              Platform::Win32_MinGW_Msvcrt),
             true);
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win32,
                                              Platform::Win32_MinGW_Ucrt),
             true);
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win32,
                                              Platform::Win32_MSVC),
             true);
    // Different base bitness is never compatible.
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win32,
                                              Platform::Win64_MinGW_Msvcrt),
             false);
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win64,
                                              Platform::Win32_MinGW_Ucrt),
             false);
    // A generic candidate of the same base platform is compatible also for
    // the (currently unused) flavored ARM platforms.
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win_ARM_64,
                                              static_cast<Platform>(
                                                  Platform::Win_ARM_64 |
                                                  Platform::MinGW_Msvcrt)),
             true);
    // Flavored candidates keep the exact-match semantics (issue #870).
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win64_MinGW_Msvcrt,
                                              Platform::Win64_MinGW_Ucrt),
             false);
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win64_MSVC,
                                              Platform::Win64_MinGW_Msvcrt),
             false);
    // A flavored candidate never matches a generic (non flavored) parent.
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win64_MinGW_Msvcrt,
                                              Platform::Win64),
             false);
    // Non-Windows and unknown platforms never match a flavored parent.
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Mac_ARM_64,
                                              Platform::Mac_X86_64),
             false);
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::UnknownPlatform,
                                              Platform::Win64_MinGW_Msvcrt),
             false);
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Unix_x86_64,
                                              Platform::Win64_MinGW_Msvcrt),
             false);
}

void DeployCoreTest::platformCompatibilityPool() {
    // The candidate is compared against the pool of the platform types of
    // the whole package (app bundle) and is accepted when it is compatible
    // with at least one of the pool platforms (issue #889). The pool is a
    // single Platform bit mask (the Platform enum is a bit mask), so the
    // pool platforms are combined with the | bit operation and accessed
    // with the & bit operation.
    //
    // An empty pool never accepts a candidate.
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win64_MinGW_Msvcrt,
                                              Platform::UnknownPlatform), false);
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win64,
                                              Platform::UnknownPlatform), false);
    // Exact match with one of the pool platforms.
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win64_MinGW_Msvcrt,
                                              Platform::Win64_MinGW_Msvcrt),
             true);
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win64_MSVC,
                                              static_cast<Platform>(
                                                  Platform::Win64_MSVC |
                                                  Platform::Win64_MinGW_Msvcrt)),
             true);
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win64_MinGW_Msvcrt,
                                              static_cast<Platform>(
                                                  Platform::Win64 |
                                                  Platform::Win64_MinGW_Msvcrt)),
             true);
    // A plain (non flavored) Windows candidate is accepted through a
    // flavored pool platform of the same base platform (issue #889).
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win64,
                                              Platform::Win64_MinGW_Msvcrt),
             true);
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win32,
                                              Platform::Win32_MSVC),
             true);
    // A flavored candidate never matches a generic (non flavored) pool: a
    // neutral package does not pull a foreign runtime set into it
    // (issue #870).
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win64_MinGW_Msvcrt,
                                              Platform::Win64),
             false);
    // A flavored candidate of another runtime family is rejected while the
    // pool contains the platform of the target toolchain (issue #870).
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win64_MinGW_Ucrt,
                                              static_cast<Platform>(
                                                  Platform::Win64_MinGW_Msvcrt |
                                                  Platform::Win64)),
             false);
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win64_MSVC,
                                              Platform::Win64_MinGW_Msvcrt),
             false);
    // A different base bitness is never compatible.
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win32,
                                              Platform::Win64_MinGW_Msvcrt),
             false);
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win64,
                                              Platform::Win32_MinGW_Msvcrt),
             false);
    // A flavored candidate of a runtime family that is not in the pool is
    // rejected even when the pool contains flavored platforms of other
    // runtime families (issue #870).
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win64_MinGW_Ucrt,
                                              static_cast<Platform>(
                                                  Platform::Win64_MSVC |
                                                  Platform::Win32_MinGW_Msvcrt)),
             false);
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Win64,
                                              static_cast<Platform>(
                                                  Platform::Win64_MSVC |
                                                  Platform::Win32_MinGW_Msvcrt)),
             true);
    // Non Windows candidates never match a Windows pool.
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Unix_x86_64,
                                              Platform::Win64_MinGW_Msvcrt),
             false);
    QCOMPARE(DeployCore::isPlatformCompatible(Platform::Mac_ARM_64,
                                              Platform::Win64),
             false);
}

void DeployCoreTest::platformStrings() {
    QCOMPARE(DeployCore::platformToString(Platform::Win64_MinGW_Msvcrt),
             QStringLiteral("win_x86_64, MinGW_Msvcrt"));
    QCOMPARE(DeployCore::platformToString(Platform::Win32_MinGW_Ucrt),
             QStringLiteral("win_x86, MinGW_Ucrt"));
    QCOMPARE(DeployCore::platformToString(Platform::Win64_MSVC),
             QStringLiteral("win_x86_64, MSVC"));
    QCOMPARE(DeployCore::platformToString(Platform::Win32_MSVC),
             QStringLiteral("win_x86, MSVC"));
    QCOMPARE(DeployCore::platformToString(Platform::Win64),
             QStringLiteral("win_x86_64"));
    QCOMPARE(DeployCore::getPlatformFromString("win_x86_64_msvcrt"),
             Platform::Win64_MinGW_Msvcrt);
    QCOMPARE(DeployCore::getPlatformFromString("win_x86_ucrt"),
             Platform::Win32_MinGW_Ucrt);
    QCOMPARE(DeployCore::getPlatformFromString("win_x86_64_msvc"),
             Platform::Win64_MSVC);
    QCOMPARE(DeployCore::getPlatformFromString("win_x86_msvc"),
             Platform::Win32_MSVC);
    QCOMPARE(DeployCore::getPlatformFromString("win_x86_64"),
             Platform::Win64);
}

void DeployCoreTest::qtRootDirQmakeDetection() {
    // The qtRootDir option (issue #788): CQtDeployer detects the
    // qmake/qmake6 executable from the bin directory of the Qt
    // installation root and uses it to parse the Qt module locations.

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    auto makeExec = [](const QString &path) {
        auto file = QFile(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.close();
        QVERIFY(QFile::setPermissions(path,
                                      QFileInfo(path).permissions()
                                      | QFileDevice::ExeOwner
                                      | QFileDevice::ExeGroup
                                      | QFileDevice::ExeOther));
    };

    // Qt 5 layout: <root>/bin/qmake
    const auto qt5Root = tmp.path() + "/qt5";
    QVERIFY(QDir(qt5Root + "/bin").mkpath(qt5Root + "/bin"));
    const auto qt5Qmake = qt5Root + "/bin/qmake";
    makeExec(qt5Qmake);
    QCOMPARE(DeployCore::findQmakeInQtRoot(qt5Root), qt5Qmake);

    // Qt 6 layout: <root>/bin/qmake6 (no qmake)
    const auto qt6Root = tmp.path() + "/qt6";
    QVERIFY(QDir(qt6Root + "/bin").mkpath(qt6Root + "/bin"));
    const auto qt6Qmake = qt6Root + "/bin/qmake6";
    makeExec(qt6Qmake);
    QCOMPARE(DeployCore::findQmakeInQtRoot(qt6Root), qt6Qmake);

    // When both executables exist the qmake is preferred
    const auto bothRoot = tmp.path() + "/both";
    QVERIFY(QDir(bothRoot + "/bin").mkpath(bothRoot + "/bin"));
    const auto bothQmake = bothRoot + "/bin/qmake";
    const auto bothQmake6 = bothRoot + "/bin/qmake6";
    makeExec(bothQmake);
    makeExec(bothQmake6);
    QCOMPARE(DeployCore::findQmakeInQtRoot(bothRoot), bothQmake);

    // A passed bin directory (without the bin sub-directory) is found too
    QCOMPARE(DeployCore::findQmakeInQtRoot(qt5Root + "/bin"), qt5Qmake);

    // A non-existing directory returns an empty path
    QCOMPARE(DeployCore::findQmakeInQtRoot(tmp.path() + "/no-such-dir"),
             QString());

    // A root without a bin directory and without qmake returns empty
    const auto emptyRoot = tmp.path() + "/empty";
    QVERIFY(QDir(emptyRoot).mkpath(emptyRoot));
    QCOMPARE(DeployCore::findQmakeInQtRoot(emptyRoot), QString());

    // A root with an empty bin directory returns empty
    const auto noQmakeRoot = tmp.path() + "/noqmake";
    QVERIFY(QDir(noQmakeRoot + "/bin").mkpath(noQmakeRoot + "/bin"));
    QCOMPARE(DeployCore::findQmakeInQtRoot(noQmakeRoot), QString());
}

void DeployCoreTest::shellExpandedGlobs() {
    // The shell (bash, zsh, ...) expands the unquoted '*' glob of the
    // command line into the separate file arguments before the tool starts
    // (issue #311, the manual testing of the PR #928): the tool must merge
    // the file list back into the single value of the option.

    // The exact scenario of the review: '-bin *.deb qtifw' expanded by the
    // shell into '-bin a.deb b.deb c.deb qtifw'.
    QStringList in1 = {"-bin", "a.deb", "b.deb", "c.deb", "qtifw"};
    QCOMPARE(DeployCore::fixShellExpandedGlobs(in1),
             (QStringList{"-bin", "a.deb,b.deb,c.deb", "qtifw"}));

    // The plain (not expanded) command line is not changed
    QStringList in2 = {"-bin", "a.deb", "-targetPackage", "pkg;target1", "qtifw"};
    QCOMPARE(DeployCore::fixShellExpandedGlobs(in2), in2);

    // A single value of the option is not changed
    QStringList in3 = {"-bin", "a.deb"};
    QCOMPARE(DeployCore::fixShellExpandedGlobs(in3), in3);

    // The boolean options before and after the glob are kept as is
    QStringList in4 = {"qtifw", "-bin", "a.deb", "b.deb", "noQt"};
    QCOMPARE(DeployCore::fixShellExpandedGlobs(in4),
             (QStringList{"qtifw", "-bin", "a.deb,b.deb", "noQt"}));

    // The glob can select the files of several options at once
    QStringList in5 = {"-bin", "a.exe", "b.exe", "-targetPackage", "pkg;target1"};
    QCOMPARE(DeployCore::fixShellExpandedGlobs(in5),
             (QStringList{"-bin", "a.exe,b.exe", "-targetPackage", "pkg;target1"}));

    // The value inlined with the '=' separator is merged too
    QStringList in6 = {"-bin=a.deb", "b.deb"};
    QCOMPARE(DeployCore::fixShellExpandedGlobs(in6),
             (QStringList{"-bin=a.deb,b.deb"}));

    // The file arguments without the option that takes the value are kept
    // as is (the parser of the tool will handle them)
    QStringList in7 = {"a.deb", "b.deb"};
    QCOMPARE(DeployCore::fixShellExpandedGlobs(in7), in7);

    // The option without the value is not changed (the parser of the tool
    // will report the missing argument)
    QStringList in8 = {"-bin", "-verbose", "3"};
    QCOMPARE(DeployCore::fixShellExpandedGlobs(in8), in8);

    // The boolean option between the value and the file arguments stops
    // the merge (the file argument belongs to the next option, not to the
    // previous one)
    QStringList in9 = {"-bin", "a.deb", "qtifw", "b.deb"};
    QCOMPARE(DeployCore::fixShellExpandedGlobs(in9), in9);
}

void DeployCoreTest::binOptionGlobExpansion() {
    // The '*' glob pattern of the bin option (issue #311): the value that
    // contains the '*' character is expanded to the files and the folders
    // that match the pattern.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    auto touch = [&tmp](const QString &name) {
        QFile file(tmp.path() + "/" + name);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("data");
        file.close();
    };

    touch("app1.exe");
    touch("app2.exe");
    touch("app3.dll");
    touch("notamatch.txt");
    QVERIFY(QDir(tmp.path() + "/sub").mkpath(tmp.path() + "/sub"));
    touch("sub/app4.exe");

    const auto cwd = QDir::currentPath();
    // The RAII guard restores the working directory on the end of the test
    // (on the QVERIFY failures too).
    struct CwdGuard {
        QString saved;
        ~CwdGuard() { QDir::setCurrent(saved); }
    } guard{cwd};
    QVERIFY(QDir::setCurrent(tmp.path()));

    // A plain name (without the '*' character) is returned as is
    QCOMPARE(DeployCore::expandGlob("app1.exe"), (QStringList{"app1.exe"}));

    // The glob selects the files that match the pattern
    QCOMPARE(DeployCore::expandGlob("app*.exe"),
             (QStringList{"app1.exe", "app2.exe"}));

    // The glob can select the files of the sub-directories
    QCOMPARE(DeployCore::expandGlob("sub/*"),
             (QStringList{"sub/app4.exe"}));

    // The bare '*' matches all the files and the folders of the directory
    QCOMPARE(DeployCore::expandGlob("*"),
             (QStringList{"app1.exe", "app2.exe", "app3.dll",
                          "notamatch.txt", "sub"}));

    // The glob without a match returns the empty list
    QCOMPARE(DeployCore::expandGlob("nope*"), (QStringList{}));
    QCOMPARE(DeployCore::expandGlob("missing-dir/*"), (QStringList{}));
}

void DeployCoreTest::commandLineParser() {
    // The command line of the tool is parsed with the QCommandLineParser
    // based Params::parseParams method of the QuasarAppLib library (the
    // review of the PR #928: the command line of the tool is parsed by
    // the official Qt command line parser, the migration to the new
    // options parser of the issue #931). The real option pipeline of the
    // tool runs in the main function of the tool: the
    // fixShellExpandedGlobs reconstruction of the shell-expanded '*' globs
    // (issue #311) and the Params::parseParams method with the options table
    // of the DeployCore class (the QCommandLineOption list) and the
    // singleOption list of the deb and the qtifw options (issue #938, the
    // flag form of their optional value). The parsed options are stored in
    // the QuasarAppUtils::Params storage that the ConfigParser of the tool
    // reads.

    // The real option pipeline of the tool (the main function).
    auto parseToolCommandLine = [](const QStringList &args) {
        return QuasarAppUtils::Params::parseParams(
                    DeployCore::fixShellExpandedGlobs(args),
                    DeployCore::avilableOptions(), {},
                    QStringList{QStringLiteral("deb"), QStringLiteral("qtifw")});
    };

    // The basic deploy command line: the dash option with the value and
    // the bare option names (the positional arguments of the parser).
    QuasarAppUtils::Params::clearParsedData();
    QVERIFY(parseToolCommandLine({"-bin", "app1,app2", "qtifw", "deb"}));
    QCOMPARE(QuasarAppUtils::Params::getArg("bin"), QString("app1,app2"));
    QVERIFY(QuasarAppUtils::Params::isEndable("qtifw"));
    QVERIFY(QuasarAppUtils::Params::isEndable("deb"));

    // The shell-expanded '*' glob of the command line is merged into the
    // single value of the option (the '-bin *.deb qtifw' command of the
    // manual testing of the PR #928).
    QuasarAppUtils::Params::clearParsedData();
    QVERIFY(parseToolCommandLine({"-bin", "a.deb", "b.deb", "c.deb", "qtifw"}));
    QCOMPARE(QuasarAppUtils::Params::getArg("bin"), QString("a.deb,b.deb,c.deb"));
    QVERIFY(QuasarAppUtils::Params::isEndable("qtifw"));

    // The value of the option can be inlined into the option argument
    // with the '=' separator of the command line.
    QuasarAppUtils::Params::clearParsedData();
    QVERIFY(parseToolCommandLine({"-bin=app1", "zip"}));
    QCOMPARE(QuasarAppUtils::Params::getArg("bin"), QString("app1"));
    QVERIFY(QuasarAppUtils::Params::isEndable("zip"));

    // The double dash form of the option is accepted by the
    // QCommandLineParser.
    QuasarAppUtils::Params::clearParsedData();
    QVERIFY(parseToolCommandLine({"--bin", "app1", "appimage"}));
    QCOMPARE(QuasarAppUtils::Params::getArg("bin"), QString("app1"));
    QVERIFY(QuasarAppUtils::Params::isEndable("appimage"));

    // The option that can take the value (the qtifw option with the
    // template path argument) and the boolean form of the same option
    // (the bare name of the command line, the positional argument with
    // the empty value of the parser).
    QuasarAppUtils::Params::clearParsedData();
    QVERIFY(parseToolCommandLine({"-qtifw", "path/to/template"}));
    QCOMPARE(QuasarAppUtils::Params::getArg("qtifw"), QString("path/to/template"));

    QuasarAppUtils::Params::clearParsedData();
    QVERIFY(parseToolCommandLine({"qtifw"}));
    QVERIFY(QuasarAppUtils::Params::isEndable("qtifw"));
    QCOMPARE(QuasarAppUtils::Params::getArg("qtifw"), QString(""));

    // The flag form of the deb and the qtifw options (issue #938): the
    // 'cqtdeployer -bin app --noQt --deb --qtifw' command line of the issue
    // (the issue writes the '--qifw' name, the real name of the Qt
    // Installer Framework option is 'qtifw', the 'qif' option was renamed to
    // 'qtifw' in the issue #738) creates both packages with the default
    // templates: the deb and the qtifw options are set with the empty value
    // (the isEndable form of the options, the default templates of the
    // packages) and the option tokens that follow them are parsed as the
    // options (the singleOption repair of the flag form of the optional
    // value options of the tool).
    QuasarAppUtils::Params::clearParsedData();
    QVERIFY(parseToolCommandLine({"-bin", "app", "--noQt", "--deb", "--qtifw"}));
    QCOMPARE(QuasarAppUtils::Params::getArg("bin"), QString("app"));
    QVERIFY(QuasarAppUtils::Params::isEndable("noQt"));
    QVERIFY(QuasarAppUtils::Params::isEndable("deb"));
    QCOMPARE(QuasarAppUtils::Params::getArg("deb"), QString(""));
    QVERIFY(QuasarAppUtils::Params::isEndable("qtifw"));
    QCOMPARE(QuasarAppUtils::Params::getArg("qtifw"), QString(""));

    // The single dash flag forms of the deb and the qtifw options with the
    // option tokens that follow them (the '-deb -bin app -qtifw -zip'
    // command line: the deb and the qtifw options are the flags and the
    // '-bin' and the '-zip' options are parsed).
    QuasarAppUtils::Params::clearParsedData();
    QVERIFY(parseToolCommandLine({"-deb", "-bin", "app", "-qtifw", "-zip"}));
    QVERIFY(QuasarAppUtils::Params::isEndable("deb"));
    QCOMPARE(QuasarAppUtils::Params::getArg("deb"), QString(""));
    QCOMPARE(QuasarAppUtils::Params::getArg("bin"), QString("app"));
    QVERIFY(QuasarAppUtils::Params::isEndable("qtifw"));
    QCOMPARE(QuasarAppUtils::Params::getArg("qtifw"), QString(""));
    QVERIFY(QuasarAppUtils::Params::isEndable("zip"));

    // The deb option without the value at the end of the command line and
    // at the '--' separator (the '-bin app -deb' and the '-bin app -deb --'
    // command lines: the dashed option without the value is the flag form
    // of the option, it is not the 'Missing value after' error of the
    // QCommandLineParser).
    QuasarAppUtils::Params::clearParsedData();
    QVERIFY(parseToolCommandLine({"-bin", "app", "-deb"}));
    QCOMPARE(QuasarAppUtils::Params::getArg("bin"), QString("app"));
    QVERIFY(QuasarAppUtils::Params::isEndable("deb"));
    QCOMPARE(QuasarAppUtils::Params::getArg("deb"), QString(""));

    QuasarAppUtils::Params::clearParsedData();
    QVERIFY(parseToolCommandLine({"-bin", "app", "-deb", "--"}));
    QVERIFY(QuasarAppUtils::Params::isEndable("deb"));
    QCOMPARE(QuasarAppUtils::Params::getArg("deb"), QString(""));

    // The value form of the deb and the qtifw options is not changed by the
    // flag form repair (the '-deb path/to/templates' and the
    // '-qtifw=path/to/template' command lines: the custom template paths of
    // the packages, the separated and the inlined value forms).
    QuasarAppUtils::Params::clearParsedData();
    QVERIFY(parseToolCommandLine({"-deb", "path/to/templates",
                                  "-qtifw=path/to/template"}));
    QCOMPARE(QuasarAppUtils::Params::getArg("deb"), QString("path/to/templates"));
    QCOMPARE(QuasarAppUtils::Params::getArg("qtifw"), QString("path/to/template"));

    // The init option: the bare form (the positional argument with the
    // empty value) and the documented '-init multi' form of the command
    // line (the level of the initialization).
    QuasarAppUtils::Params::clearParsedData();
    QVERIFY(parseToolCommandLine({"init"}));
    QVERIFY(QuasarAppUtils::Params::isEndable("init"));
    QCOMPARE(QuasarAppUtils::Params::getArg("init"), QString(""));

    QuasarAppUtils::Params::clearParsedData();
    QVERIFY(parseToolCommandLine({"-init", "multi"}));
    QCOMPARE(QuasarAppUtils::Params::getArg("init"), QString("multi"));

    // The boolean options of the command line (the clear and the
    // force-clear flags, the positional arguments of the parser).
    QuasarAppUtils::Params::clearParsedData();
    QVERIFY(parseToolCommandLine({"clear", "force-clear"}));
    QVERIFY(QuasarAppUtils::Params::isEndable("clear"));
    QVERIFY(QuasarAppUtils::Params::isEndable("force-clear"));

    // The repeated option: the last value wins (the same rule as the old
    // parser of the QuasarAppLib).
    QuasarAppUtils::Params::clearParsedData();
    QVERIFY(parseToolCommandLine({"-bin", "app1", "-bin", "app2"}));
    QCOMPARE(QuasarAppUtils::Params::getArg("bin"), QString("app2"));

    // The help option of the command line: the option is registered in
    // the QCommandLineParser and the info mode of the DeployCore::getMode
    // function is selected by the parsed option.
    QuasarAppUtils::Params::clearParsedData();
    QVERIFY(parseToolCommandLine({"-h"}));
    QVERIFY(QuasarAppUtils::Params::isEndable("h"));

    // The bare version token of the command line is the positional
    // argument of the parser (the option name of the options table is
    // 'version' as well, so the info mode of DeployCore::getMode is
    // selected by the parsed positional argument).
    QuasarAppUtils::Params::clearParsedData();
    QVERIFY(parseToolCommandLine({"version"}));
    QVERIFY(QuasarAppUtils::Params::isEndable("version"));

    // The unknown dashed option of the command line is a hard error (the
    // QCommandLineParser error). The parser runs in the
    // QCommandLineParser::ParseAsLongOptions single dash word option mode
    // (the QuasarAppLib update of the issue #941, the mode the Qt tools -
    // uic, rcc - parse their arguments with): the unknown single dash
    // option is reported by the name that the user typed it (the native
    // error text of the Qt library), not by the character list of the
    // compacted short option mode of the default Qt parsing mode.
    {
        QString criticalMessages;
        capturedCriticalMessages = &criticalMessages;
        qInstallMessageHandler(captureCriticalMessage);
        const bool nopeParsed = parseToolCommandLine({"-nope"});
        qInstallMessageHandler(nullptr);
        capturedCriticalMessages = nullptr;
        QVERIFY(!nopeParsed);
        QVERIFY2(criticalMessages.contains(QLatin1String("Unknown option 'nope'.")),
                 qPrintable(QStringLiteral(
                     "The '-nope' token was not reported as the unknown option "
                     "'nope': %1").arg(criticalMessages)));
    }

    // The two unknown options of the command line are listed by their
    // names (the plural native Qt error text of the parser).
    {
        QString criticalMessages;
        capturedCriticalMessages = &criticalMessages;
        qInstallMessageHandler(captureCriticalMessage);
        const bool bothParsed = parseToolCommandLine({"-nope", "-nada"});
        qInstallMessageHandler(nullptr);
        capturedCriticalMessages = nullptr;
        QVERIFY(!bothParsed);
        QVERIFY2(criticalMessages.contains(QLatin1String("Unknown options: nope, nada.")),
                 qPrintable(QStringLiteral(
                     "The '-nope -nada' tokens were not reported as the unknown "
                     "options 'nope, nada': %1").arg(criticalMessages)));
    }

    // The unknown argument without the '-' prefix is the positional
    // argument of the parser: it is stored with the empty value and the
    // parse is successful (the rules of the QCommandLineParser).
    QuasarAppUtils::Params::clearParsedData();
    QVERIFY(parseToolCommandLine({"nope"}));
    QVERIFY(QuasarAppUtils::Params::isEndable("nope"));

    // The value option without the value argument is a hard error (the
    // 'Missing value after' error of the QCommandLineParser).
    QVERIFY(!parseToolCommandLine({"-bin"}));

    // The value option takes the next argument of the command line as the
    // value (the rules of the QCommandLineParser: the value is taken from
    // the next argument), even when the next argument starts with the '-'
    // prefix: the '-qtifw' argument of the '-bin -qtifw' command line is
    // the value of the '-bin' option. The '-qtifw' argument is the flag
    // form of the qtifw option (issue #938), so the singleOption repair
    // rewrites it to the '--qtifw=' empty value form before the
    // parse and the '-bin' option takes the repaired argument as its value
    // (the argument is consumed as the value of the '-bin' option, the
    // qtifw option is not set by the command line).
    QuasarAppUtils::Params::clearParsedData();
    QVERIFY(parseToolCommandLine({"-bin", "-qtifw"}));
    QCOMPARE(QuasarAppUtils::Params::getArg("bin"), QString("--qtifw="));
    QVERIFY(!QuasarAppUtils::Params::isEndable("qtifw"));

    // The failed parse of the command line clears the storage of the
    // options of the tool (the parseParams method drops the parsed data
    // of the previous call).
    QuasarAppUtils::Params::clearParsedData();
    QVERIFY(parseToolCommandLine({"-bin", "app1", "zip"}));
    QVERIFY(QuasarAppUtils::Params::isEndable("zip"));
    QVERIFY(!parseToolCommandLine({"-nope"}));
    QVERIFY(!QuasarAppUtils::Params::isEndable("zip"));
}

void DeployCoreTest::executableDir() {
    // The directory of the executable file of the running process (the
    // review of the PR #928): the method must return the directory of
    // the running executable (the QCoreApplication instance of the test
    // process is available, so the QCoreApplication::applicationDirPath
    // method of the Qt is used). The empty value of the method is a
    // hard error for the deploy environment of the tool: the empty path
    // of the QDir class is the current working directory, so the empty
    // appDir puts the working directory into the ignore environment and
    // rejects the libDir options (the macOS CI hosts of the issue #311).
    const QString dir = DeployCore::executableDir();
    QVERIFY2(!dir.isEmpty(), "The executableDir method must not return the empty string");
    QVERIFY2(QFileInfo(dir).isDir(), "The executableDir method must return an existing directory");
    // The running executable file is located in the directory.
    const QString exe = QCoreApplication::applicationFilePath();
    QVERIFY2(QFileInfo(QDir(dir).filePath(QFileInfo(exe).fileName())).isFile(),
             "The executableDir method must return the directory of the running executable");
    QCOMPARE(QFileInfo(exe).absolutePath(), dir);
}

// Standard stand-alone QTest entry point, see the Qt test tutorial:
// https://doc.qt.io/qt-6/qttestlib-tutorial1-example.html
QTEST_GUILESS_MAIN(DeployCoreTest)