# Start Scan From Directory Argument - Post-Implementation Notes

Implemented in commit `bdd866c` (`Add static Boost CLI scan root parsing`).

## What Changed

- Added Boost.Program_options parsing for the first positional scan-root argument.
- Expanded relative scan roots with `std::filesystem::absolute`.
- Preserved the existing folder-picker flow when no positional argument is present.
- Updated `DirectoryScanner` so the root node uses the display path rather than the internal scan path with a trailing
  separator.
- Added `vcpkg.json` with `boost-program-options`.
- Configured `TreePie.vcxproj` for vcpkg manifest mode, `x64-windows-static`, static CRT linkage, and C++17.
- Added ignore rules for `vcpkg_installed/` and Python cache directories.

## Verification

Built successfully with the configured VS 18 / `v145` toolchain:

```text
MSBuild TreePie.sln /p:Configuration=Release /p:Platform=x64 /m
```

`dumpbin /dependents Release\TreePie.exe` showed only Windows/OpenGL system DLLs and no Boost, vcpkg, MSVC runtime, or
VCRUNTIME DLL dependency.

## Follow-Up

- Add explicit invalid-path handling before watcher implementation starts. Invalid startup paths should show status/error
  and fall back to the folder picker.
- Treat multiple positional arguments as invalid startup input for now. Future named options can be added later.
- Reuse the normalized scan root in the filesystem watcher feature.
