#pragma once
#include <string>

struct CacheIdentity {
    std::wstring directory;
    std::wstring volumePath;
    std::wstring excludedRelative;
    bool excludeFilesOnly = false;
    bool Eligible() const
    {
        return !volumePath.empty() && !directory.empty();
    }
};
CacheIdentity ResolveCacheIdentity(const std::wstring& path);
bool EnsurePrivateCacheDirectory(const std::wstring& path);
std::wstring TreePieDataDirectory();
inline bool IsTreePieDataFile(const wchar_t* name)
{
    return !_wcsicmp(name, L"snapshots-v1.sqlite") || !_wcsicmp(name, L"snapshots-v1.sqlite-journal") ||
           !_wcsicmp(name, L"snapshots-v1.sqlite-wal") || !_wcsicmp(name, L"snapshots-v1.sqlite-shm") ||
           !_wcsicmp(name, L"window.ini");
}
