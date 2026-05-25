#include "PathUtils.h"

#include <algorithm>
#include <cwctype>
#include <filesystem>
#include <system_error>

bool IsDirectorySeparator(wchar_t character)
{
    return character == L'\\' || character == L'/';
}

std::wstring NormalizeSeparators(std::wstring path)
{
    std::replace(path.begin(), path.end(), L'/', L'\\');
    return path;
}

std::wstring TrimNonRootTrailingSeparators(std::wstring path)
{
    path = NormalizeSeparators(path);

    const std::wstring rootPath = std::filesystem::path(path).root_path().wstring();
    const size_t minimumLength = rootPath.empty() ? 0 : rootPath.size();
    while (path.size() > minimumLength && !path.empty() && IsDirectorySeparator(path.back())) {
        path.pop_back();
    }

    return path;
}

std::wstring NormalizeRootPath(const std::wstring& path)
{
    if (path.empty()) {
        return std::wstring();
    }

    std::error_code error;
    std::filesystem::path absolutePath = std::filesystem::absolute(std::filesystem::path(path), error);
    if (error) {
        absolutePath = std::filesystem::path(path);
    }

    return TrimNonRootTrailingSeparators(absolutePath.lexically_normal().wstring());
}

std::wstring DirectoryIndexKey(const std::wstring& path)
{
    std::wstring key = NormalizeRootPath(path);
    std::transform(key.begin(), key.end(), key.begin(), [](wchar_t character) {
        return static_cast<wchar_t>(std::towlower(character));
    });
    return key;
}

std::wstring ScannerPathFromRoot(const std::wstring& rootPath)
{
    std::wstring scanPath = rootPath;
    if (!scanPath.empty() && !IsDirectorySeparator(scanPath.back())) {
        scanPath.push_back(L'\\');
    }
    return scanPath;
}

bool IsExistingDirectory(const std::wstring& path)
{
    std::error_code error;
    const std::filesystem::path filesystemPath(path);
    return std::filesystem::exists(filesystemPath, error) && !error &&
           std::filesystem::is_directory(filesystemPath, error) && !error;
}
