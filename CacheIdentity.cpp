#include "CacheIdentity.h"
#include <windows.h>
#include <aclapi.h>
#include <sddl.h>
#include <shlobj.h>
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
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return {};
    DWORD bytes = 0;
    GetTokenInformation(token, TokenUser, nullptr, 0, &bytes);
    std::vector<BYTE> buffer(bytes);
    TOKEN_ELEVATION elevation{};
    DWORD used;
    bool valid = GetTokenInformation(token, TokenUser, buffer.data(), bytes, &used) &&
                 GetTokenInformation(token, TokenElevation, &elevation, sizeof(elevation), &used);
    CloseHandle(token);
    LPWSTR sid = nullptr;
    if (!valid || !ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER*>(buffer.data())->User.Sid, &sid)) return {};
    std::wstring user(sid);
    LocalFree(sid);
    wchar_t local[MAX_PATH]{};
    if (FAILED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, SHGFP_TYPE_CURRENT, local))) return {};
    std::filesystem::path base = GetDriveTypeW(L"D:\\") == DRIVE_FIXED ? L"D:\\" : local;
    UserCache result;
    result.directory = (base / (L"TreePieCache-" + user + (elevation.TokenIsElevated ? L"-admin" : L""))).wstring();
    result.acl = L"D:P(A;OICI;FA;;;SY)(A;OICI;FA;;;" + (elevation.TokenIsElevated ? L"BA" : user) + L")";
    return result;
}
const UserCache& User()
{
    static const UserCache user = IdentifyUser();
    return user;
}
}

CacheIdentity ResolveCacheIdentity(const std::wstring& path)
{
    CacheIdentity result;
    wchar_t mount[MAX_PATH]{};
    if (!GetVolumePathNameW(path.c_str(), mount, MAX_PATH) || GetDriveTypeW(mount) != DRIVE_FIXED) return result;
    HANDLE handle = CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (handle == INVALID_HANDLE_VALUE) return result;
    std::vector<wchar_t> name(32768);
    DWORD length = GetFinalPathNameByHandleW(handle, name.data(), static_cast<DWORD>(name.size()), VOLUME_NAME_GUID);
    CloseHandle(handle);
    if (!length || length >= name.size()) return result;
    result.volumePath.assign(name.data(), length);
    result.directory = User().directory;
    return result;
}

bool EnsurePrivateCacheDirectory(const std::wstring& path)
{
    const auto& user = User();
    if (path.empty() || path != user.directory) return false;
    PSECURITY_DESCRIPTOR expected = nullptr;
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(user.acl.c_str(), SDDL_REVISION_1, &expected, nullptr))
        return false;
    SECURITY_ATTRIBUTES security{sizeof(security), expected, FALSE};
    bool available = CreateDirectoryW(path.c_str(), &security) || GetLastError() == ERROR_ALREADY_EXISTS;
    DWORD attributes = GetFileAttributesW(path.c_str());
    PACL actualAcl = nullptr, expectedAcl = nullptr;
    PSECURITY_DESCRIPTOR actual = nullptr;
    BOOL present, defaulted;
    bool ok = available && attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) &&
        !(attributes & FILE_ATTRIBUTE_REPARSE_POINT) &&
        GetNamedSecurityInfoW(path.c_str(), SE_FILE_OBJECT, DACL_SECURITY_INFORMATION, nullptr, nullptr,
                              &actualAcl, nullptr, &actual) == ERROR_SUCCESS &&
        GetSecurityDescriptorDacl(expected, &present, &expectedAcl, &defaulted) && actualAcl && expectedAcl &&
        actualAcl->AclSize == expectedAcl->AclSize && !memcmp(actualAcl, expectedAcl, actualAcl->AclSize);
    LocalFree(actual);
    LocalFree(expected);
    return ok;
}
