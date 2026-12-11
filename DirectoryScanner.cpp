#include "DirectoryScanner.h"

#include "DirectoryNode.h"
#include "CacheIdentity.h"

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
    const std::wstring& excludedDirectory;
    bool excludeFilesOnly;
    ScanOutcome outcome = ScanOutcome::Complete;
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
                             const std::atomic_bool* cancelFlag, ScanProgress* progress, ScanOutcome* outcome,
                             const std::wstring& excludedDirectory, bool excludeFilesOnly)
{
    if (path.empty()) {
        if (outcome) *outcome = ScanOutcome::Failed;
        node.ClearChildren();
        node.SetName(displayName);
        node.SetSize(0);
        return 0;
    }

    std::wstring scanPath = path;
    node.SetName(displayName.empty() ? path : displayName);
    Traversal scan{cancelFlag, progress, progress ? UsedVolumeBytes(path) : 0, excludedDirectory, excludeFilesOnly};
    const INT64 size = ScanWide(node, scanPath, scan, progress && !scan.volumeBytes ? 1.0 : 0.0);
    if (progress) {
        scan.Publish(true);
    }
    if (outcome) *outcome = IsCanceled(cancelFlag) ? ScanOutcome::Canceled : scan.outcome;
    return size;
}

INT64 DirectoryScanner::ScanChild(DirectoryNode& parent, std::wstring& path, const wchar_t* name,
                                  Traversal& scan, double share)
{
    DirectoryNode* child = parent.AddChild();
    child->SetName(name);
    const size_t pathLength = path.size();
    path.append(name);
    if (!scan.excludeFilesOnly && !scan.excludedDirectory.empty() && _wcsicmp(path.c_str(), scan.excludedDirectory.c_str()) == 0) {
        path.resize(pathLength);
        parent.RemoveLastChild();
        return 0;
    }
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
    const DWORD openError = first == INVALID_HANDLE_VALUE ? GetLastError() : ERROR_SUCCESS;
    path.resize(pathLength);

    if (first == INVALID_HANDLE_VALUE) {
        if (!node.Parent()) {
            const DWORD attributes = GetFileAttributesW(path.c_str());
            if (openError == ERROR_PATH_NOT_FOUND || (openError == ERROR_FILE_NOT_FOUND &&
                attributes == INVALID_FILE_ATTRIBUTES)) scan.outcome = ScanOutcome::Missing;
            else if (openError != ERROR_FILE_NOT_FOUND || !(attributes & FILE_ATTRIBUTE_DIRECTORY))
                scan.outcome = ScanOutcome::Failed;
        }
        scan.finished += share;
        node.SetSize(0);
        return 0;
    }

    INT64 size = 0;
    // Divide large work estimates among the children found by this enumeration.
    // Smaller branches keep streaming depth-first with no list of names to buffer.
    const bool subdivide = share >= 0.002;
    const bool omitDataFiles = scan.excludeFilesOnly && !_wcsicmp(path.c_str(), scan.excludedDirectory.c_str());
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
        } else if (!omitDataFiles || !IsTreePieDataFile(findData.cFileName)) {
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

    if (!node.Parent() && GetLastError() != ERROR_NO_MORE_FILES) scan.outcome = ScanOutcome::Failed;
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
