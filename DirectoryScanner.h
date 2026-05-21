#pragma once

#include <windows.h>

class DirectoryNode;

class DirectoryScanner {
public:
    INT64 Scan(DirectoryNode& node, LPCSTR path, LPCSTR displayName);
};
