# Phase 1 — Scan outcomes and cache identity

Start from DirectoryScanner::Scan, ScanWide, ScanChild, ScanRequest and ScanResult. Today an enumeration error can
produce a zero-byte tree. Introduce a reliable publication decision before persisting any result.

1. Return an explicit root outcome alongside the byte count. Distinguish success (including a confirmed empty root),
   missing, failed and canceled. Inspect both initial enumeration failure and terminal FindNextFileW error. Treat
   normal exhaustion as success. Retain the existing treatment of skipped children, reparse points and file sizes.
2. Update createObjects and PublishScanResult to carry the outcome and avoid treating failed enumeration as a delete.
   Preserve the known-missing subtree repair path. Audit the scanner benchmark and each existing caller of Scan.
3. At both picker and command-line startup, use the existing root validation first. Resolve the actual volume serving
   the path, including mounted volumes; use drive type and volume identity rather than a drive letter. Exclude network
   aliases and removable drives before opening a database. Fail uncertain identity as an ordinary cache miss.
4. Define compatibility from normalized root path components, volume identity, user and elevation context, and a
   version for scan semantics. Use existing PathUtils conventions for Unicode and root separators. Keep watch mode
   outside the compatibility key because it does not change size calculation.
5. Define private per-user cache placement on the configured fast disk. Verify the directory's protection before
   storing path names, with separate storage for elevated work. Keep build outputs, vcpkg caches and compiler
   scratch under the configured D-drive paths.

**Gate.** Build x64 Debug and Release. Exercise an empty root, inaccessible root, genuine removal, cancellation and
ordinary nonempty tree. Compare totals against the existing scanner fixture. Verify both startup entry points,
fixed-drive aliases, mismatched identities and the exclusion of removable and mapped network drives. The ordinary
uncached startup and existing subtree refresh must still work before phase 2.
