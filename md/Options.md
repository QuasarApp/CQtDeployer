# Options general rules 

General rules for using options

```
cqtdeployer -option1 value1 -option2 list, of, values ​​flag1 flag2 flag3
```

* All options must begin with a '-' sign.
* The command line is parsed according to the rules of the Qt `QCommandLineParser` class: the double dash form of the option names (`--option`) also works and everything after the `--` separator is handled as the positional arguments.
* After specifying the desired option, you must specify the value. The value can be passed as the separate argument (`-option value`) or as the part of the option (`-option=value`).
* The boolean options are the flags of the `QCommandLineParser`: they take no value and both the bare token and the dashed form of the name work (`clear` and `-clear` are the same).
* The `deb` and the `qtifw` options take an optional value: the path to the custom template of the package (issue #938). The option without the value (`cqtdeployer -bin app --noQt --deb --qtifw`) creates the packages with the default templates of the tool, and the option with the value (`-deb path/to/templates`, `-qtifw=path/to/template`) creates the package with the custom template. The dashed form of the option that is not followed by a value (the end of the command line or the next option token) is the flag form of the option (the `singleOption` list of the `Params::parseParams` method of the QuasarAppLib library repairs it to the empty value form), and the `-option=value` form of the command line accepts the template paths that start with the '-' character.
* The unknown options are rejected by the parser with the native error of the Qt `QCommandLineParser` class: a single unknown option is reported by the name that was typed (`-nope` -> `Unknown option 'nope'.`), and several unknown options are listed by their names (`-nope -nada` -> `Unknown options: nope, nada.`). The parser runs in the `QCommandLineParser::ParseAsLongOptions` single dash word option mode (the mode the Qt tools - uic, rcc - parse their arguments with), so the single dash form of an unknown option is reported by its name too (issue #941).
* Some options support enumerations (arrays of values). When initializing such options, specify the list of values through ',' without spaces. If you use any programming language and call the cqtdeployer process, then the array of values must be passed as 1 parameter.
* Some options support redistributions with the ability to select the target or the package for which the flag will be applied. The target/package and values are separated using the ';' sign. Example -libOut package1;value1,package2;value2,defaultValue. The target and the package names are selectors (the exact/glob semantics, see the [Target selectors](Packing.md#target-selectors) and the [Package selectors](Packing.md#package-selectors) documentation).
* To include a flag, simply include the flag name in the list of options.
* The values of the path options support the `*` glob pattern (issue #311): the value that contains the `*` character is expanded to the files and the folders that match the pattern (example: `-bin 'bin/*.exe'`), and the shell expansion of the unquoted pattern of the command line is merged by the tool into the single value of the option (example: `-bin *.exe`), see the [Command line globs](Packing.md#command-line-globs) documentation.

## Description of values in the table

* **-binDir [params]** - option without array support.
* **-bin [params,list]** - option with support for arrays. The delimiter used is ','.
* **-libOut [package;path,path]** - parameter with support for selecting the package for which the flag value is set. As a separator, use ';'. Please note that the rule described above is used to enumerate parameter values. The last parameter does not have a package value, this means that this value will be set for all non-configured packages by default.
* **clear** - boolean option

## Definitions in description

**System environments** - paths of directories containing the system libraries.
 * Windows:
   * Paths defined in the PATH variable.
   * C:/Windows/System32
   * C:/Windows/SysWOW64
 * Linux:
   * Paths defined in the LD_LIBRARY_PATH and PATH variables.
   * /usr/lib
   * /lib

**Deployable files** - all file that will be copied into distribution (include executable files)

**Targets** - all executable files marked by bin option.

**Executable files** - all files with PE, ELF and Mach-O formats.

## Options:

### Boolean options

| Option                      | Description                                              |
|-----------------------------|-----------------------------------------------------------|
|   init                      | will initialize cqtdeployer.json file (configuration file)|
|                             | For example: "cqtdeployer init" - for initialize base package configuration|
|                             | "cqtdeployer -init multi" - for initialize multi package configuration|
|                             | "cqtdeployer -init single" - for initialize single package configuration |
|   help / h                  | Shows help.                                               |
|   clear                     | Deletes deployable files of the previous session.
|   force-clear               | Deletes the destination directory before deployment.      |
|   noStrip                   | Skips strip step                                          |
|   noTranslations            | Skips the translations files.                             |
|                             | It doesn't work without qmake and inside a snap package   |
|   noOverwrite               | Prevents replacing existing files.                              |
|   noCheckRPATH              | Disables automatic search of paths to qmake in executable files.|
|   noCheckPATH               | Disables automatic search of paths to qmake in system PATH.     |
|   noRecursiveiIgnoreEnv     | Disables recursive ignore for ignoreEnv option.                 |
|   v / version               | Shows compiled version                                          |
|   qtifw                     | Create the QIF installer for deployment program.              |
|                             | Example: cqtdeployer qtifw                                  |
|                             | Starting with CQtDeployer 1.5 you can specify the path to your own installer template. |
|                             | Examples: cqtdeployer -qtifw path/to/myCustom/qifw. More details can be found [here](QIF.md) |
|   qifFromSystem             | Force the use of the system binarycreator tool of the Qt Installer Framework (from the PATH or from the Qt installation of the qmake) instead of the bundled QIF tools of the CQtDeployer package. |
|   deb                       | Create the deb package for deployment program.              |
|                             | Example: cqtdeployer deb                                  |
|                             | you can specify the path to your own DEBIAN template. |
|                             | Examples: cqtdeployer -deb path/to/myCustom/DEBIAN. More details can be found [here](DEB.md) |
|   appimage                  | Create the AppImage package for deployment programm (Linux only, issue #898) |
|                             | The AppImage packages are created with the appimagetool, which is bundled within the CQtDeployer package or installed on the system. |
|                             | Example: cqtdeployer appimage. More details can be found [here](AppImage.md) |
|   dmg                       | Create the DMG package for deployment programm (macOS only, issue #899) |
|                             | The DMG packages are created with the hdiutil tool of the macOS system. |
|                             | Example: cqtdeployer dmg. More details can be found [here](DMG.md) |
|   zip                       | Create the ZIP archive for deployment program. More details can be found [here](ZIP.md) |
|   deploySystem              | Deploys all libraries not recommended because there may be conflicts with system libraries  |
|   noQt                      | Ignores the error of initialize of a qmake. Use only if your application does not use the qt framework. |
|   allowEmptyPackages        | Allows configure the empty packages.                            |
|   getDefaultTemplate        | Extracts defaults deb or qtifw templates. For more information see the  extracting default templates [page](ExtractDefaultsTemplates.md)       |
|   noHashSum                 | Disable computation of a packages hash sum               |


### Deploy options

| Option                      | Description                                              |
|-----------------------------|-----------------------------------------------------------|
|   -bin [list,params]        | Files to deploy or folders that contain files to deploy. For example -bin ~/my/project/bin/,~/my/project/bin.exe,~/my/project/runtimeLinking/lib.dll. For files: These files will be unconditional copied to the destination directory, regardless of their format or suffix. For folders: CQtDeployer will enter these folders and non-recursively copy all executable files to the destination directory. Then, CQtDeployer will extract all dependencies of the copied files and search dependencies in system environments and **libDir** paths. **Note**: If CQtDeployer can't find required file then CQtDeployer try find required file in the system PATH enviroment. The value supports the `*` glob pattern (issue #311): the value that contains the `*` character is expanded to the files and the folders that match the pattern (example: -bin 'bin/*.exe'), the shell expansion of the unquoted pattern is merged by the tool automatically (see the [Command line globs](Packing.md#command-line-globs) documentation).|
|   -binPrefix [prefixPath]   | Sets prefix path for bin option. Example: **-bin path/MyExecutable** is some as **-bin MyExecutable -binPrefix path** |
|   -confFile [params]        | The path to the json file with all deployment configurations.|
|                             | Using this file, you can add the necessary options, |
|                             | thereby simplifying  in the command invocation the console. |
|                             | However, the parameters in Kansol have a higher priority than in the file.|
|                             | For more info about this flag see [wiki](DeployConfigFile.md)                           |
|   -qmlDir [params]          | Qml data dir. For example -qmlDir ~/my/project/qml              |
|   -qmake  [params]          | Qmake path. For example                                         |
|                             | -qmake ~/Qt/5.14.0/gcc_64/bin/qmake                             |
|   -qtRootDir [params]       | Root path of the Qt installation. For example -qtRootDir ~/Qt/6.5.2/gcc_64. CQtDeployer will try to detect the qmake or qmake6 executable from this path and use it to parse the Qt module locations. If the qmake executable is not found the Qt paths are reconstructed from the root path. |
|   -ignore [list,params]     | The list of libs to ignore.                                     |
|                             | For example -ignore libicudata.so.56,libicudata2.so.56          |
|   -ignoreEnv [list,params]  | The list of the environment to ignore.                          |
|                             | For example -ignoreEnv /bad/dir,/my/bad/Dir                     |
|   -libDir [list,params]     | Sets additional paths for extra libs of an app.                 |
|                             | For example -libDir ~/myLib,~/newLibs.  **Attention** the libDir option should not be children of the targetDir directory. The targetDir option is forbidden for library searches, as it may contain outdated project libraries, which in turn may lead to unwanted crashes.                         |
|   -extraLibs [list,params]  | Sets the mask of the library name for forced copying.           |
|                             | Example: "-extraLib mySql" - forces to copy all libraries whose names contain mySql to the project folder. This option is case-insensitive on Windows and case-sensitive on other platforms. This option will only search libraries in system environments similar to **deploySystem**.|
|   -customScript [scriptCode]| Insert extra code inTo All run script.                          |
|   -extraPlugin [list,params]| Sets an additional path to extraPlugin of an app                |
|   -recursiveDepth [params]  | Sets the Depth of recursive search of libs and ignoreEnv (default 0)          |
|   -targetDir [params]       | Sets target directory(by default it is the path to the first deployable file)|
|   -installDirDeb [params]   | Sets install target directory fordebian package (by default it is /opt path) |
|   -installDirQIFW [params]  | Sets install target directory for installers (by default it is /home path) |
|   -verbose [0-3]            | Shows debug log. By default it is 2                             |
|   -platform [list]          | If this option is enabled then CQtDeployer will deploy only binaries of a selected platform. Supported values: [win_x86 win_x86_64 win_arm win_arm64 linux_x86 linux_x86_64 linux_ARM linux_ARM64]  |

### Controll of packages options

| Option                      | Description                                              |
|-----------------------------|-----------------------------------------------------------|
|  -targetPackage [package;tar1,package;tar2]| Creates a new package and adds 'tar1 and tar2' to it. The target name is a target selector: without the `*` character it must equal the target name exactly (case-insensitive), with the `*` character it is a glob pattern and can select several targets (see the [Target selectors](Packing.md#target-selectors) documentation) |
|  -qmlOut [package;path,path] | Sets path to qml out directory                                  |
|  -libOut [package;path,path] | Sets path to libraries out directory                            |
|  -trOut [package;path,path]  | Sets path to translations out directory                         |
|  -pluginOut [package;path,path]| Sets path to plugins out directory                            |
|  -binOut [package;path,path] | Sets path to binary out directory                               |
|  -recOut [package;path,path] | Sets path to recurses out directory                             |
|  -extraDataOut [package;path,path] | Sets path to extra data files out directory. By Default it is root dir of the distribution.         |
|  -name [package;val,val]     | Sets name for package. If this if you do not specify a package, the value will be assigned to the default package ("")|
|  -description [package;val,val] | Sets description for package                                  |
|  -deployVersion [package;val,val] | Sets version for package                                    |
|  -releaseDate [package;val,val] | Sets release date for package                                 |
|  -publisher [package;val,val]| Sets publisher for package                                       |
|  -homePage [package;val,val] | Sets the homepage url for a package                              |
|  -prefix [package;val,val]   | Sets the prefix for the package relatively a target directory       |
|  -extraData [package;val,val]| Adds the extra files or directories like a target. The selected directory will be copy to the extraDataOut location with save own structure.|
|  -tr [package;val,val]       | Adds qm files into the translations folder.                     |
|  -license [path/to/licenseFile] | Sets the license file that is inserted into the installer, the deb and the DMG packages (issue #456). The Qt Installer Framework installer (the qtifw option) shows the license as an agreement before the installation: the file is copied into the meta directory of the package of the installer template and the Licenses element is added to the package.xml of the package. The deb packages get the license into the usr/share/doc/<package>/copyright file (the standard location of the license text of the Debian policy). The DMG packages get the license into the root folder of the DMG volume (the standard way the macOS DMG files ship the license text, the original file name is kept). Example: cqtdeployer -bin myApp -license ./LICENSE.txt qtifw deb dmg |


The package name of these options is a package selector: without the `*` character it must equal the package name exactly (case-insensitive), with the `*` character it is a glob pattern and can select several packages (see the [Package selectors](Packing.md#package-selectors) documentation). All the arguments of the tool that select a package (the `-name`, `-description`, `-deployVersion`, `-releaseDate`, `-publisher`, `-homePage`, `-prefix`, `-extraData`, `-tr`, `-binOut`, `-qmlOut`, `-libOut`, `-trOut`, `-pluginOut`, `-recOut`, `-extraDataOut`, `-installDirDeb`, `-debOut`, `-zipOut`, `-appimageOut`, `-dmgOut`, `-qmlDir`, `-extraPlugin`, `-enablePlugins` and the `-disablePlugins` options) use this single selector (issue #311).

### Controll of targets options

| Option                      | Description                                              |
|-----------------------------|-----------------------------------------------------------|
|  -icon [target;val,val]    | Sets path to icon for a targets. This option support only png (Linux) and ico (Windows) files.  |
|  -disableRunScript [target,target2,target3]  | Disables the generation of run script for selected targets|
|  -disableShortCut [target,target2,target3]   | Disables the generation of shortcut for selected targets |
|  -runScript [target;val,val]  | forces cqtdeployer swap default run script to new from the arguments of option. This option copy all content from input file and insert all code into runScript.sh or .bat. Example of use: cqtdeployer -runScript "myTargetMame;path/to/my/myCustomLaunchScript.sh,myTargetSecondMame;path/to/my/mySecondCustomLaunchScript.sh" For get more information about customScript see the documentation [page](CustomScripts.md)|
|  -extraDepends [target;val,val]  | Adds extra dependencies for target, if package is skiped then for all targets. Example -extraDepends libssl.so or -extraDepends myExecutable;libssl.so           |

The target name of these options is a target selector: without the `*` character it must equal the target name exactly (case-insensitive), with the `*` character it is a glob pattern and can select several targets (see the [Target selectors](Packing.md#target-selectors) documentation). All the arguments of the tool that select a target (the `-targetPackage`, `-icon`, `-runScript`, `-extraDepends`, `-disableShortCut` and the `-disableRunScript` options) use this single selector (issue #311).

### Plugins Control Options
 
| Option                      | Description                                              |
|-----------------------------|-----------------------------------------------------------|
|  -extraPlugin [package;val1;val2,SingeleVal]| Sets an additional path to third-party application plug-in |
|  -enablePlugins [package;val1;val2,SingeleVal] | Enables additional plugins for distribution.  |
|  -disablePlugins [package;val1;val2,SingeleVal]| Disables plugins for distribution.            |
|                    |You can disable any plugin of your Qt build, just see the yourQtFolder/plugins folder for available plugins.|
| |Example: if you want disable qxcb plugin: -disablePlugins qxcb. Note that the name of the plugin is indicated without its extension.|


The package name of these options is a package selector: without the `*` character it must equal the package name exactly (case-insensitive), with the `*` character it is a glob pattern and can select several packages (see the [Package selectors](Packing.md#package-selectors) documentation, issue #311).

### QtInstallFramework options

| Option                      | Description                                              |
|-----------------------------|-----------------------------------------------------------|
|  -qifStyle [path/to/style.css]| Sets the path to the CSS style file or sets the default style. Available styles: quasar |
|  -qifBanner [path/to/banner.png]| Sets path to the banner png file.                                      |
|  -qifLogo [path/to/logo.png]| Sets path to the logo png file.                                |
|  -qifOut [nameOfOutputInstallerFile] | Sets name of output qifw installer. Note: on Windows, the exe suffix will be added to the installer automatically.                |
|  -qifConfig [path/to/config.xml] | Sets a custom path to the configure file of the qt ifw installer. By default it is qif/config/config.xml. Note This path sets relative target folder (sets by TargetDir option). |
|  -qifPackages [path/to/packagesFodoler] | Sets a custom path to the packages directories. By default it is qif/packages. Note This path sets relative target folder (sets by TargetDir option). |
|  -qifResources [path/to/resources1.qrc,path/to/resources2.qrc] | Sets a custom path to the resources files. By default this option is skipped. Note This path sets relative target folder (sets by TargetDir option). |
|  -qifArchiveFormat [7z,zip,tar,tar.gz,tar.bz2,tar.xz] | Sets the format used when packaging new component data archives. If you omit this option, the 7z format will be used as a default. |
|  qifSign / -qifSign [code-signing-identity] | Sets the code signing identity of the Qt Installer Framework binarycreator (the -s option). Available only on the macOS hosts: the generated app bundle of the installer is signed with the specified identity (issue #865). The single qifSign option without the value creates the ad-hoc signature (no signing certificate required): the binarycreator command line parser rejects the identity values with the leading - character, so the ad-hoc signature is created by the codesign step of the cqtdeployer after the bundle is created (issue #908). |
|  -binarycreator [binarycreator command] | Sets new binarycreator command. Example : cqtdeployer -bin my.exe qifw -binarycreator 'wine path/to/binarycreator.exe'|

### Deb package options

| Option                      | Description                                              |
|-----------------------------|-----------------------------------------------------------|
|  -debOut [package;nameOfOutputDebFile,nameOfOutputDebFile]| Sets name of the output debian file. This option can be work with multiple packages |

### Zip package options

| Option                      | Description                                              |
|-----------------------------|-----------------------------------------------------------|
|  -zipOut [package;nameOfOutputZipFile,nameOfOutputZipFile]| Sets name of the output zip archive. This option can be work with multiple packages |

### AppImage package options

| Option                      | Description                                              |
|-----------------------------|-----------------------------------------------------------|
|  -appimageOut [package;nameOfOutputAppImageFile,nameOfOutputAppImageFile]| Sets name of the output AppImage file. This option can be work with multiple packages |

### DMG package options

| Option                      | Description                                              |
|-----------------------------|-----------------------------------------------------------|
|  -dmgOut [package;nameOfOutputDmgFile,nameOfOutputDmgFile]| Sets name of the output DMG file. This option can be work with multiple packages |
|  dmg | Creates the DMG package for deployment programm (macOS only, issue #899). The DMG packages are created with the hdiutil tool of the macOS system (the same way the deb backend uses the dpkg-deb tool of the Linux system). The DMG volume contains the deployed package (the ready-to-use application), the application icon, the README file with the name/description/version/publisher of the package and the Applications symbolic link of the standard drag-to-install UX. The name of the volume is the name of the package (the name option), the name of the output file is set by the dmgOut option. The dmg option was an alias for the qtifw option before (issue #884), now it creates the real DMG packages (issue #899). More details can be found [here](DMG.md) |

#### Example: cqtdeployer -bin myApp -qmlDir ~/MyAppProject/qml -qmake ~/Qt/5.15.4/gcc_64/bin/qmake clear
