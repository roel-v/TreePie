# Phase 3. Move geometry and hit identity into the chart layout

1. Inventory callers of DirectoryNode's layout setter and angle, sweep, and step accessors. Capture current
   sector counts, hit results, and Release hover timings on a representative large tree with a fixed viewport.
2. Keep depth, angles, radii, and sector-to-node lookup in RadialLayout. Return enough hit information to
   distinguish the hub, a sector, and empty space. Preserve preorder subtree ranges and per-ring lookup.
   Remove node layout fields after updating rendering, preview lookup, and double-click handling.
3. Resolve navigation and review preview before painting. Let the window handle its title and viewport changes
   and the scene draw the resolved state. Keep renderer textures, glow, and outlines reusable across mouse moves.
   Returning from an out-of-view preview must restore the actual viewed folder and its hit targets.

## Acceptance checks

Build layouts from two different roots of the same tree and verify each returns the expected node and hub.
Cover boundaries, omitted tiny sectors, blank space, and the center. Run tools/test-review-list.ps1 and the
watcher chart-interaction checks for highlighting, review exclusions, double-click, Parent, and return from
preview; add direct checks for any controls those scripts do not exercise. Repeat the phase 1 stationary-pointer
checks. Confirm that returning from a row preview restores the heading, hub, size and free-space readouts. Verify
that clicking a panel control does not trigger a chart action and double-click zoom does not also add a review entry.
Compare repeated hover timings on the same tree and viewport, separating the initial layout build from
cached mouse moves. Investigate repeatable slowdowns before accepting the change.
