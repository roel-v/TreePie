#pragma once

#include <windows.h>

#include <atomic>
#include <string>

class DirectoryNode;

enum class ScanOutcome { Complete, Missing, Failed, Canceled };

struct ScanProgress {
    const ULONGLONG started = GetTickCount64();
    std::atomic<ULONGLONG> directories{0};
    std::atomic<ULONGLONG> files{0};
    std::atomic<unsigned> perMille{0};
    std::atomic_bool indexing{false};
};

class DirectoryScanner {
public:
    INT64 Scan(DirectoryNode& node, const std::wstring& path, const std::wstring& displayName,
               const std::atomic_bool* cancelFlag = nullptr, ScanProgress* progress = nullptr,
               ScanOutcome* outcome = nullptr, const std::wstring& excludedDirectory = {},
               bool excludeFilesOnly = false);

private:
    struct Traversal;
    static INT64 ScanWide(DirectoryNode& node, std::wstring& path, Traversal& scan, double share);
    static INT64 ScanChild(DirectoryNode& parent, std::wstring& path, const wchar_t* name,
                           Traversal& scan, double share);
};
