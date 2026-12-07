# Windows / VS Code build configuration comparison

Scanned on 2026-12-07 to compare this checkout with another Windows machine.
Run the commands below from the repository root on both machines.

## Repository paths and configuration files

Workspace root on the scanned machine:

```text
C:\Users\jsoar\Documents\GitHub\main\TRABALHO_CGVis
```

The other machine will have a different workspace root; paths below use
`${workspaceFolder}` where they are workspace-relative.

| File | Relevant configuration |
|---|---|
| `.vscode/settings.json` | C/C++ IntelliSense uses the CMake Tools provider; configure on open; selects `windows-mingw`; builds before run. |
| `.vscode/launch.json` | MinGW/GDB and MSVC launch profiles. |
| `.vscode/extensions.json` | Recommends `ms-vscode.cpptools` and `ms-vscode.cmake-tools`. |
| `CMakePresets.json` | `windows-mingw` uses `MinGW Makefiles` and `${sourceDir}/build-mingw`; `windows-vs2022` is the optional MSVC preset. Preset schema version is 6. |
| `Makefile` | On Windows explicitly configures with `-G "MinGW Makefiles"` in `build-mingw`; it does not rely on CMake's default generator. |
| `CMakeLists.txt` | Project headers are included from `${PROJECT_SOURCE_DIR}/include`; Windows links a GLFW library selected for the detected MinGW runtime or MSVC. |

On the scanned machine, the workspace-relative paths resolve from
`C:\Users\jsoar\Documents\GitHub\main\TRABALHO_CGVis`. For example:

```text
${workspaceFolder}\.vscode\settings.json
${workspaceFolder}\.vscode\launch.json
${workspaceFolder}\CMakePresets.json
${workspaceFolder}\Makefile
${workspaceFolder}\CMakeLists.txt
${workspaceFolder}\build-mingw\CMakeCache.txt
```

## Include paths

The project include directory is:

```text
${workspaceFolder}\include
```

`CMakeLists.txt` adds it to target `main`; `.vscode/settings.json` tells
the C/C++ extension to get IntelliSense configuration from CMake Tools.
There is no checked-in `c_cpp_properties.json` with machine-specific paths.

The successfully used MinGW-w64 compiler also searches these system include
directories (shown relative to its install root):

```text
mingw64\include\c++\16.2.0
mingw64\include\c++\16.2.0\x86_64-w64-mingw32
mingw64\include\c++\16.2.0\backward
mingw64\lib\gcc\x86_64-w64-mingw32\16.2.0\include
mingw64\include
mingw64\lib\gcc\x86_64-w64-mingw32\16.2.0\include-fixed
mingw64\x86_64-w64-mingw32\include
/mingw/include
```

These are compiler-provided paths, not paths to add manually to VS Code.
Run `g++ -E -x c++ - -v` to print the actual include search list on the
other machine.

## Known-good build on the scanned machine

| Setting | Value |
|---|---|
| OS / target | Windows x64 |
| CMake | 3.27.9 |
| CMake generator | `MinGW Makefiles` |
| CMake build directory | `${workspaceFolder}/build-mingw` |
| C and C++ compiler | MinGW-w64 UCRT, x86_64, GCC/G++ 16.2.0 |
| Make program | GNU Make 4.4.1 (`mingw32-make.exe`) |
| GLFW library selected | `lib-ucrt-64/libglfw3.a` |
| Project include directory | `${workspaceFolder}/include` |
| Executable output | `${workspaceFolder}/bin/Debug/main.exe` |

The successful `mingw32-make all` test used the 64-bit WinLibs UCRT toolchain
first on `PATH`. Its `bin` directory was under:

```text
%LOCALAPPDATA%\Microsoft\WinGet\Packages\BrechtSanders.WinLibs.POSIX.UCRT_Microsoft.Winget.Source_8wekyb3d8bbwe\mingw64\bin
```

There was also an older `C:\MinGW\bin` earlier on the scanned machine's
default `PATH` (GCC 6.3.0). That compiler selected the 32-bit GLFW archive and
failed to link with unresolved `__mingw_free` symbols. Make sure the intended
64-bit MinGW-w64 `bin` directory appears before any older MinGW installation.

`nmake` was not on the scanned machine's `PATH`. It is not required by the
Windows MinGW preset or the Windows Makefile.

## Compare the other machine

In the VS Code integrated PowerShell terminal, run:

```powershell
Write-Output "Workspace: $((Get-Location).Path)"
cmake --version

foreach ($name in 'cmake', 'gcc', 'g++', 'mingw32-make', 'nmake') {
    $commands = Get-Command $name -All -ErrorAction SilentlyContinue
    if ($commands) {
        $commands | Select-Object Name, Source
    } else {
        Write-Output "${name}: not found on PATH"
    }
}

if (Get-Command g++ -ErrorAction SilentlyContinue) {
    g++ --version | Select-Object -First 1
    g++ -dumpmachine
}
if (Get-Command mingw32-make -ErrorAction SilentlyContinue) {
    mingw32-make --version | Select-Object -First 1
}

cmake --list-presets

if (Test-Path 'build-mingw\CMakeCache.txt') {
    Select-String 'build-mingw\CMakeCache.txt' -Pattern `
        '^CMAKE_GENERATOR:INTERNAL=|^CMAKE_MAKE_PROGRAM:FILEPATH=|^CMAKE_C_COMPILER:FILEPATH=|^CMAKE_CXX_COMPILER:FILEPATH='
}
```

Compare these results with the table above. In particular:

- The generator should be `MinGW Makefiles`, not `NMake Makefiles`.
- `CMAKE_C_COMPILER`, `CMAKE_CXX_COMPILER`, and `CMAKE_MAKE_PROGRAM` should
  all come from the same 64-bit MinGW-w64 installation.
- The target reported by `g++ -dumpmachine` should be x86_64 MinGW-w64.
- The CMake Tools active configure preset should be `windows-mingw`.

If `build-mingw\CMakeCache.txt` names NMake or points at a different compiler,
the build directory contains a stale configuration. Close any running copy
of the program, remove only the generated `build-mingw` directory, then
configure and build again with the `windows-mingw` preset:

```powershell
cmake -E rm -rf build-mingw
cmake --preset windows-mingw
cmake --build --preset windows-mingw-build
```

Do not install NMake to work around this project's MinGW configuration.

## Repeat the build check

From the VS Code terminal, with the intended MinGW-w64 directory first on
`PATH`, run:

```powershell
cmake --preset windows-mingw
cmake --build --preset windows-mingw-build
```

Or use the Makefile:

```powershell
mingw32-make all
```

The first configure output should identify GNU compilers and `MinGW Makefiles`,
and report `lib-ucrt-64/libglfw3.a` for the UCRT64 toolchain. These commands
capture configuration/build results only; the VS Code Play button should
configure automatically from the checked-in workspace settings.
