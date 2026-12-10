# TreePie Extended Scanner Benchmark

Date: 2026-05-21 19:57:24 +02:00

This benchmark compares the pre-Unicode scanner against the optimized Unicode scanner across SSD (`D:`) and HDD (`E:`) samples selected for different tree sizes, depths, and breadths.

Versions:

- `baseline-pre-unicode`: commit `b1d1f1c`.
- `unicode-wide-internal`: commit `328e4dc+wide-internal-working-tree`.

Method:

- 3 timed scanner-only runs per sample and implementation.
- Each run links directly against `DirectoryNode` and `DirectoryScanner`; no UI rendering is included.
- Each sample records category, media, directory count, file count, maximum depth, bytes, and min/median/max timings.
- Median is the primary comparison value. Min/max remain visible because HDD timings can have large cache and seek outliers.

Raw data files:

- `scanner-benchmark-extended-summary.csv`
- `scanner-benchmark-extended-raw.csv`

## Summary

| Sample | Category | Media | Dirs | Files | Depth | Baseline median ms | Unicode median ms | Unicode delta |
|---|---|---|---:|---:|---:|---:|---:|---:|
| D-large-qgis | large broad source tree | SSD | 7299 | 70592 | 13 | 891.593 | 404.768 | -54.602% |
| D-large-qt | large deep source tree | SSD | 33214 | 340342 | 20 | 1480.11 | 1518.04 | 2.563% |
| D-medium-geowb | medium Python/source tree | SSD | 3520 | 29409 | 13 | 106.838 | 167.234 | 56.53% |
| D-small-agents-mgmt | small support repo | SSD | 296 | 528 | 5 | 7.982 | 12.372 | 54.999% |
| D-tiny-treepie | small source tree | SSD | 278 | 606 | 6 | 6.779 | 12.866 | 89.792% |
| E-large-anaconda3 | large package tree | HDD | 18057 | 166278 | 15 | 1173.45 | 1129.05 | -3.784% |
| E-large-stable-diffusion | large model/tool tree | HDD | 17247 | 143723 | 16 | 2842.3 | 12061.1 | 324.343% |
| E-medium-nodejs | runtime install tree | HDD | 458 | 1838 | 9 | 36.293 | 51.206 | 41.091% |
| E-medium-python311 | deep install tree | HDD | 10354 | 96084 | 15 | 3126.01 | 727.188 | -76.738% |
| E-small-osgeo4w | small install tree | HDD | 242 | 3370 | 9 | 8.451 | 14.267 | 68.82% |

## Per-Version Min/Median/Max

| Sample | Version | Min ms | Median ms | Max ms | Bytes |
|---|---|---:|---:|---:|---:|
| D-large-qgis | baseline-pre-unicode | 823.24 | 891.593 | 1032.01 | 24476673223 |
| D-large-qgis | unicode-wide-internal | 256.639 | 404.768 | 678.711 | 24476673223 |
| D-large-qt | baseline-pre-unicode | 1479.52 | 1480.11 | 1667.55 | 21799820094 |
| D-large-qt | unicode-wide-internal | 1460.35 | 1518.04 | 1644.52 | 21799820094 |
| D-medium-geowb | baseline-pre-unicode | 105.866 | 106.838 | 108.333 | 1183531212 |
| D-medium-geowb | unicode-wide-internal | 120.167 | 167.234 | 302.205 | 1183531212 |
| D-small-agents-mgmt | baseline-pre-unicode | 7.23 | 7.982 | 10.127 | 19758980 |
| D-small-agents-mgmt | unicode-wide-internal | 10.231 | 12.372 | 12.544 | 19758980 |
| D-tiny-treepie | baseline-pre-unicode | 6.66 | 6.779 | 6.853 | 1175670452 |
| D-tiny-treepie | unicode-wide-internal | 8.087 | 12.866 | 13.23 | 1175670452 |
| E-large-anaconda3 | baseline-pre-unicode | 1121.17 | 1173.45 | 1772.67 | 5059407778 |
| E-large-anaconda3 | unicode-wide-internal | 1102.78 | 1129.05 | 1151.8 | 5059407778 |
| E-large-stable-diffusion | baseline-pre-unicode | 1117.61 | 2842.3 | 31255 | 113110277050 |
| E-large-stable-diffusion | unicode-wide-internal | 1146.17 | 12061.1 | 45507.6 | 113110277050 |
| E-medium-nodejs | baseline-pre-unicode | 35.905 | 36.293 | 39.028 | 102501357 |
| E-medium-nodejs | unicode-wide-internal | 49.497 | 51.206 | 64.825 | 102501357 |
| E-medium-python311 | baseline-pre-unicode | 687.052 | 3126.01 | 44751.9 | 5378070214 |
| E-medium-python311 | unicode-wide-internal | 710.745 | 727.188 | 852.889 | 5378070214 |
| E-small-osgeo4w | baseline-pre-unicode | 7.699 | 8.451 | 8.954 | 1241626615 |
| E-small-osgeo4w | unicode-wide-internal | 13.749 | 14.267 | 14.631 | 1241626615 |
