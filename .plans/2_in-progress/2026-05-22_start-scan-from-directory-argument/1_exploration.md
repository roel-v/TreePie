# Start Scan From Directory Argument - Exploration

## Goal

Allow TreePie to start directly from a directory or drive path passed on the command line, without opening the folder
picker first.

## Implemented Shape

This feature has been implemented in commit `bdd866c`:

- Command-line parsing uses Boost.Program_options.
- The first positional argument is treated as the scan root.
- Relative paths are expanded with `std::filesystem::absolute`.
- No argument preserves the folder-picker flow.
- The scanner receives a scan path with a trailing separator and a display root separately.
- The displayed root is the normalized absolute path, which is also the stable root later watcher work should reuse.
- vcpkg manifest mode is enabled with `boost-program-options` and `x64-windows-static`.
- Release and debug builds use static CRT settings, `/MT` and `/MTd`, to support the single-binary distribution goal.

## Remaining Follow-Up

- Invalid path behavior must be fixed before watcher implementation starts. A bad argument should show a clear
  status/error and fall back to the folder picker rather than starting an empty or confusing scan.
- Multiple positional arguments are invalid for now. Future named options can be added later, but multiple scan roots are
  not part of the current UX.
- UNC roots and removable-drive paths should be checked during watcher implementation because that feature depends on the
  same stable root.

## Implemented Acceptance Checks

- `TreePie.exe D:\SomeFolder` scans `D:\SomeFolder` without opening the picker.
- `TreePie.exe "D:\Folder With Spaces"` scans the quoted folder correctly.
- `TreePie.exe .` scans the current directory and displays its absolute path.
- `TreePie.exe D:\` behaves consistently.
- No-argument startup still opens the folder picker.
- `F5` still rescans the active root.

## Follow-Up Acceptance Checks

- Invalid paths show a clear status/error and fall back to the folder picker.
- Multiple positional scan roots are treated as invalid startup input.
- UNC roots and removable-drive paths are checked before live watcher work depends on them.
- Watcher work reuses the same normalized scan root rather than deriving a separate root representation.

## Risks

- Invalid paths can still produce confusing behavior until the follow-up validation is implemented.
- Drive roots and trailing separators can break if future normalization changes scanner expectations.
- Watcher work must use the same normalized scan root rather than deriving a separate root representation.
