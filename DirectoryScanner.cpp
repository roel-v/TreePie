#include "DirectoryScanner.h"

#include "DirectoryNode.h"
#include "Utf8.h"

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

INT64 DirectoryScanner::Scan(DirectoryNode& node, const std::string& path, const std::string& displayName)
{
    UNREFERENCED_PARAMETER(displayName);

    node.ClearChildren();
    node.SetName(path);

    const std::wstring pathWide = U2W(path);
    if (pathWide.empty()) {
        return 0;
    }

    const std::wstring searchPath = pathWide + L"*.*";
    WIN32_FIND_DATAW findData;
    HANDLE first = FindFirstFileW(searchPath.c_str(), &findData);
    if (first == INVALID_HANDLE_VALUE) {
        node.SetSize(0);
        return 0;
    }

    INT64 size = 0;
    do {
        if (IsScannableDirectory(findData)) {
            const std::string childName = W2U(findData.cFileName);
            const std::string childPath = path + childName + "\\";
            DirectoryNode* child = node.AddChild();
            if (child) {
                size += Scan(*child, childPath, childName);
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
