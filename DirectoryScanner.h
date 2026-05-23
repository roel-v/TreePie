#pragma once

#include <windows.h>

#include <string>

class DirectoryNode;

class DirectoryScanner {
public:
    INT64 Scan(DirectoryNode& node, const std::wstring& path, const std::wstring& displayName);

private:
    INT64 ScanWide(DirectoryNode& node, std::wstring& path);
};
