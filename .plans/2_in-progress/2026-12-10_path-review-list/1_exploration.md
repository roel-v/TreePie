# Path review list

Single-click a chart segment to toggle its whole subtree in a session-local review list.
Clicking a path with inherited inclusion makes an exclusion. Clicking the exact exception again removes it.
A click inside an excluded subtree can start a new inclusion. Selecting a broader path supersedes narrower rules.
Double-click keeps its existing zoom behavior and leaves the list alone.

Store normalized absolute paths with their display spelling. Preserve them across watcher updates and zoom.
Use a lower-right Dear ImGui scrollable panel above the inspector. Hovering a row previews the matching visible
sector through the existing renderer. Copy one line per included root with its direct exceptions on that line.
