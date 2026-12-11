#pragma once
#include "CacheIdentity.h"
#include "DirectoryNode.h"
#include <atomic>
#include <vector>

struct SnapshotRow {
    int parent;
    int last;
    std::wstring name;
    INT64 bytes;
};
struct SnapshotCapture {
    CacheIdentity identity;
    INT64 token;
    INT64 captureTime;
    std::vector<SnapshotRow> rows;
};

struct SnapshotAccess {
    std::wstring directory;
    INT64 token;
    INT64 captureTime;
};

struct SavedTree {
    std::unique_ptr<DirectoryNode> root;
    INT64 captureTime = 0;
    INT64 token = 0;
};
class SnapshotStore {
public:
    explicit SnapshotStore(std::wstring directory, INT64 budget = 512LL << 20, INT64 reserve = 1LL << 30);
    INT64 BeginScan() const;
    SavedTree Load(const std::wstring& key, const std::wstring& displayRoot, const std::atomic_bool& canceled) const;
    void Touch(INT64 token) const;
    bool Save(const std::wstring& key, INT64 token, INT64 captureTime, const std::vector<SnapshotRow>& rows) const;
    static std::vector<SnapshotRow> Flatten(const DirectoryNode& root);

private:
    std::wstring directory_;
    INT64 budget_, reserve_;
};
