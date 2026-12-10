# TreePie visual language

TreePie shows how a folder divides into smaller folders. Its mark borrows that geometry. A fork cut into a petrol disk leads the eye from the centre to a detached teal arc. Keep the cut open to the background, including in the taskbar icon.

![Approved startup and chart concept on the neutral canvas](treepie-concept.png)

The concept establishes the palette, mark and hierarchy. Exact text, ring lengths and the amount of scan information depend on the directory and scan state.

## Colour and surfaces

| Role | Colour | Use |
| --- | --- | --- |
| Canvas | `#F7F8F9` | Both screens, the chart hub and the inspector. Use a flat fill. |
| Primary ink | `#132F2D` | Folder names, totals and the selected sector outline |
| Secondary ink | `#495C5C` | Paths, timing, counts and interaction hints |
| Brand | `#004B49`, `#119E91` | Disk and inner wedge, then the detached outer arc |
| Branch families | `#187E75`, `#6281AD`, `#C89535`, `#879649`, `#2E8F94`, `#717BA4` | First-level folders in the current view |
| Divider | `#D1D9DA` | Hairline above the fixed inspector |

Folder names assign hues deterministically within each view. Successive levels lighten within a branch. Hue repeats across large sets of siblings, so angular position, pale gutters, a dark selection outline and the inspector all help identify a sector. Preserve the existing stale-data tint and recent-activity cue.

## Type and layout

Spell the name **TreePie**. The concept wordmark uses the compact proportions of Instrument Sans Semibold. The shipping window uses the native Windows caption and embedded mark. In the client area, use Segoe UI Semibold for the scan heading and folder names, and Segoe UI Regular for paths, sizes and progress. Windows supplies the fonts.

On startup, centre the mark above the scan target. Show the path on its own line. Keep folder and file counts together and elapsed time below them. Show a determinate track once the scanner has a usable estimate. Leave space for real scan and watch messages. A fast scan can move directly into the chart.

Keep the chart centred and put the current folder and its total in the hub. Show its full path in the window title. Hover darkens the branch and outlines the individual sector. Read the selected path, size and percentage of the current folder from the fixed bottom strip. Use binary units and keep the text clear of the chart. The Parent control steps up one level when viewing a subfolder. Double-clicking the hub returns to the scan root.

## Logo assets and rendering

The [SVG master](../../assets/brand/treepie.svg) uses three filled paths on a transparent 128-unit square. Its negative space is part of the silhouette. Scale both axes equally and keep the detached arc inside the frame.

After changing the master, run `./tools/render-brand.ps1` from the repository root in Windows PowerShell or PowerShell on Windows. The generator accepts absolute, whitespace-separated integer coordinates with `M`, `L`, `C` and `Z`. It writes two checked-in outputs.

- [treepie.ico](../../assets/brand/treepie.ico) contains transparent, supersampled frames at 16, 20, 24, 28, 30, 32, 36, 40, 48, 60, 64, 72, 80, 96, 128 and 256 px. The resource compiler embeds the complete group in the executable. Inspect the fork and arc at 16 px and the curved silhouette at 256 px after a change.
- [logo-paths.inc](../../assets/brand/logo-paths.inc) contains the same points, path commands and fills for GDI+. [DrawLogo](../../Splash.cpp) maps the 128-unit square into the requested rectangle and draws antialiased curves directly at the display size.

GDI+ ships with Windows and also draws the Unicode UI text. Compiling these three paths avoids parsing SVG at launch, adding a third-party link dependency, or distributing loose artwork and font files. Regeneration is a development step. Ordinary builds consume the checked-in outputs.
