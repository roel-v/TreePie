#include "CacheIdentity.h"
#include <windows.h>
#include <aclapi.h>
#include <sddl.h>
#include <shlobj.h>
#include <cstring>
#include <filesystem>
#include <vector>

namespace {
struct UserCache {
    std::wstring directory;
    std::wstring acl;
    bool besideExecutable = false;
};
UserCache IdentifyUser()
{
    HANDLE token;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) {
        return {};
    }
    DWORD bytes = 0;
    GetTokenInformation(token, TokenUser, nullptr, 0, &bytes);
    std::vector<BYTE> buffer(bytes);
    TOKEN_ELEVATION elevation{};
    DWORD used;
    bool valid = GetTokenInformation(token, TokenUser, buffer.data(), bytes, &used) &&
                 GetTokenInformation(token, TokenElevation, &elevation, sizeof(elevation), &used);
    CloseHandle(token);
    LPWSTR sid = nullptr;
    if (!valid || !ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER*>(buffer.data())->User.Sid, &sid)) {
        return {};
    }
    std::wstring user(sid);
    LocalFree(sid);
    wchar_t local[MAX_PATH]{};
    if (FAILED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, SHGFP_TYPE_CURRENT, local))) {
        return {};
    }
    std::vector<wchar_t> module(32768);
    const auto length = GetModuleFileNameW(nullptr, module.data(), static_cast<DWORD>(module.size()));
    if (!length || length >= module.size()) return {};
    const auto exeDir = std::filesystem::path(module.data()).parent_path();
    const DWORD marker = GetFileAttributesW((exeDir / L"TreePie.portable").c_str());
    const bool portable = marker != INVALID_FILE_ATTRIBUTES && !(marker & FILE_ATTRIBUTE_DIRECTORY);
    UserCache result;
    auto base = portable ? exeDir : std::filesystem::path(local) / L"TreePie";
    if (!portable && !CreateDirectoryW(base.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) return {};
    result.besideExecutable = portable && !elevation.TokenIsElevated;
    result.directory = result.besideExecutable ? base.wstring() :
        (base / (elevation.TokenIsElevated ? L"Cache-admin" : L"Cache")).wstring();
#ifdef TREEPIE_CACHE_TEST
    wchar_t session[33]{};
    if (GetEnvironmentVariableW(L"TREEPIE_TEST_SESSION", session, 33) != 32 ||
        wcsspn(session, L"0123456789abcdef") != 32) {
        return {};
    }
    result.directory = (exeDir / (std::wstring(L"Cache-test-") + session)).wstring();
    result.besideExecutable = false;
#endif
    const std::wstring owner = elevation.TokenIsElevated ? L"BA" : user;
    result.acl = L"O:" + owner + L"D:P(A;OICI;FA;;;SY)(A;OICI;FA;;;" + owner + L")";
    return result;
}
const UserCache& User()
{
    static const UserCache user = IdentifyUser();
    return user;
}
std::wstring FixedVolumePath(const std::wstring& path)
{
    wchar_t mount[MAX_PATH]{};
    if (!GetVolumePathNameW(path.c_str(), mount, MAX_PATH) || GetDriveTypeW(mount) != DRIVE_FIXED) {
        return {};
    }
    HANDLE handle =
        CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                    OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (handle == INVALID_HANDLE_VALUE) {
        return {};
    }
    std::vector<wchar_t> name(32768);
    DWORD length = GetFinalPathNameByHandleW(handle, name.data(), static_cast<DWORD>(name.size()), VOLUME_NAME_GUID);
    CloseHandle(handle);
    if (!length || length >= name.size()) {
        return {};
    }
    std::wstring finalPath(name.data(), length);
    const auto volumeEnd = finalPath.find(L"}\\");
    if (volumeEnd == std::wstring::npos || GetDriveTypeW(finalPath.substr(0, volumeEnd + 2).c_str()) != DRIVE_FIXED) {
        return {};
    }
    while (!finalPath.empty() && finalPath.back() == L'\\') {
        finalPath.pop_back();
    }
    return finalPath;
}

bool Contains(const std::wstring& parent, const std::wstring& child)
{
    return child.size() >= parent.size() && !_wcsnicmp(parent.c_str(), child.c_str(), parent.size()) &&
           (child.size() == parent.size() || child[parent.size()] == L'\\');
}
} // namespace

CacheIdentity ResolveCacheIdentity(const std::wstring& path)
{
    CacheIdentity result;
    result.volumePath = FixedVolumePath(path);
    if (result.volumePath.empty() || User().directory.empty()) {
        return {};
    }
    const std::filesystem::path store(User().directory);
    result.directory = User().directory;
    auto cache = FixedVolumePath(store.wstring());
    if (cache.empty()) {
        const auto parent = FixedVolumePath(store.parent_path().wstring());
        if (parent.empty()) return result; // Data may be on removable storage while scanning a fixed disk.
        cache = parent + L"\\" + store.filename().wstring();
    }
    if (!User().besideExecutable && Contains(cache, result.volumePath)) {
        return {};
    }
    if (Contains(result.volumePath, cache)) {
        result.excludeFilesOnly = User().besideExecutable;
        if (cache.size() > result.volumePath.size()) result.excludedRelative = cache.substr(result.volumePath.size() + 1);
    }
    return result;
}

std::wstring TreePieDataDirectory()
{
    const auto& path = User().directory;
    return EnsurePrivateCacheDirectory(path) ? path : std::wstring{};
}

bool EnsurePrivateCacheDirectory(const std::wstring& path)
{
    const auto& user = User();
    if (path.empty() || path != user.directory) {
        return false;
    }
    if (user.besideExecutable) return true;
    PSECURITY_DESCRIPTOR expected = nullptr;
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(user.acl.c_str(), SDDL_REVISION_1, &expected, nullptr)) {
        return false;
    }
    SECURITY_ATTRIBUTES security{sizeof(security), expected, FALSE};
    bool available = CreateDirectoryW(path.c_str(), &security) || GetLastError() == ERROR_ALREADY_EXISTS;
    DWORD attributes = GetFileAttributesW(path.c_str());
    PACL actualAcl = nullptr, expectedAcl = nullptr;
    PSECURITY_DESCRIPTOR actual = nullptr;
    PSID actualOwner = nullptr, expectedOwner = nullptr;
    BOOL present, defaulted;
    bool ok =
        available && attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) &&
        !(attributes & FILE_ATTRIBUTE_REPARSE_POINT) &&
        GetNamedSecurityInfoW(path.c_str(), SE_FILE_OBJECT, DACL_SECURITY_INFORMATION | OWNER_SECURITY_INFORMATION,
                              &actualOwner, nullptr, &actualAcl, nullptr, &actual) == ERROR_SUCCESS &&
        GetSecurityDescriptorOwner(expected, &expectedOwner, &defaulted) && EqualSid(actualOwner, expectedOwner) &&
        GetSecurityDescriptorDacl(expected, &present, &expectedAcl, &defaulted) && actualAcl && expectedAcl &&
        actualAcl->AclSize == expectedAcl->AclSize && !memcmp(actualAcl, expectedAcl, actualAcl->AclSize);
    LocalFree(actual);
    LocalFree(expected);
    return ok;
}
