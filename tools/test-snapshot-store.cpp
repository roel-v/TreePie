#include "../SnapshotStore.h"
#include "../SnapshotWriter.h"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <sqlite3.h>
#include <thread>

int wmain(int argc, wchar_t** argv)
{
    if (argc == 3) {
        sqlite3* db = nullptr;
        assert(sqlite3_open16(argv[2], &db) == SQLITE_OK);
        assert(sqlite3_exec(db, "PRAGMA cache_size=2; BEGIN IMMEDIATE; DELETE FROM nodes; DELETE FROM captures;",
                            nullptr, nullptr, nullptr) == SQLITE_OK);
        TerminateProcess(GetCurrentProcess(), 37);
    }
    assert(argc == 2);
    const std::filesystem::path dir(argv[1]);
    assert(std::filesystem::create_directory(dir));
    SnapshotStore store(dir.wstring());
    std::atomic_bool canceled{false};
    DirectoryNode root;
    root.SetName(L"D:\\");
    auto* branch = root.AddChild();
    branch->SetName(L"\u65e5");
    branch->SetSize(1LL << 34);
    root.SetSize(branch->Size());
    const auto rows = SnapshotStore::Flatten(root);
    const auto old = store.BeginScan(), fresh = store.BeginScan();
    assert(fresh > old && old > 0);
    assert(store.Save(L"vol", fresh, 100, rows));
    assert(!store.Save(L"vol", old, 200, rows));
    auto hit = store.Load(L"vol\\\u65e5", L"D:\\\u65e5", canceled);
    assert(hit.root && hit.root->Size() == (1LL << 34) && hit.captureTime == 100);
    assert(!store.Load(L"volume", L"", canceled).root);
    store.Touch(hit.token);
    auto next = store.BeginScan();
    auto empty = std::vector<SnapshotRow>{{-1, 0, L"root", 0}};
    assert(store.Save(L"vol\\\u65e5", next, 300, empty));
    assert(store.Load(L"vol\\\u65e5", L"path", canceled).root->Size() == 0);
    assert(store.Save(L"vol", store.BeginScan(), 400, empty));
    assert(!store.Load(L"vol\\\u65e5", L"path", canceled).root);
    canceled = true;
    assert(!store.Load(L"vol", L"path", canceled).root);
    canceled = false;
    const auto db = dir / L"snapshots-v1.sqlite";
    std::filesystem::remove(db);
    SnapshotStore limited(dir.wstring(), 128 * 1024, 0);
    std::vector<SnapshotRow> batch = empty;
    for (int i = 1; i <= 360; ++i) {
        batch.push_back({0, i, L"child" + std::to_wstring(i), 10});
    }
    batch[0].last = 360;
    auto first = limited.BeginScan();
    assert(limited.Save(L"a", first, 1, batch));
    assert(limited.Save(L"b", limited.BeginScan(), 2, batch));
    limited.Touch(first);
    assert(limited.Save(L"c", limited.BeginScan(), 3, batch));
    assert(limited.Load(L"a", L"a", canceled).root && !limited.Load(L"b", L"b", canceled).root);
    std::wstring command = L"\"" + std::wstring(argv[0]) + L"\" --interrupt \"" + db.wstring() + L"\"";
    STARTUPINFOW startup{sizeof(startup)};
    PROCESS_INFORMATION process{};
    assert(CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr,
                          &startup, &process));
    assert(WaitForSingleObject(process.hProcess, 10000) == WAIT_OBJECT_0);
    DWORD code = 0;
    assert(GetExitCodeProcess(process.hProcess, &code) && code == 37);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    assert(limited.Load(L"a", L"a", canceled).root);
    auto earlier = limited.BeginScan(), later = limited.BeginScan();
    std::thread concurrent([&] { limited.Save(L"race", earlier, 7, empty); });
    assert(limited.Save(L"race", later, 8, empty));
    concurrent.join();
    assert(limited.Load(L"race", L"race", canceled).token == later);
    // Queue an older delivery after a newer one. Draining on close must preserve the newer
    // capture, an unrelated root, and retirement work even if a pending save is skipped.
    const auto olderQueued = limited.BeginScan(), newerQueued = limited.BeginScan(), separate = limited.BeginScan();
    {
        sqlite3* blocker = nullptr;
        assert(sqlite3_open16(db.c_str(), &blocker) == SQLITE_OK);
        assert(sqlite3_exec(blocker, "BEGIN IMMEDIATE", nullptr, nullptr, nullptr) == SQLITE_OK);
        SnapshotWriter writer;
        CacheIdentity primary{dir.wstring(), L"queue-a"};
        CacheIdentity secondary{dir.wstring(), L"queue-b"};
        writer.Save({primary, newerQueued, 12, empty});
        writer.Retire({std::make_unique<DirectoryNode>(), {}});
        writer.Touch({dir.wstring(), later, 8});
        writer.Save({secondary, separate, 13, empty});
        writer.Save({primary, olderQueued, 11, empty});
        assert(sqlite3_exec(blocker, "ROLLBACK", nullptr, nullptr, nullptr) == SQLITE_OK);
        assert(sqlite3_close(blocker) == SQLITE_OK);
    }
    assert(limited.Load(L"queue-a", L"a", canceled).token == newerQueued);
    assert(limited.Load(L"queue-b", L"b", canceled).token == separate);
    assert(SetFileAttributesW(db.c_str(), FILE_ATTRIBUTE_READONLY));
    assert(limited.BeginScan() == 0);
    assert(limited.Load(L"race", L"race", canceled).root);
    assert(SetFileAttributesW(db.c_str(), FILE_ATTRIBUTE_NORMAL));
    std::ofstream(db, std::ios::trunc) << "corrupt";
    assert(limited.BeginScan() == 0 && !limited.Load(L"a", L"a", canceled).root);
    std::filesystem::remove(db);
    std::filesystem::remove(dir);
}
