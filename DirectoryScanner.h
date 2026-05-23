#pragma once

#include <windows.h>

#include <atomic>
#include <string>

class DirectoryNode;

class DirectoryScanner {
public:
    INT64 Scan(DirectoryNode& node, const std::wstring& path, const std::wstring& displayName,
               const std::atomic_bool* cancelFlag = nullptr);

private:
    INT64 ScanWide(DirectoryNode& node, std::wstring& path, const std::atomic_bool* cancelFlag);
};
