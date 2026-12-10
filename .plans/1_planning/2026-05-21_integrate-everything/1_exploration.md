# Integrate Everything - Exploration

## Goal

Explore an optional scanner backend that uses Voidtools Everything to avoid live filesystem traversal when an
Everything index can provide the data TreePie needs.

## Current Context

TreePie currently scans directories directly with Win32 enumeration. Recent scanner benchmarks show that live scans are
sensitive to machine state, especially on spinning disks. Everything may already maintain a file and folder index, so an
Everything-backed scanner could be significantly faster for indexed volumes.

## Things To Verify

- Whether `es.exe` is installed and discoverable on the user's machine.
- Whether Everything is running when TreePie starts.
- Whether folder-size indexing is enabled. Everything indexes file size by default, but folder sizes require the
  `Index folder size` option.
- Whether command-line `es.exe` is sufficient or whether TreePie should use the Everything SDK/API directly.
- Whether Everything can cheaply return immediate child folders and cumulative size for each child under a selected
  root.
- How results compare against the scanner benchmark harness on SSD and HDD samples.

## Candidate Prototype

Start with an external `es.exe` experiment before changing the app:

- Query a folder's indexed size with `exact:folder:"D:\path"` plus size output.
- Query direct children under a root and collect child folder sizes.
- Compare result completeness and speed against TreePie's scanner benchmark samples.

If the command-line prototype is reliable, consider a proper `EverythingScanner` implementation using the SDK/API.

## Risks

- Everything may not be installed, running, or configured to index folder sizes.
- Indexed data may be stale or exclude paths TreePie would otherwise scan.
- Shelling out to `es.exe` repeatedly could erase the performance benefit unless queries are batched.
- This should remain optional; the Win32 scanner is still needed as a fallback.

