#include "DirectoryNode.h"
#include "DirectoryScanner.h"

#include <windows.h>

#include <algorithm>
#include <chrono>
#include <iostream>
#include <string>
#include <vector>

struct TreeStats {
    unsigned long long directories = 0;
    unsigned long long files = 0;
    unsigned long long bytes = 0;
    unsigned int maxDepth = 0;
};

bool IsDotDirectory(const wchar_t* name)
{
    return name[0] == L'.' && (name[1] == L'\0' || (name[1] == L'.' && name[2] == L'\0'));
}

void CountTree(std::wstring& path, unsigned int depth, TreeStats& stats)
{
    const size_t pathLength = path.size();
    path.append(L"*.*");

    WIN32_FIND_DATAW findData;
    HANDLE first = FindFirstFileExW(path.c_str(), FindExInfoBasic, &findData, FindExSearchNameMatch, nullptr,
                                    FIND_FIRST_EX_LARGE_FETCH);
    path.resize(pathLength);
    if (first == INVALID_HANDLE_VALUE) {
        return;
    }

    if (depth > stats.maxDepth) {
        stats.maxDepth = depth;
    }

    do {
        if ((findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
            if ((findData.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) == 0 &&
                !IsDotDirectory(findData.cFileName)) {
                ++stats.directories;
                path.append(findData.cFileName);
                path.push_back(L'\\');
                CountTree(path, depth + 1, stats);
                path.resize(pathLength);
            }
        } else {
            ++stats.files;
            stats.bytes += (static_cast<unsigned long long>(findData.nFileSizeHigh) << 32) | findData.nFileSizeLow;
        }
    } while (FindNextFileW(first, &findData));

    FindClose(first);
}

std::string WideArgToUtf8(const std::wstring& text)
{
    if (text.empty()) {
        return std::string();
    }

    const int size =
        WideCharToMultiByte(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
    std::string utf8(static_cast<size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), &utf8[0], size, nullptr, nullptr);
    return utf8;
}

std::wstring ScanPathFromArgs(int argc, wchar_t** argv)
{
    if (argc < 2) {
        return std::wstring();
    }

    std::wstring path = argv[1];
    if (!path.empty() && path.back() != L'\\' && path.back() != L'/') {
        path.push_back(L'\\');
    }
    return path;
}

INT64 ScanDirectory(DirectoryScanner& scanner, DirectoryNode& root, const std::wstring& pathWide,
                    const std::string& pathUtf8)
{
#ifdef TREEPIE_BENCHMARK_BASELINE
    return scanner.Scan(root, pathUtf8.c_str(), pathUtf8.c_str());
#elif defined(TREEPIE_BENCHMARK_UTF8_INTERNAL)
    return scanner.Scan(root, pathUtf8, pathUtf8);
#else
    return scanner.Scan(root, pathWide, pathWide);
#endif
}

int wmain(int argc, wchar_t** argv)
{
    const std::wstring scanPathWide = ScanPathFromArgs(argc, argv);
    const int runs = argc > 2 ? _wtoi(argv[2]) : 5;
    if (scanPathWide.empty()) {
        std::wcerr << L"usage: scanner_benchmark <directory> [runs]\n";
        return 2;
    }

    TreeStats stats;
    std::wstring countPath = scanPathWide;
    CountTree(countPath, 0, stats);

    const std::string scanPathUtf8 = WideArgToUtf8(scanPathWide);
    std::vector<double> milliseconds;
    milliseconds.reserve(static_cast<size_t>(runs));

    for (int run = 0; run < runs; ++run) {
        DirectoryNode root;
        DirectoryScanner scanner;
        const auto started = std::chrono::steady_clock::now();
        const INT64 bytes = ScanDirectory(scanner, root, scanPathWide, scanPathUtf8);
        const auto stopped = std::chrono::steady_clock::now();
        const double ms = std::chrono::duration<double, std::milli>(stopped - started).count();
        milliseconds.push_back(ms);
        std::cout << "run," << (run + 1) << "," << ms << "," << bytes << "\n";
    }

    std::sort(milliseconds.begin(), milliseconds.end());
    const double median = milliseconds[milliseconds.size() / 2];
    std::cout << "summary," << scanPathUtf8 << "," << runs << "," << milliseconds.front() << "," << median << ","
              << milliseconds.back() << "," << stats.directories << "," << stats.files << "," << stats.maxDepth << ","
              << stats.bytes << "\n";
    return 0;
}
