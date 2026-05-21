#include "DirectoryScanner.h"

#include "DirectoryNode.h"

#include <strsafe.h>

namespace {
bool IsScannableDirectory(const WIN32_FIND_DATA& findData) {
    if ((findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
        return false;
    }
    if ((findData.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0) {
        return false;
    }

    const size_t nameLength = lstrlen(findData.cFileName);
    return nameLength > 0 && findData.cFileName[nameLength - 1] != '.';
}

INT64 FileSize(const WIN32_FIND_DATA& findData) {
    const DWORD invalidSizeHigh = 0xCCCCCCCC;
    if (findData.nFileSizeHigh == invalidSizeHigh) {
        return 0;
    }

    return static_cast<INT64>(findData.nFileSizeHigh) * (static_cast<INT64>(MAXDWORD) + 1) + findData.nFileSizeLow;
}
} // namespace

INT64 DirectoryScanner::Scan(DirectoryNode& node, LPCSTR path, LPCSTR displayName) {
    UNREFERENCED_PARAMETER(displayName);

    node.ClearChildren();
    node.SetName(path);

    char searchPath[1024];
    if (FAILED(StringCchCopy(searchPath, ARRAYSIZE(searchPath), path))) {
        return 0;
    }
    if (FAILED(StringCchCat(searchPath, ARRAYSIZE(searchPath), "*.*"))) {
        return 0;
    }

    WIN32_FIND_DATA findData;
    HANDLE first = FindFirstFile(searchPath, &findData);
    if (first == INVALID_HANDLE_VALUE) {
        node.SetSize(0);
        return 0;
    }

    INT64 size = 0;
    do {
        if (IsScannableDirectory(findData)) {
            char childPath[1024];
            if (SUCCEEDED(StringCchCopy(childPath, ARRAYSIZE(childPath), path)) &&
                SUCCEEDED(StringCchCat(childPath, ARRAYSIZE(childPath), findData.cFileName)) &&
                SUCCEEDED(StringCchCat(childPath, ARRAYSIZE(childPath), "\\"))) {
                DirectoryNode* child = node.AddChild();
                if (child) {
                    size += Scan(*child, childPath, findData.cFileName);
                }
            }
        } else {
            size += FileSize(findData);
        }
    } while (FindNextFile(first, &findData));

    FindClose(first);
    node.SetSize(size);
    node.SortChildrenBySize();
    return size;
}
