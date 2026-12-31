# Change log 

## CQtDeployer (upcoming release)

### What's Changed

* Fixed the `deb` and the `qtifw` options of the command line (issue #938): the `cqtdeployer -bin app --noQt --deb --qtifw` command creates both packages with the default templates of the tool now - the `deb` and the `qtifw` options take an optional value (the path to the custom template of the package), but the `QCommandLineOption` class has no "optional value" mode, so the options are registered in the options table as the value options of the `QCommandLineParser` and the dashed form of the option that is not followed by a value (the end of the command line, the `--` separator or the next option token) was swallowed by the parser as a missing value ("Missing value after '--qtifw'." error) or as the value of the option (the `--deb --qtifw` command line stored the `--qtifw` argument as the value of the `deb` option and the `qtifw` package was not created). The `singleOption` list of the `Params::parseParams` method of the QuasarAppLib library (disabled by default) repairs the flag form of the command line: the tool passes the `deb` and the `qtifw` names, and the bare token of such an option that is not followed by the value is rewritten to the empty value form (`-deb=` / `--qtifw=`), so the parser stores the empty value of the option (the `isEndable` form of the option, the default template of the package) and the next argument of the command line is parsed as the option - the value form of the options (`-deb path/to/templates`, `-qtifw=path/to/template`) is not changed, and the `-option=value` form also accepts the template paths that start with the '-' character - the `DeployCoreTest::commandLineParser` test pins the flag form of the command line of the issue and the value forms of the options, and the `md/Options.md` documentation describes the optional value of the options
* Updated the QuasarAppLib submodule to the commit with the native single dash parsing of the command line options (issue #941): the `Params::parseParams` method runs the `QCommandLineParser` in the `ParseAsLongOptions` single dash word option mode (the mode the Qt tools - uic, rcc - parse their arguments with), so a single dash token that is not the name of a registered option is reported as the unknown option with the name that the user typed it (`-nope` -> `Unknown option 'nope'.`, not the character list of the old compacted short option mode `Unknown options: n, o, p, e.`), the compacted short option form of the default Qt parsing mode is not accepted anymore and the unknown option error is the native error text of the Qt library; the custom code for the parsing of the options of the tool is cleaned up: the deprecated `deploySystem-with-libc` option support is removed from the command line parsing of the `ConfigParser` class (the option is deprecated since CQtDeployer 1.5 - the `deploySystem` option is the replacement), the unknown options documentation is synced with the native Qt error format and the `DeployCoreTest::commandLineParser` test pins the native unknown option error of the tool
* The QuasarAppLib submodule is updated to the QCommandLineParser-based Params API and the command line is migrated to it (issue #931): the available options are described with the standard Qt `QCommandLineOption` class now (the `OptionData` class and the `OptionsDataList` type are removed from the library), so the `DeployCore::avilableOptions()` method returns the `QList<QCommandLineOption>` options table that the `Params::parseParams` method takes for the command line parsing - the boolean options of the tool are registered as the flags of the `QCommandLineParser` (they take no value, the bare tokens and the dashed forms of the names work), the other options are registered with their value placeholders and the examples of the options are folded into the descriptions - and the help page is printed strictly according to the rules of the `QCommandLineParser` class: the help text is generated from the options list (`QCommandLineParser::helpText`) so it always matches the real command line behavior - the deprecated options support is dropped: the deprecated options are not supported anymore, the `qif` alias of the `qtifw` option is removed from the options table, from the command line parsing and from the JSON configuration file (the `qtifw` option and the `"qtifw"` key in the JSON config file are the only names of the Qt Installer Framework option)
* Added macOS (ARM64) support: Mach-O binary scanning with the LIEF backend, a DYLD-based run script without binary rewriting, macOS (ARM64) CI/CD on GitHub Actions, the DMG packaging of the CQtDeployer.app bundle and the graceful QIF skip (the QIFW tools are not published for macOS) by @EndrII in https://github.com/QuasarApp/CQtDeployer/pull/864
* Added the macOS documentation: the "CQtDeployer for macOS" article, the macOS usage examples and the platform support notes in https://github.com/QuasarApp/CQtDeployer/pull/864
* Renamed the `qif` option to `qtifw` (issue #738); the old `qif`/`-qif` names and the `"qif"` key in the JSON config file are not supported anymore (the deprecated options support is dropped, issue #931)
* Added the unit test of the staged macOS Qt Installer Framework binaries: the MacOS test verifies now that the `binarycreator` and the `installerbase` of the `binaries/mac` folder are universal Mach-O binaries with a valid x86_64 and arm64 slice pair and a code signature of the arm64 slice, so the Apple Silicon (M2) support of the staged QIFW tools is enforced on every build (issue #896)
* Added the DMG backend (issue #899): the `dmg` option creates now the real DMG packages with the `hdiutil` tool of the macOS system (the same way the `deb` backend uses the `dpkg-deb` tool of the Linux system) - the DMG volume contains the deployed package (the ready-to-use application), the application icon, the README file with the name/description/version/publisher of the package and the `Applications -> /Applications` symbolic link of the standard drag-to-install UX - the `dmgOut` option sets the name of the output file (`<name>.dmg` by default), the macOS release asset is the DMG package of the flat single self-deploy config now (the `md/macOS.md` documentation of the `CQtDeployer_*_dmg` release asset is real), and the `dmg` option is not an alias for the `qtifw` option anymore (issue #884, the `qtifw`/`qif` options are unchanged)
* Added the `-license` option (issue #456): the option sets the license file that is inserted into the installer, the deb and the DMG packages - the Qt Installer Framework installer (the `qtifw` option) shows the license as an agreement before the installation starts (the license file is copied into the meta directory of the package of the installer template and the `Licenses` element is added to the `package.xml` of the package - the `config.xml` file of the installer does not support the license agreement elements in the Qt Installer Framework versions 4.x: the `binarycreator` tool rejects the unknown elements of the `config.xml` file), the deb packages get the license into the `usr/share/doc/<package>/copyright` file (the standard location of the license text of the Debian policy) and the DMG packages get the license into the root folder of the DMG volume (the standard way the macOS DMG files ship the license text, the original file name is kept)
* Added the `*` wildcard support for the target selectors (issue #311): the selector of the `-targetPackage`, `-icon`, `-runScript`, `-extraDepends`, `-disableShortCut` and the `-disableRunScript` options was a case-insensitive `contains` substring match, so a selector could select several targets without a visible reason. Now a selector that does not contain the `*` character must equal the target name exactly (case-insensitive) and a selector that contains the `*` character is a glob pattern: every `*` matches any sequence of characters, so one selector can select several targets explicitly (example: `-targetPackage winPackage;win*`). All the arguments of the tool that select a target use the single `DeployConfig::getTargetsListByFilter()` selector and the `DeployTargetTest` test verifies the option pipeline of every target argument with the exact and the glob selectors The same exact/glob selector semantics are supported now for all the choosers of the tool (the review of the PR #928 "But we must support it for all choosers"): the package name chooser of the package options (the `-name`, `-description`, `-deployVersion`, `-releaseDate`, `-publisher`, `-homePage`, `-prefix`, `-extraData`, `-tr`, `-binOut`, `-qmlOut`, `-libOut`, `-trOut`, `-pluginOut`, `-recOut`, `-extraDataOut`, `-installDirDeb`, `-debOut`, `-zipOut`, `-appimageOut`, `-dmgOut`, `-qmlDir`, `-extraPlugin`, `-enablePlugins` and the `-disablePlugins` options) was an exact `contains` match of the package name, now the same single `DeployConfig::getPackagesListByFilter()` selector is used for every argument of the tool that selects a package (the plain selector must equal the package name exactly, case-insensitive, and the `*` glob pattern can select several packages, example: `-name win*Package;Windows Package`), the `DeployPackageTest` test verifies the package options pipeline with the exact and the glob selectors, and the `DeployConfigTest` test verifies the package selector itself
* Made the `*` glob of the issue #311 work with the command line of the tool (the manual testing of the PR #928: the `*` selector was incompatible with the other options of the tool, because the shell expands the unquoted glob of the command line (for example the `-bin *.deb qtifw` command) into the separate file arguments before the tool starts, while the parser of the tool expects the single value with the `,` separator of the list options): the `DeployCore::fixShellExpandedGlobs()` function merges the file arguments of the shell-expanded glob back into the single value of the option (the `cqtdeployer -bin *.deb qtifw` command works now the same way as the `cqtdeployer -bin '*.deb' qtifw` command: every file of the glob is deployed), the `-bin` option supports the `*` glob pattern in the value too (the `DeployCore::expandGlob()` function expands the value that contains the `*` character to the files and the folders that match the pattern, the pattern without a match prints the warning), and the `DeployCoreTest` test verifies the reconstruction of the shell-expanded command line and the glob expansion of the `bin` option
* Migrated the command line parsing of the tool to the new options parser (the review of the PR #928: instead of the own `DeployCore::parseCommandLine` pipeline of the branch, the command line of the tool is parsed now by the QCommandLineParser-based `Params::parseParams` method of the QuasarAppLib library, the `QCommandLineOption` options table of the `DeployCore::avilableOptions()` method is the single source of the command line options, issue #931): the `DeployCore::fixShellExpandedGlobs()` reconstruction of the shell-expanded `*` globs (issue #311) is kept as the first step of the option pipeline of the `main` function of the tool, the `-option value`, the `-option=value` and the `--option value` forms of the command line and the bare flag form of the distribution options work (the boolean options are the flags of the parser and they take no value), the unknown dashed options are rejected by the parser, the missing values are the errors of the parser and the `DeployCoreTest::commandLineParser` test runs the real option pipeline of the tool with every form of the command line
* Fixed the macOS CI failure of the PR #928 (the `QCoreApplication::applicationDirPath: Please instantiate the QApplication object first` warning and the `Failed to set libDir path!` error of the `deployTest` targets): the directory of the executable file of the tool was taken from the `QCoreApplication::applicationDirPath` method of the Qt, and the method returns the empty string and prints the warning for the processes without the `QCoreApplication` instance - the empty value of the `appDir` variable of the deploy configuration puts the current working directory (the empty path of the `QDir` class) into the ignore environment and rejects the `libDir` options that point to the child directories of the working directory. The new `DeployCore::executableDir()` method uses the `QCoreApplication::applicationDirPath` method of the Qt when the `QCoreApplication` instance of the process is available and resolves the path of the executable file with the system API of the host platform otherwise (the `/proc/self/exe` link of the Linux, the `_NSGetExecutablePath` function of the macOS and the `GetModuleFileName` function of the Windows, the same mechanism of the old `QuasarAppUtils::Params::getCurrentExecutableDir` method of the QuasarAppLib library), the `ConfigParser` constructor and the `toolKitEnv` methods of the `QIF` and the `AppImage` distributions use the method now, the empty value of the `appDir` variable is not added to the ignore environment anymore, and the `DeployCoreTest::executableDir` test verifies that the method returns the directory of the running executable
* Rewrote the tests of the selector of the issue #311 for the real input channels of the tool (the review of the PR #928: "please rewrite tests for this functionality. we must test next cases: user uses regular expression for in the console as a value of argument, user uses regular expression for the config"): the new `DeploySelectorTest` test class runs the real command line pipeline of the tool (the `DeployCore::fixShellExpandedGlobs()` merge of the shell-expanded `*` globs and the QCommandLineParser-based `Params::parseParams()` method with the options table of the `DeployCore::avilableOptions()` method) and the real configuration file pipeline of the tool (the `ConfigParser::loadFromFile()` method that reads the JSON keys of the `-confFile` file into the single `QuasarAppUtils::Params` storage) with the real option pipeline of the `ConfigParser` class (the `initPackages`, the `configureTargets` and the `initDistroStruct` methods), so the selector is verified for the value of a command line argument and for the value of a key of the configuration file: the exact (case-insensitive) selector of the target and of the package, the `*` glob pattern, the selectors without a match and the regular expression values of the user (the regular expression special characters of a selector are matched literally, the `*` is the only pattern character of the tool, so a regular expression like `win.*` or `win\d+` selects nothing and the tool prints the "no matches were found for this pattern" warning instead of selecting the targets silently); the `DeployTargetTest` and the `DeployPackageTest` tests set the options of the tool with the real command line pipeline too (the direct `Params::setArg()` injection is gone), and the `md/Packing.md` documentation describes the selector of the command line and of the configuration file and the behavior of the regular expression values of the selectors

## CQtDeployer v1.6.2265

### What's Changed

* Added sources into documentation by @EndrII in https://github.com/QuasarApp/CQtDeployer/pull/727
* Added article for building cqtdeployer on arm platforms by @EndrII in https://github.com/QuasarApp/CQtDeployer/pull/726
* Update zip submodule by @EndrII in https://github.com/QuasarApp/CQtDeployer/pull/730
* Added the qml files dialogs test by @EndrII in https://github.com/QuasarApp/CQtDeployer/pull/729
* Added the dynamic detection qt version and qt platform properties by @EndrII in https://github.com/QuasarApp/CQtDeployer/pull/733
* Fix warning: ``run qmake file! execve: Permission denied`` by @EndrII in https://github.com/QuasarApp/CQtDeployer/pull/732


## CQtDeployer 1.6.2227

### New features

- Move to Cmake build system
- Refactoring all project structure
- Improved QML parser 
- Add support qt 6.4 
- Added support (snap version) deploy apps that was buildet with Qt from system

### Fixes

- Fixed snap version of cqtdeployer
- Fixed deploy of windows apps
- Fixed documentation web city (added support of backend search engine)

### New options of the build 

- **CQT_DEPLOYER_TESTS** "This option disables or enables tests of the CQtDeployer project. By Default enabled
- **CQT_DEPLOYER_TOOL** "This option disables or enables example app of the CQtDeployer project. By Default enabled


## CQtDeployer v1.5.4.17

### Bug fixes :

* Update qifw to 4.4 by @EndrII in #701

## CQtDeployer v1.5.4.16 

### Bug fixes :

* Added support of the binarycreator option by @EndrII in #700


## CQtDeployer v1.5.4.15

### Bug fixes :

* Added support the QtShaderToolsModule by @EndrII in #697


## CQtDeployer v1.5.4.14

### Bug fixes :

* Fix qifw in cqtdeployer of the snap-store, by @EndrII in #693
* Fix deploy network module (Qt6) by @EndrII in #692


## CQtDeployer v1.5.4.13

### Bug fixes :

* Added new option for change archive format of qifw by @EndrII in #689


## CQtDeployer v1.5.4.12

### Bug fixes :

* Allow to deploy libstdc++ library by @EndrII in #684
* Added 'platform' option by @EndrII in #687


## CQtDeployer v1.5.4.11

### Bug fixes :

* Update qifw by @EndrII in #675
* Add a 'disable pe library' option by @EndrII in #678
* Add support for gcc4 by @EndrII in #679
* Add support search targets from the path by @EndrII in #683


## CQtDeployer v1.5.4.10

### Bug fixes :

* Simple bug fixes update CQtDeployer v1.5.4.10

## CQtDeployer v1.5.4.8

### Bug fixes :

* Little grammar fixes for Readme by @Kickoman in #666
* Arm build by @EndrII in #670
* Added support folders for the tr option by @EndrII in #673

## CQtDeployer v1.5.4.7 

### Bug fixes :

* Fix windows shortcuts by @EndrII in #658
* Fix deploy icons by @EndrII in #660 and @EndrII in #662
* Add manual tests for icons option by @EndrII in #664


## CQtDeployer v1.5.4.3

### Bug fixes :

* Fix custom icons #659

## CQtDeployer v1.5.4.3

### Bug fixes :
Fix custom icons #659

## CQtDeployer 1.5.4


### New options 

* qifConfig - Sets a custom path to the configure file of the qt ifw installer. By default it is qif/config/config.xml  #653
* qifPackages - Sets a custom path to the packages directories. By default it is qif/packages #653
* qifResources - Sets a custom path to the resources files. By default this option is skipped #653
* debOut -  Sets name of the output debian file. This option can be work with multiple packages
* zipOut - Sets name of the output zip arrhive. This option can be work with multiple packages

### Bug fixes :

* fixed crossdeploy linux -> windows #652 


## CQtDeployer 1.5.3

### New options 

* installDirDeb - Sets install target directory for debian  package (by default it is /opt path) #640 
* installDirQIFW - Sets install target directory for installers (by default it is /home path) #640 

### Bug fixes 

* Fix warning on installer fix #628
* Added support validation input options of the command line fix #421 
* Added Error message for conflict between libDir and targetDir options #629 

## CQtDeployer 1.5.2

### New parameters

* Added **qifOut** option for set name of the output installer
* Added **disableRunScript** option for disabling the generation of run script for selected targets
* Added **disableShortCut** option for disabling the generation of shortcut for selected targets

### Fixes

* Fix documentation
* Fix deploy openssl libraries

## CQtDeployer 1.5.1 

### Fixes

* Fix deploy multi target Debian packages
* Fix deploy qt6 qml applications


Change log for all versions of the CQtDeployer.

## CQtDeployer 1.5.0

### New features

- Added new theme of qif installer "quasarDark".
- Added support of work with custom template for qif option.
- Added support of debian packages.
- Added support icons for targets. now the icon option work with targets but not packages.
- Added support of the control custom translation files. 
- Added support the deploy nonexecutable data. (extraData option)
- Added envirement variables for deployed applications.
- Added support of the generate deb packages.
- Added support of the generate zip arrhives.
- Added support create a qif installer using custom template
- Added command of init default qif of deb template (getDefaulttemplate)
- Added support of import custom launch scripts
- Added support of md5 packages hashes
- Added support of Qt6.1 

### Fixes

- Fixed stability for the deploySystem option on windows
- Fixed verbose log.
- Fixed general output log.
- Fixed typo errors in log.
- Fixed crossdeploy of the arm distributions. 
- Fixed deploy Qt6 qml 
- Fixed powershell commands on Windows
- bug fixes and improvements.


### New Envirement Variables

- CQT_RUN_FILE - This variable contains path to the run script of the using application.
- CQT_PKG_ROOT - This variable contains path to root of the current package.

### New parameters

- zip - create a ZIP archive for deployable programs
- deb - Create the deb package for deployment programm
- homepage - Sets the homepage url for a package
- noQt - Ignors the error of initialize of a qmake. Use only if your application does not use the qt framework
- allowEmptyPackages -  Allows configure the empty packages.  
- getDefaultTemplate - Extracts defaults deb or qif templates.
- tr -  Adds qm files into the translations folder.
- extraData - Adds the extra files or directories like a target. The selected directory will be copy to the extraDataOut location with save own structure.
- extraDataOut - Sets path to extra data files out directory.
- prefix - Sets the prefix for the package relatively a target directory
- homePage - Sets the homepage url for a package
- binPrefix - Sets prefix for bin option.
- noHashSum - Disables campute hashes of packages

### Deprecated and removed options

- deploySystem-with-libc - instead of this option use the deploySystem option.
- allQmlDependes - instead of this option use the qmlDir option.

## CQtDeployer 1.5.0 Alpha

### Corrections

- bug fixes and improvements.

### New Features

- Added a new Theme for qif installer "quasarDark".

### New options

- zip - create the ZIP arhive for deployement programm


## CQtDeployer 1.4.7

### Corrections

- Fixed deploy the qxcb plugin. #438
- Fixed deploy the qtGui module. #446

### New Features

- Added support of Qt6 #437
- Added support of Qt installer Framework 4 (with improved command line interface experience) #436

## CQtDeployer 1.4.6

### Corrections

- Fixed deploy sql drivers #367
- Fixed algorithm of deploy libraryes. #423 #371
- Fixed working with a qt from the linux system repository. (classic instaler only) #422
- Fixed snap version of cqtdeployer, added support for qmake search by RPATH #424 #420
- Fixed help message.
- Minor bug fixes and improvements.
- Removed deprecated option extractPlugins. #371

### New options

- noQt - Ignore the error of initialize of a qmake. Use only if your application does not use the qt framework.

## CQtDeployer 1.4.5

### Corrections

- Optimized project deployment performance. 60% faster.
- Optimized output size of distributions. Size reduced by 25%.
- Fixed display of shortcuts after installing deployed applications.
- Fixed launching applications with spaces in the name. Thanks ahndee (#384)
- Fixed deployment of the Renderer plugin.
- Minor bug fixes and improvements.

### New Features

- Added a new deployment plugin management system.

### New options

- extraPlugin - sets an additional path to third-party application plug-in
- enablePlugins - enables additional plugins for distribution.
- disablePlugins - disables plugins for distribution.

## CQtDeployer 1.4.4

### New options
- qifFromSystem - force use system binarycreator tool of qif from path or qt.


## CQtDeployer 1.4.3
### Fixes
- Fixed display of the application downloaded from the snap store and installers in the ubuntu 20.04 application settings menu

### New features
- added support recursive ignore for ignoreEnvirement #356

### New options
- noRecursiveiIgnoreEnv - Disables recursive ignore for ignoreEnv option.



## CQtDeployer 1.4.2
### Fixes

- fixed #337 (error generate installer with custom name)
- fixed #338 (windows version collect pdb files)
- fixed #339 (error of show all help messages)
- fixed #340 (cqdeployer don't added a targets dirs into "ignore")
- fixed #341 (The clear option don't delete old installer)


## CQtDeployer 1.4.1

### Fixes
- Fixed Not deploying platformthemes (#324)
- Fixed create shortcuts on windows (#322)
- Minor improvements and fixes


## CQtDeployer 1.4.0
### Fixes
- Fixed The help output in the console, now the actual size of the console is recounted before the output, which allows you to correctly transfer text.
- Fixed work with the deployment of Qt plugins. Now plug-ins do not extract all system dependencies, but only qt. Extract system dependencies caused applications to crash due to incompatible plugin libraries.
- Minor bug fixes and improvements.

### New features
- Added support for qmake search from the system environment.
- Added the ability to initialize the repository for further packaging, similar to git init.
- Added support for Qt Install Framework packages. Now you can pack the distribution into the installer.
- Added the ability to split the final distribution into several packages.
- Added the ability to unify the creation of packages for the final distribution.
- Added support for adding custom scripts to application launch scripts.
- Added support for extracting system dependencies for Windows.
- Added support for RPATH for Linux. Now cqtdeployer can independently determine the necessary qmake to deploy the application.
- Added support for finding the required dependency by library name.
- Added support for Qt libraries from Linux distributions repositories.
- Added new alias for the run command (cqt and cqtdeployer.cqt) for fast deploy of applications.
- Added support the native name of command for windows. Now you can run a cqtdeployer from cqtdeployer commnad in cmd and powershell.

### New options
- init - will initialize cqtdeployer.json file (configuration file). For example: "cqtdeployer init" - to initialize the configuration of a base package. "cqtdeployer -init multi" - to initialize the configuration of several packages.
- noCheckRPATH - disables the automatic search for paths to qmake in executable files (Linux only).
- noCheckPATH - disables the automatic search for paths to qmake in the system environment.
- extractPlugins - forces to extract all plug-in dependencies.
- qif - creates an installer at the end of the deployment.
- extraLibs - adds a template for an additional library, which should be included in the distribution.
- customScript - adds a custom script to the startup script of the application.
- -targetPackage [package; tar1, package; tar2] - used to form packages, denotes lists of target files for specific packages.
- recOut - indicates in which folder the resources will be added after deployment.
- name - sets the name of the package.
- description - sets the package description
- deployVersion - sets the package version
- releaseDate -  sets the release date of the package.
- icon -  sets the package icon.
- publisher - sets the publisher of the package.
- qifStyle - Sets the path to the CSS style file or sets the default style. Available styles: quasar
- qifBanner - Sets path to the banner png file.
- qifLogo - Sets path to the logo png file.

## CQtDeployer 1.3.2
- Fixed #218 (The CQtDeployer adding sh scripts for target libraries.)
- Fixed #217 (The Qmake option did not work with the configuration file.)
---

## CQtDeployer 1.3.1
- Fixed a task #191 (ignore command for plugins)
- Fixed a task #192  (invalid paths when creating) 
- Fixed absalute pathes of deployement file (see [confFile](DeployConfigFile.md))
---

## CQtDeployer 1.3.0
- Added support of qt.conf for Linux
- Added support of config file for project (deploy.json) with all rules of deployment, for create deploy.json use flag -confFile [./path/to/file.json],
- Added support of output dirs for all deployement files #145,
- Added support of deploy WebEngine #146
- Added support multi package in cqtdeployer installer 
- Renamed project from Console-QtDeployer to CQtDeployer #139
- Fixed deployment of system libs in linux #172
- Added new tests of application
- Removed flag noLibC and added flag deploySystem-with-libc. If you need libc in the program, use the deploySystem-with-libc flag, and if not, use deploySystem.
- The always-overwrite flag has been replaced with noOverwrite, now all files are overwritten by default, use noOverwrite to disable overwriting.
---

## CQtDeployer 1.2.3
- Added support of qt.conf for Windows builds  #130 
- Fixed bug #129 now the 'clear' flag  remove only copied files.
- Fixed ignoreEnv flag 
- Fixed deploySystem flag
---

## CQtDeployer 1.2.2
- Added new flag noLibc for ignore libc and li-linux libs 
- Fixed bug #125 Deployed system lib (working with simple projects, for big projects no recommended)
- Fixed ignoreEnv flag 
---

## CQtDeployer 1.2.1
- Added new ignore flag (ignoreEnv). This flag disables unnecessary environment 
- Added support QIFW (online installer for windows and Other Linux distributives)
- Added support update for windows and Other Linux distributives (not snap)
- Fixed bug #116 (copy files from removable media)
- Fixed bug #115 (create target in folder with russean name) 
- Fixed big size of msvc version 
- FIxed crossdeploy Linux >> Windows
- Removeв old build scripts
---

## CQtDeployer 1.2.0
- Added own qml dependecies scaner.
- Moved to used a new [PE-Lib scaner](https://github.com/QuasarApp/pe-parse/tree/7138bb218a05c81d825728ba8a0a6f6a56c4fdbc).
- Moved to used a new [ELF-lib scaner](https://github.com/qt/qttools/blob/b0147a5d79ce7a7e77a24f36aaddfacb1a1517c8/src/shared/winutils/elfreader.h).
- Added a new unit tests.
- Added  support of snap version (home dir only).
- Added new flag qmlExtern - for use qt qml import scaner.
- Added support a levels of verbose log (0-3).
- Fixed log of deploy app.
- Fixed deploy the app on snap version.
---

## CQtDeployer 1.1.2
- Added support of translations
- Added a flag for disable deploy translations
- Added the strip flag on linux version
- Added unit tests
- Fixed deploy with shared version
- Fixed bug deploy on current dir with snap and static versions 
---

## CQtDeployer 1.1.1
- Fixed qml build in dinomisc version
- Fixed -recursiveDepth flag
- Fixed -libDir flag operation
- The output of the application has been cleaned, a part of the log has been moved to verbose
---

## CQtDeployer 1.1.0
- Added windows support (dynamic linking only)
- Added support for snap (now available in the snapstore)
- Added snap build scripts
- Added flag binDir allowing recursively to capture exe dll and so
- Changed the logic of the bin flag now, if you select a folder in the file location, then all its contents will be captured
- Changed and corrected the logic of the clear flag now it cleans all the expanded content on a specific target.
- Added flag targetDir which defines the place where the expanded project will lie
- The structure of the deployed project has been changed, now all the launch shells are in the root and the binaries are in the bin folder, a launch script of the same name is created for each binary.
- Removed old runScript flag due to change of deployment logic
- Added verbose flag for debugging by
- Fixed performance bugs
---

## CQtDeployer 1.0.2
- Added a script to build (dynamic and static release)
- Added flag -libDir to install additional path for additional libraries of the application
- Added flag -extraPlugin to install an additional path for additional application plugins
- Added build for C libraries only
- Fixed deployment
- Fixed startup script
- Fixed static build
---

## CQtDeployer 1.0.1
- fix qml deploy (redundancy)
- fix run script
---

## CQtDeployer 1.0.0
- Added a flag runScript
- Added a flag allQmlDependes
- Fixed bug of deploy qml
- Fixed bug of deploy plugins
- Added support static build 

