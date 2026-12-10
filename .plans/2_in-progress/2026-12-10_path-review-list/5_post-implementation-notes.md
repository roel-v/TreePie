# Path review list verification

The review list belongs to the current TreePie session. Zoom, automatic refresh and F5 retain its absolute paths.
Entries stay available to copy if a later scan no longer contains them. Row previews resolve against the latest
directory index. When a path lies outside the zoomed view, its preview temporarily displays the relevant branch.

The panel uses Dear ImGui's scrolling child window and clipped rows, with Win32 and OpenGL 2 backends installed
through vcpkg. Long rows show the path ending and expose the complete path on hover.

Run `tools/test-review-list.ps1` with a Release or Debug executable on an interactive Windows desktop.
The test exercises chart toggles, an indented exclusion, row highlighting, scrolling, Unicode clipboard lines,
double-click zoom and rescan retention. It saves and restores a text-only clipboard and the mouse position.
The model was also checked for drive roots, case differences, similar directory names, multiple exceptions,
and explicit re-inclusion beneath an exclusion. The existing watcher and hover regression passed in both builds.
