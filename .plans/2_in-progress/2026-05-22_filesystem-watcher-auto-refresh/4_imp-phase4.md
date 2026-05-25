# Filesystem Watcher Auto Refresh - Implementation Phase 4

## Goal

Add the conservative refresh scheduler with cooldown and suppression so event storms cannot overwhelm TreePie.

This phase still blocks expensive automatic refresh work during churn. It should prove responsiveness before repair
features expand.

## Scope

- Add scheduler states: `Idle`, `Pending`, `Refreshing`, `Cooldown`, `Suppressed`.
- Count event rates over a rolling window.
- Enter cooldown around `20` events in `10` seconds.
- Use stepwise cooldown: about `30` seconds quiet, then about `2` minutes, then suppression.
- Keep suppression status-only with manual `F5` recovery.
- Do not add broad automatic partial repair yet.

## Current Code To Touch

- `main.cpp`
  - Scheduler state and timers.
  - Status text for pending/cooldown/suppression.
  - Integration with `StartScanRequest`, `startup()`, `WM_KEYDOWN` for `F5`, and watcher event messages.
- Watcher batch handling from phase 3
  - Feed event counters and dirty marks into scheduler decisions.

## Implementation Steps

### 1. Add Scheduler State

- Add a small scheduler struct with:
  - current state;
  - event timestamps or rolling count;
  - dirty generation;
  - cooldown level;
  - quiet-until time;
  - suppressed flag/status reason.
- Keep it local to `main.cpp` unless the code becomes too large.

### 2. Event Rate Accounting

- On each watcher batch, update the rolling `10` second event count.
- Treat batch overflow/malformed/failure as immediate uncertain dirty state.
- Enter cooldown when the event count exceeds about `20` in `10` seconds.
- Do not queue one timer per event. Use one scheduler timer or checked deadline.

### 3. Pending And Quiet Windows

- In low-volume cases, enter `Pending` after dirty marks arrive.
- Wait for a short quiet period before allowing future expensive repair phases to run.
- In this phase, pending may only update status and preserve dirty state, because expensive repair is not added yet.

### 4. Cooldown

- First churn event sequence enters cooldown with about `30` seconds quiet time.
- If churn resumes before the first cooldown exits, increase to about `2` minutes quiet time.
- Repeated churn after that enters suppression.
- During cooldown:
  - do not start expensive scans or subtree repairs;
  - keep watcher running;
  - keep dirty styling/status current;
  - leave a hook for phase 5 cheap known-delete repair.

### 5. Suppression

- In suppression:
  - stop automatic refresh work entirely;
  - keep marking dirty/stale state if batches arrive and can be handled cheaply;
  - show status that auto refresh paused and manual `F5` is required;
  - keep state compatible with a later visible resume control.
- Manual `F5` should perform a normal refresh and clear or reset suppression state after a successful publish.

### 6. Thread And UI Discipline

- Do not perform waits, joins, scanning, or heavy coalescing on the UI thread.
- Timer callbacks/messages should do bounded work and invalidate/redraw as needed.
- Watcher event storms should collapse to state changes, not long queues.

### 7. Verification

- Build Debug and Release.
- Generate more than about `20` events in `10` seconds and confirm cooldown.
- Repeat churn and confirm escalation to `2` minute cooldown and suppression.
- Confirm the status text reports pending/cooldown/suppression.
- Confirm manual `F5` remains responsive during or immediately after a storm.
- Confirm sustained churn does not queue repeated scans.

## Expected End State

- TreePie has a defensive watcher scheduler.
- Event storms produce dirty/status state, not refresh storms.
- Manual `F5` is the recovery path from suppression.

## Suggested Commit Subject

`Filesystem watcher auto refresh phase 4: Add cooldown and suppression scheduler`
