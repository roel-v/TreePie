#include "../DirectoryNode.h"
#include "../DirectoryScanner.h"
#include "../CacheIdentity.h"
#include <cassert>
#include <filesystem>
#include <fstream>

int wmain(int argc, wchar_t** argv)
{
    assert(argc == 2);
    const std::filesystem::path folder(argv[1]);
    assert(std::filesystem::create_directory(folder));
    DirectoryNode root;
    DirectoryScanner scanner;
    ScanOutcome outcome;
    const auto path = folder.wstring() + L"\\";
    auto scan = [&](const std::atomic_bool* cancel = nullptr) {
        return scanner.Scan(root, path, path, cancel, nullptr, &outcome);
    };
    assert(scan() == 0 && outcome == ScanOutcome::Complete);
    const auto identity = ResolveCacheIdentity(path);
    assert(identity.Eligible());
    const auto systemDrive = ResolveCacheIdentity(L"C:\\");
    if (systemDrive.Eligible()) {
        assert(identity.volumePath.substr(0, identity.volumePath.find(L'}')) !=
               systemDrive.volumePath.substr(0, systemDrive.volumePath.find(L'}')));
    }
    for (wchar_t drive = L'A'; drive <= L'Z'; ++drive) {
        wchar_t driveRoot[]{drive, L':', L'\\', 0};
        auto type = GetDriveTypeW(driveRoot);
        if (type == DRIVE_REMOVABLE || type == DRIVE_REMOTE) {
            assert(!ResolveCacheIdentity(driveRoot).Eligible());
        }
    }
    std::ofstream(folder / "payload.bin") << "12345";
    assert(scan() == 5 && outcome == ScanOutcome::Complete);
    HANDLE exclusive = CreateFileW(folder.c_str(), FILE_LIST_DIRECTORY, 0, nullptr, OPEN_EXISTING,
                                   FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    assert(exclusive != INVALID_HANDLE_VALUE);
    assert(scan() == 0 && outcome == ScanOutcome::Failed);
    CloseHandle(exclusive);
    std::atomic_bool cancel{true};
    assert(scan(&cancel) == 0 && outcome == ScanOutcome::Canceled);
    std::filesystem::remove(folder / "payload.bin");
    std::filesystem::remove(folder);
    assert(scan() == 0 && outcome == ScanOutcome::Missing);
}
