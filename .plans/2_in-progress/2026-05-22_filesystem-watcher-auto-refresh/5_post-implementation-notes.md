# Filesystem Watcher Auto Refresh - Post-Implementation Notes

## Phase 1

Implemented the `--watch` activation and status baseline without starting a live watcher.

Code changes:

- `main.cpp`
  - Added `--watch` to Boost.Program_options parsing.
  - Carried watch mode through startup-root resolution so picker fallback still preserves the flag.
  - Added `g_watchEnabled` plus a `WatcherStatus` enum for disabled, enabled-pending, active, unavailable, dirty,
    cooldown, and suppressed states.
  - Added watcher status text to the existing rendered status path.
  - Shows `watch: enabled (not active)` when the flag is set; omits watcher status when `--watch` is not set.
  - Does not start or modify any watcher thread.

Verification:

- Debug compile target passed with the installed VS 2022 `v143` toolset override:
  `MSBuild.exe TreePie.vcxproj /t:ClCompile /p:Configuration=Debug /p:Platform=x64 /p:PlatformToolset=v143 /m`
- Release compile target passed with the installed VS 2022 `v143` toolset override:
  `MSBuild.exe TreePie.vcxproj /t:ClCompile /p:Configuration=Release /p:Platform=x64 /p:PlatformToolset=v143 /m`

Full build limitation:

- Full Debug and Release builds using the project configuration failed before compilation because `MSBuild.exe` was not
  on `PATH`; running the installed VS 2022 MSBuild directly then failed because the project is configured for
  `PlatformToolset=v145`, which is not installed in this environment.
- Full builds with `/p:PlatformToolset=v143` compile successfully but fail at link time because the current vcpkg
  libraries are `vc145` Boost.Program_options libraries and do not link cleanly with the `v143` toolset.

Not manually verified:

- GUI launch with `--watch`, `--watch .`, `. --watch`, invalid roots, multiple roots, and picker fallback.
- Visual status placement while the splash screen is scanning.
