# Directory tree lifecycle implementation plan

Implement one feature in four successive, independently verifiable phases. The unit of coordination is the folder
opened for scanning. The viewed folder may change many times within that session.

| Phase | Responsibility after the change | Requirements and evidence |
| --- | --- | --- |
| [1. Publication](4_imp-phase1.md) | The model publishes consistent mutations. Navigation restores paths and reconciles hover. | R1–R3. Compare full and partial publication on the same fixture. |
| [2. Scan session](4_imp-phase2.md) | One session owns scan, watch, refresh, result acceptance, and close ordering. | R4–R6, with R1–R3 on each accepted result. Replay event orderings and exercise live Windows delivery. |
| [3. Chart layout](4_imp-phase3.md) | The layout owns sector geometry. The scene draws a resolved view. | R3, R7, R10. Check hit identity, controls, preview restoration, and hover cost. |
| [4. Snapshot work](4_imp-phase4.md) | The background worker accepts explicit save, touch, and retirement work. | R8–R10. Exercise old caches, queued writes, and repeated scans under measurement. |

## Integration approach

Keep the existing traversal, SQLite store, OpenGL renderer, review rules, and window-placement components. Move
decisions to their owners through existing entry points. Keep Win32 message delivery and drawing on the window
thread. Background workers build private results and transfer ownership only through the session's acceptance
boundary. Phase 1 retains the existing generation check in the window. Phase 2 moves that check into the session.
Phase 1 can therefore be tested with the existing layout and worker APIs.

Use x64 Release and Debug builds at each phase boundary. Use deterministic fixtures for correctness and Release
for timing comparisons. Record the fixture, machine, configuration, and observed results with each comparison.
The phases below describe future work; the exploration and this plan make no performance claims.
