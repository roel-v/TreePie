#include "DirectoryScanner.h"

#include "DirectoryNode.h"

#include <atomic>
#include <string>
#include <vector>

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

bool IsCanceled(const std::atomic_bool* cancelFlag)
{
    return cancelFlag && cancelFlag->load();
}

ULONGLONG UsedVolumeBytes(const std::wstring& path)
{
    if (path.size() != 3 || path[1] != L':' || (path[2] != L'\\' && path[2] != L'/') ||
        GetDriveTypeW(path.c_str()) != DRIVE_FIXED) {
        return 0;
    }
    ULARGE_INTEGER total{}, available{};
    if (!GetDiskFreeSpaceExW(path.c_str(), &available, &total, nullptr) || available.QuadPart >= total.QuadPart) {
        return 0;
    }
    return total.QuadPart - available.QuadPart;
}
} // namespace

struct DirectoryScanner::Traversal {
    const std::atomic_bool* cancelFlag;
    ScanProgress* progress;
    ULONGLONG volumeBytes;
    ULONGLONG directories = 0;
    ULONGLONG files = 0;
    ULONGLONG bytes = 0;
    ULONGLONG nextUpdate = 0;
    double finished = 0;

    void Publish(bool force = false)
    {
        const ULONGLONG now = GetTickCount64();
        if (force || now >= nextUpdate) {
            progress->directories.store(directories, std::memory_order_relaxed);
            progress->files.store(files, std::memory_order_relaxed);
            // Logical file lengths can exceed used volume space (e.g. sparse files).
            const double fraction = volumeBytes ? static_cast<double>(bytes) / volumeBytes : finished;
            progress->perMille.store(fraction >= 1.0 ? 1000u : static_cast<unsigned>(fraction * 1000),
                                     std::memory_order_relaxed);
            nextUpdate = now + 250;
        }
    }
};

INT64 DirectoryScanner::Scan(DirectoryNode& node, const std::wstring& path, const std::wstring& displayName,
                             const std::atomic_bool* cancelFlag, ScanProgress* progress)
{
    if (path.empty()) {
        node.ClearChildren();
        node.SetName(displayName);
        node.SetSize(0);
        return 0;
    }

    std::wstring scanPath = path;
    node.SetName(displayName.empty() ? path : displayName);
    Traversal scan{cancelFlag, progress, progress ? UsedVolumeBytes(path) : 0};
    const INT64 size = ScanWide(node, scanPath, scan, progress && !scan.volumeBytes ? 1.0 : 0.0);
    if (progress) {
        scan.Publish(true);
    }
    return size;
}

INT64 DirectoryScanner::ScanChild(DirectoryNode& parent, std::wstring& path, const wchar_t* name,
                                  Traversal& scan, double share)
{
    DirectoryNode* child = parent.AddChild();
    child->SetName(name);
    const size_t pathLength = path.size();
    path.append(name);
    path.push_back(L'\\');
    const INT64 size = ScanWide(*child, path, scan, share);
    path.resize(pathLength);
    if (size <= 0 || IsCanceled(scan.cancelFlag)) {
        parent.RemoveLastChild();
        return 0;
    }
    return size;
}

INT64 DirectoryScanner::ScanWide(DirectoryNode& node, std::wstring& path, Traversal& scan, double share)
{
    node.ClearChildren();
    if (IsCanceled(scan.cancelFlag)) {
        node.SetSize(0);
        return 0;
    }

    if (scan.progress) {
        ++scan.directories;
        scan.Publish();
    }
    const size_t pathLength = path.size();
    path.append(L"*.*");

    WIN32_FIND_DATAW findData;
    HANDLE first = FindFirstFileExW(path.c_str(), FindExInfoBasic, &findData, FindExSearchNameMatch, nullptr,
                                    FIND_FIRST_EX_LARGE_FETCH);
    path.resize(pathLength);

    if (first == INVALID_HANDLE_VALUE) {
        scan.finished += share;
        node.SetSize(0);
        return 0;
    }

    INT64 size = 0;
    // Divide large work estimates among the children found by this enumeration.
    // Smaller branches keep streaming depth-first with no list of names to buffer.
    const bool subdivide = share >= 0.002;
    std::vector<std::wstring> subfolders;
    do {
        if (IsCanceled(scan.cancelFlag)) {
            break;
        }

        if (IsScannableDirectory(findData)) {
            if (subdivide) {
                subfolders.emplace_back(findData.cFileName);
            } else {
                size += ScanChild(node, path, findData.cFileName, scan, 0.0);
            }
        } else {
            const INT64 bytes = FileSize(findData);
            size += bytes;
            if (scan.progress && !(findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                scan.bytes += bytes;
                ++scan.files;
                if (scan.files % 256 == 0) {
                    scan.Publish();
                }
            }
        }
    } while (FindNextFileW(first, &findData));

    FindClose(first);
    if (!subfolders.empty()) {
        const double childShare = share / subfolders.size();
        for (const auto& name : subfolders) {
            if (IsCanceled(scan.cancelFlag)) {
                break;
            }
            size += ScanChild(node, path, name.c_str(), scan, childShare);
        }
    } else {
        scan.finished += share;
    }
    node.SetSize(size);
    node.SortChildrenBySize();
    return size;
}
