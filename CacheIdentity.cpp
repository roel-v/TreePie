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
    std::filesystem::path base = GetDriveTypeW(L"D:\\") == DRIVE_FIXED ? L"D:\\" : local;
    UserCache result;
    result.directory = (base / (L"TreePieCache-" + user + (elevation.TokenIsElevated ? L"-admin" : L""))).wstring();
#ifdef TREEPIE_CACHE_TEST
    wchar_t session[33]{};
    if (GetEnvironmentVariableW(L"TREEPIE_TEST_SESSION", session, 33) != 32 ||
        wcsspn(session, L"0123456789abcdef") != 32) {
        return {};
    }
    result.directory += std::wstring(L"-test-") + session;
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
    const auto cacheParent = FixedVolumePath(store.parent_path().wstring());
    if (cacheParent.empty()) {
        return {};
    }
    const auto cache = cacheParent + L"\\" + store.filename().wstring();
    if (Contains(cache, result.volumePath)) {
        return {};
    }
    if (Contains(result.volumePath, cache)) {
        result.excludedRelative = cache.substr(result.volumePath.size() + 1);
    }
    result.directory = User().directory;
    return result;
}

bool EnsurePrivateCacheDirectory(const std::wstring& path)
{
    const auto& user = User();
    if (path.empty() || path != user.directory) {
        return false;
    }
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
