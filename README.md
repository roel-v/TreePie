# TreePie

**Download for Windows (64-bit)** · [Installer (.msi)](https://github.com/roel-v/TreePie/releases/latest/download/TreePie-x64.msi) · [Portable ZIP](https://github.com/roel-v/TreePie/releases/latest/download/TreePie-x64.zip)

<!-- Publish TreePie-x64.msi and TreePie-x64.zip with each stable GitHub release so these direct downloads stay current. -->

TreePie is a Windows disk-usage viewer that shows which folders take up space. I've used its original version (by Marco
Borgna) since the early 2000's. At some point I had to make some fixes to that version to make it support very longs
paths but apart from that, I just had a binary that I carried from machine to machine. Every now and then I thought 'oh
wouldn't it be nice if it could also watch folders so that it updates as I'm deleting files' (because that's what I use
this for - finding space hogging files and directories) and Marco had some commented out code from 25 years ago that
tried to do this, so it's an obvious improvement, but I could never justify the effort it would take to implement this.

And then it was 2026 and software became essentially effortless due to AI, and in the beginning of the year I had it do
some simple maintenance like upgrade to 64 bit, build with a modern version of Visual Studio, fix up some issues with
icons and Unicode paths, and improve the text rendering. I had it have a go at the directory watching but that wasn't
much of a success, it quickly hung because it was thrashing the disk so much.

But then, in November I told GPT 6.2 Astra to have a look and it figured out a working solution in 20 minutes ¯_(ツ)_/¯
. So while I was at it, I had it add everything I ever wanted, and then a visual redesign as well, because why not. So
that's what this is. This version:

* Watches changes on the filesystem and updates itself, so you can keep a window open and see updates without manually
  refreshing
* Stores a cache of scans it found, with automatic updates - no more waiting for minutes while it scans your drives
  again and again
* Can keep track of directories to investigate. Often you inspect and find directories you need to look into. Click them
  and TreePie will keep a list, which you can then process or have your agents process for you.
* Proper installer and portable version

![Sunburst with TreePie Demo and its 75.2 MiB size grouped in the center, above a separate line for free space on D:](docs/screenshots/sunburst.png)

## Explore a drive

Launch `TreePie.exe` to choose a folder, or pass a path on the command line. TreePie watches for changes by default. To start with live updates paused, use `--no-watch`.

```powershell
.\TreePie.exe 'D:\Projects'
.\TreePie.exe --no-watch 'D:\Projects'
```

| Action | Result |
| --- | --- |
| Hover over a segment | Highlight the folder and its descendants. Its full path and size appear together above the chart. |
| Double-click a segment | Zoom into that folder. |
| Right-click a segment | Open the folder in Explorer. |
| Click a segment | Add the folder to the review list. Click it again to remove it. |
| Press F5 | Rescan the current tree. |
| Click **Watch** at the bottom right or press **W** | Pause or resume live updates. Resuming catches up on changes made while paused. |

### During a scan

The startup screen counts folders and files as it scans. When an estimate is available, it also shows approximate progress and time remaining.

![TreePie scanning the D: drive, with folder and file counts, elapsed time, and an estimate of time remaining](docs/screenshots/startup.png)

On a fixed local drive, TreePie can reopen a previously scanned folder from a snapshot. The chart shows the snapshot's capture time while a background scan verifies the sizes. In watch mode, TreePie also lets bursts of filesystem activity settle, then catches up automatically.

### Keep a review list

Click folders you want to revisit. To include a folder but exclude one of its descendants, click the parent first, then the descendant. Hover over a list entry to locate it on the chart, or right-click the entry and choose **Remove**. The list lasts for the current session.

![Review list containing Projects with Atlas excluded, plus Builds, with the Atlas subtree highlighted on the chart](docs/screenshots/review-list.png)

**Copy to clipboard** exports one line per included folder. For the selection pictured above, the result is

```text
D:\TreePie Demo\Projects except D:\TreePie Demo\Projects\Atlas
D:\TreePie Demo\Builds
```

## What changed from the original TreePie?

Marco Borgna's original TreePie introduced the radial directory view, hover details, double-click navigation, Explorer shortcut, and manual rescan. This version builds on that application. [Original TreePie project on SourceForge](https://sourceforge.net/projects/treepie/)

| Area | Changes in this version |
| --- | --- |
| Scanning and startup | Unicode path handling, faster directory enumeration, live scan counters, and a rough time estimate. SQLite snapshots make previously scanned folders available while fresh sizes are calculated. |
| Live updates | TreePie watches by default, catches up after sustained activity such as a build, and lets you pause or resume watching from the chart. |
| Chart interaction | Cached display geometry speeds up hover hit-testing on large trees. A raspberry highlight follows the hovered subtree, with outlined segments and an outward glow. |
| Chart readouts | The hovered folder's full path and size appear above the chart. The center pairs the folder being viewed with its size. A separate drive line shows the percentage free followed by the available space in parentheses, refreshed with each scan. |
| Windows interface | A redesigned startup screen and an icon suited to light and dark backgrounds. TreePie remembers the window's position, size, and maximized state. If its previous monitor is gone, it reopens on an available display. |
| Folder review | A scrollable selection list supports exclusions, hover previews, removal, and plain-text clipboard export. |
| Build | A 64-bit Visual Studio project uses the latest MSVC C++ language mode (`/std:c++latest`) and a vcpkg manifest for its statically linked dependencies, including SQLite. |
| Installation and storage | The WiX installer adds a Start menu shortcut and stores scan snapshots and window settings under `%LOCALAPPDATA%\TreePie`. The portable ZIP runs from an extracted folder and keeps its data beside the executable. |

## Build from source

Install Visual Studio 2026. Set `VCPKG_ROOT` to your bootstrapped vcpkg checkout. From a Developer PowerShell in the repository root, run

```powershell
msbuild .\TreePie.sln /m /p:Configuration=Release /p:Platform=x64
.\Release\TreePie.exe
```
