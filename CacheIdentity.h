#pragma once
#include <string>

struct CacheIdentity {
    std::wstring directory;
    std::wstring volumePath;
    std::wstring excludedRelative;
    bool Eligible() const
    {
        return !volumePath.empty() && !directory.empty();
    }
};
CacheIdentity ResolveCacheIdentity(const std::wstring& path);
bool EnsurePrivateCacheDirectory(const std::wstring& path);
