# Fix: QuasarAppLib API Integration After Submodule Update

## Issue
Compilation errors in `deploycore.h` and `macostest.cpp` caused by incorrect include syntax (`<params.h>` vs `"Params/params.h"`) after updating the `QuasarAppLib` submodule.

## Root Cause
The previous error was not a missing file, but a path resolution issue: `<params.h>` searches system/Qt paths, while the file resides in a relative submodule directory (`Params/`). The CMake `target_include_directories` for the `QuasarApp` target correctly propagates the include directory, but the source code must reference the correct relative path (`Params/params.h`).

## Files Modified

### Include Path Fixes
All includes were changed from `<header.h>` (system search) to `"SubDir/header.h"` (project-relative search):

1. **params.h** - Changed from `<params.h>` to `"Params/params.h"`
   - `src/Deploy/src/deploycore.h`
   - `tests/macostest.cpp`

2. **humanreadableobject.h** - Changed from `<humanreadableobject.h>` to `"Utils/humanreadableobject.h"`
   - `src/Deploy/src/qtdir.h`

3. **deploycore.h** - Changed from `<deploycore.h>` to `"deploycore.h"` (same directory, no subdirectory needed)
   - `src/Deploy/src/ignorerule.h`
   - `src/Deploy/src/metafilemanager.h`
   - `src/Deploy/src/Distributions/*.cpp` (all distribution files)
   - `src/Deploy/src/*.cpp` (all Deploy source files)
   - `tests/*.cpp` (all test files)

4. **quasarapp.h** - Changed from `<quasarapp.h>` to `"Core/quasarapp.h"`
   - `src/Deploy/src/metafilemanager.cpp`
   - `src/Deploy/src/Distributions/deb.cpp`
   - `src/Deploy/src/Distributions/dmg.cpp`
   - `src/Deploy/src/Distributions/idistribution.cpp`
   - `src/Deploy/src/Distributions/appimage.cpp`
   - `src/Deploy/src/elf_type.cpp`
   - `src/Deploy/src/pe_type.cpp`
   - `src/Deploy/src/extracter.cpp`
   - `src/Deploy/src/macho_type.cpp`
   - `src/Deploy/src/filemanager.cpp`
   - `src/Deploy/src/distrostruct.cpp`
   - `src/Deploy/src/deploy.cpp`
   - `src/Deploy/src/ignorerule.cpp`
   - `src/Deploy/src/Distributions/ziparhive.cpp`
   - `src/Deploy/src/Distributions/templateinfo.cpp`

5. **qaplatformutils.h** - Changed from `<qaplatformutils.h>` to `"Utils/qaplatformutils.h"`
   - `src/Deploy/src/distromodule.cpp`
   - `src/Deploy/src/configparser.cpp`
   - `src/Deploy/src/deploycore.cpp`

6. **qalogger.h** - Changed from `<qalogger.h>` to `"Utils/qalogger.h"`
   - `src/CQtDeployer/main.cpp`

### API Change Fix
The function name `checkSystemBakupSnapInterface` was changed to `checkSystemBackupSnapInterface` (spelling correction from "Bakup" to "Backup").
- `src/Deploy/src/configparser.cpp:1842`

## Verification
- Successfully rebuilt the project using `cmake` and `ninja`
- Executable `CQtDeployer` compiles and runs correctly
- All include paths now resolve correctly to QuasarAppLib source files

## Key Learnings
1. When using `<header.h>` (angle brackets), the compiler searches system paths and Qt includes, NOT the project source directories.
2. When using `"SubDir/header.h"` (quotes), the compiler searches relative to the include path directories specified in CMake.
3. The QuasarAppLib submodule structure is:
   - `Core/` - Core classes (e.g., `quasarapp.h`)
   - `Utils/` - Utility classes (e.g., `qaplatformutils.h`, `humanreadableobject.h`, `qalogger.h`)
   - `Params/` - Parameter handling (e.g., `params.h`)
4. The CMake `target_include_directories(QuasarApp PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src ...)` correctly propagates include paths, but the include directives must be relative to the included path.