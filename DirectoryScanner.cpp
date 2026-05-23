#include "DirectoryScanner.h"

#include "DirectoryNode.h"

#include <string>

namespace {
bool IsScannableDirectory(const WIN32_FIND_DATAW& findData)
{
    if ((findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
        return false;
    }
    if ((findData.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0) {
        return false;
    }

    const size_t nameLength = wcslen(findData.cFileName);
    return nameLength > 0 && findData.cFileName[nameLength - 1] != L'.';
}

INT64 FileSize(const WIN32_FIND_DATAW& findData)
{
    const DWORD invalidSizeHigh = 0xCCCCCCCC;
    if (findData.nFileSizeHigh == invalidSizeHigh) {
        return 0;
    }

    return static_cast<INT64>(findData.nFileSizeHigh) * (static_cast<INT64>(MAXDWORD) + 1) + findData.nFileSizeLow;
}
} // namespace

INT64 DirectoryScanner::Scan(DirectoryNode& node, const std::wstring& path, const std::wstring& displayName)
{
    if (path.empty()) {
        node.ClearChildren();
        node.SetName(displayName);
        node.SetSize(0);
        return 0;
    }

    std::wstring scanPath = path;
    node.SetName(displayName.empty() ? path : displayName);
    return ScanWide(node, scanPath);
}

INT64 DirectoryScanner::ScanWide(DirectoryNode& node, std::wstring& path)
{
    node.ClearChildren();

    const size_t pathLength = path.size();
    path.append(L"*.*");

    WIN32_FIND_DATAW findData;
    HANDLE first = FindFirstFileExW(path.c_str(), FindExInfoBasic, &findData, FindExSearchNameMatch, nullptr,
                                    FIND_FIRST_EX_LARGE_FETCH);
    path.resize(pathLength);

    if (first == INVALID_HANDLE_VALUE) {
        node.SetSize(0);
        return 0;
    }

    INT64 size = 0;
    do {
        if (IsScannableDirectory(findData)) {
            DirectoryNode* child = node.AddChild();
            if (child) {
                child->SetName(findData.cFileName);
                path.append(findData.cFileName);
                path.push_back(L'\\');
                const INT64 childSize = ScanWide(*child, path);
                path.resize(pathLength);
                if (childSize > 0) {
                    size += childSize;
                } else {
                    node.RemoveLastChild();
                }
            }
        } else {
            size += FileSize(findData);
        }
    } while (FindNextFileW(first, &findData));

    FindClose(first);
    node.SetSize(size);
    node.SortChildrenBySize();
    return size;
}
