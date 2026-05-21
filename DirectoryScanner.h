#pragma once

#include <windows.h>

#include <string>

class DirectoryNode;

class DirectoryScanner {
public:
    INT64 Scan(DirectoryNode& node, const std::string& path, const std::string& displayName);

private:
    INT64 ScanWide(DirectoryNode& node, std::wstring& path);
};
