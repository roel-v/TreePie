#pragma once

#include <string>

bool IsDirectorySeparator(wchar_t character);
std::wstring NormalizeSeparators(std::wstring path);
std::wstring TrimNonRootTrailingSeparators(std::wstring path);
std::wstring NormalizeRootPath(const std::wstring& path);
std::wstring DirectoryIndexKey(const std::wstring& path);
std::wstring ScannerPathFromRoot(const std::wstring& rootPath);
bool IsExistingDirectory(const std::wstring& path);
