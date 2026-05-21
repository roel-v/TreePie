# TreePie Scanner Baseline Benchmark

Date: 2026-05-21

This captures scanner-only timings before and after the Unicode scanner speedup work. The benchmark executable is temporary and links directly against `DirectoryNode` and `DirectoryScanner`; it does not render the UI.

Versions:

- `baseline-pre-unicode`: commit `b1d1f1c` (`Put function braces on new lines`), built from `C:\tmp\treepie-baseline`.
- `unicode-optimized-working-tree`: commit `962a4c7` plus current uncommitted scanner speedups in the main worktree.

Method:

- 3 timed scanner runs per sample and implementation.
- D: is labelled SSD; E: is labelled HDD per the benchmark request.
- Each sample records directory count, file count, maximum depth, and byte count from a separate enumeration pass.
- Treat HDD first-run outliers as cache/disk-state effects; compare medians first and keep min/max visible.

Raw data files:

- `scanner-benchmark-summary.csv`
- `scanner-benchmark-raw.csv`

## Summary

| Sample | Drive | Media | Dirs | Files | Depth | Baseline median ms | Optimized median ms | Optimized / baseline |
|---|---:|---|---:|---:|---:|---:|---:|---:|
| D-large-github-qgis | D | SSD | 7299 | 70592 | 13 | 213.685 | 226.321 | 1.059x |
| D-medium-agents-mgmt | D | SSD | 296 | 528 | 5 | 7.214 | 12.856 | 1.782x |
| D-small-treepie | D | SSD | 259 | 527 | 6 | 6.069 | 7.668 | 1.263x |
| E-large-anaconda3 | E | HDD | 18057 | 166278 | 15 | 547.544 | 538.517 | 0.984x |
| E-medium-osgeo4w | E | HDD | 242 | 3370 | 9 | 8.295 | 12.923 | 1.558x |
| E-medium-python311 | E | HDD | 10354 | 96084 | 15 | 343.786 | 359.817 | 1.047x |

## Per-Version Min/Median/Max

| Sample | Version | Min ms | Median ms | Max ms | Bytes |
|---|---|---:|---:|---:|---:|
| D-large-github-qgis | baseline-pre-unicode | 204.995 | 213.685 | 239.721 | 24476673223 |
| D-large-github-qgis | unicode-optimized-working-tree | 223.213 | 226.321 | 226.557 | 24476673223 |
| D-medium-agents-mgmt | baseline-pre-unicode | 7.016 | 7.214 | 7.343 | 19758980 |
| D-medium-agents-mgmt | unicode-optimized-working-tree | 12.796 | 12.856 | 13.894 | 19758980 |
| D-small-treepie | baseline-pre-unicode | 5.726 | 6.069 | 6.185 | 1174907854 |
| D-small-treepie | unicode-optimized-working-tree | 7.593 | 7.668 | 8.057 | 1174907854 |
| E-large-anaconda3 | baseline-pre-unicode | 529.873 | 547.544 | 19404.2 | 5059407778 |
| E-large-anaconda3 | unicode-optimized-working-tree | 535.438 | 538.517 | 540.533 | 5059407778 |
| E-medium-osgeo4w | baseline-pre-unicode | 8.287 | 8.295 | 8.754 | 1241626615 |
| E-medium-osgeo4w | unicode-optimized-working-tree | 12.24 | 12.923 | 13.291 | 1241626615 |
| E-medium-python311 | baseline-pre-unicode | 342.538 | 343.786 | 17142.6 | 5378070214 |
| E-medium-python311 | unicode-optimized-working-tree | 324.29 | 359.817 | 869.784 | 5378070214 |

## Initial Reading

The optimized Unicode scanner removes the worst conversion pattern and stays close to the pre-Unicode baseline on the larger trees, especially on `E:\anaconda3`. It is still slower on small/medium trees where fixed overhead and per-node UTF-8 name storage dominate. For actual full-drive scans, the next likely wins are reducing per-directory UTF-8 node-name conversion, adding a depth/size pruning strategy, or moving to a concurrent crawler with bounded I/O parallelism.
