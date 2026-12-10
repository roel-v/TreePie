#include "SnapshotStore.h"
#include "Utf8.h"
#include <sqlite3.h>
#include <algorithm>
#include <cwctype>
#include <filesystem>
#include <stdexcept>

namespace {
void Check(int rc)
{
    if (rc != SQLITE_OK) {
        throw std::runtime_error(sqlite3_errstr(rc));
    }
}
struct Connection {
    sqlite3* db = nullptr;
    explicit Connection(const std::wstring& dir, int flags = SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE)
    {
        auto filename = WideToUtf8(dir + L"\\snapshots-v1.sqlite");
        int rc = sqlite3_open_v2(filename.c_str(), &db, flags, nullptr);
        if (rc != SQLITE_OK) {
            sqlite3_close(db);
            Check(rc);
        }
        sqlite3_busy_timeout(db, 200);
    }
    ~Connection()
    {
        sqlite3_close(db);
    }
    void Exec(const char* sql)
    {
        Check(sqlite3_exec(db, sql, nullptr, nullptr, nullptr));
    }
};
struct Query {
    sqlite3_stmt* stmt = nullptr;
    Query(Connection& c, const char* sql)
    {
        Check(sqlite3_prepare_v2(c.db, sql, -1, &stmt, nullptr));
    }
    ~Query()
    {
        sqlite3_finalize(stmt);
    }
    void Bind(int n, INT64 v)
    {
        Check(sqlite3_bind_int64(stmt, n, v));
    }
    void Bind(int n, const std::wstring& s)
    {
        Check(sqlite3_bind_text16(stmt, n, s.c_str(), static_cast<int>(s.size() * sizeof(wchar_t)), SQLITE_TRANSIENT));
    }
    bool Next()
    {
        int rc = sqlite3_step(stmt);
        if (rc == SQLITE_ROW) {
            return true;
        }
        if (rc != SQLITE_DONE) {
            Check(rc);
        }
        return false;
    }
    INT64 Num(int col) const
    {
        return sqlite3_column_int64(stmt, col);
    }
    std::wstring Text(int col) const
    {
        auto p = static_cast<const wchar_t*>(sqlite3_column_text16(stmt, col));
        return p ? std::wstring(p, sqlite3_column_bytes16(stmt, col) / sizeof(wchar_t)) : std::wstring();
    }
    void Reset()
    {
        Check(sqlite3_reset(stmt));
    }
};
INT64 Scalar(Connection& c, const char* sql)
{
    Query q(c, sql);
    if (!q.Next()) {
        throw std::runtime_error("Missing snapshot metadata");
    }
    return q.Num(0);
}
std::wstring Key(std::wstring path)
{
    while (!path.empty() && path.back() == L'\\') {
        path.pop_back();
    }
    std::transform(path.begin(), path.end(), path.begin(),
                   [](wchar_t ch) { return static_cast<wchar_t>(std::towlower(ch)); });
    return path;
}
void Append(const DirectoryNode& node, int parent, std::vector<SnapshotRow>& rows)
{
    int id = static_cast<int>(rows.size());
    rows.push_back({parent, id, node.Name(), node.Size()});
    for (size_t i = 0; i < node.ChildCount(); ++i) {
        Append(*node.ChildAt(i), id, rows);
    }
    rows[id].last = static_cast<int>(rows.size() - 1);
}
} // namespace
SnapshotStore::SnapshotStore(std::wstring dir, INT64 budget, INT64 reserve)
    : directory_(std::move(dir)), budget_(budget), reserve_(reserve)
{
}

std::vector<SnapshotRow> SnapshotStore::Flatten(const DirectoryNode& root)
{
    std::vector<SnapshotRow> rows;
    Append(root, -1, rows);
    return rows;
}

INT64 SnapshotStore::BeginScan() const
try {
    Connection c(directory_);
    if (!Scalar(c, "PRAGMA user_version")) {
        c.Exec("PRAGMA auto_vacuum=FULL; BEGIN IMMEDIATE;"
               "CREATE TABLE IF NOT EXISTS counter(n INTEGER NOT NULL);"
               "INSERT INTO counter SELECT 0 WHERE NOT EXISTS(SELECT 1 FROM counter);"
               "CREATE TABLE IF NOT EXISTS captures(id INTEGER PRIMARY KEY,root TEXT UNIQUE,at INTEGER,used "
               "INTEGER,cost INTEGER);"
               "CREATE TABLE IF NOT EXISTS nodes(s INTEGER,i INTEGER,p INTEGER,last INTEGER,name TEXT,k TEXT,b INTEGER,"
               "PRIMARY KEY(s,i),FOREIGN KEY(s) REFERENCES captures(id) ON DELETE CASCADE) WITHOUT ROWID;"
               "CREATE INDEX IF NOT EXISTS children ON nodes(s,p,k); PRAGMA user_version=1; COMMIT;");
    }
    if (Scalar(c, "PRAGMA user_version") != 1) {
        return 0;
    }
    c.Exec("BEGIN IMMEDIATE; UPDATE counter SET n=n+1;");
    const auto token = Scalar(c, "SELECT n FROM counter");
    c.Exec("COMMIT");
    return token;
} catch (const std::exception&) {
    return 0;
}

SavedTree SnapshotStore::Load(const std::wstring& path, const std::wstring& display,
                              const std::atomic_bool& cancel) const
try {
    // Opening an existing file read/write lets SQLite recover an interrupted writer.
    // SQLite falls back to read-only access if the OS denies writes.
    Connection c(directory_, SQLITE_OPEN_READWRITE);
    if (Scalar(c, "PRAGMA user_version") != 1) {
        return {};
    }
    c.Exec("BEGIN");
    const auto key = Key(path);
    Query captures(c, "SELECT id,root,at FROM captures ORDER BY id DESC");
    while (captures.Next() && !cancel.load()) {
        auto base = captures.Text(1);
        if (base != key &&
            !(key.size() > base.size() && key.compare(0, base.size(), base) == 0 && key[base.size()] == L'\\')) {
            continue;
        }
        const auto token = captures.Num(0);
        INT64 first = 0;
        Query child(c, "SELECT i FROM nodes WHERE s=? AND p=? AND k=?");
        for (size_t pos = base.size(); pos < key.size();) {
            size_t end = key.find(L'\\', pos + 1);
            child.Bind(1, token);
            child.Bind(2, first);
            child.Bind(3, key.substr(pos + 1, end - pos - 1));
            if (!child.Next()) {
                return {};
            }
            first = child.Num(0);
            child.Reset();
            pos = end;
        }
        Query rows(c, "SELECT i,p,name,b FROM nodes WHERE s=?1 AND i BETWEEN ?2 AND "
                      "(SELECT last FROM nodes WHERE s=?1 AND i=?2) ORDER BY i");
        rows.Bind(1, token);
        rows.Bind(2, first);
        SavedTree tree;
        std::vector<DirectoryNode*> parents;
        while (rows.Next()) {
            if (cancel.load() || rows.Num(0) != first + static_cast<INT64>(parents.size()) || rows.Num(3) < 0) {
                return {};
            }
            DirectoryNode* node;
            if (parents.empty()) {
                tree.root = std::make_unique<DirectoryNode>();
                node = tree.root.get();
                node->SetName(display);
            } else {
                auto p = rows.Num(1) - first;
                auto name = rows.Text(2);
                if (p < 0 || static_cast<size_t>(p) >= parents.size() || name.empty() || name == L"." ||
                    name == L".." || name.find_first_of(L"\\/:") != std::wstring::npos ||
                    name.find(L'\0') != std::wstring::npos) {
                    return {};
                }
                node = parents[static_cast<size_t>(p)]->AddChild();
                node->SetName(name);
            }
            node->SetSize(rows.Num(3));
            parents.push_back(node);
        }
        tree.captureTime = captures.Num(2);
        tree.token = token;
        return tree;
    }
    return {};
} catch (const std::exception&) {
    return {};
}

void SnapshotStore::Touch(INT64 token) const
try {
    Connection c(directory_);
    c.Exec("BEGIN IMMEDIATE; UPDATE counter SET n=n+1");
    Query q(c, "UPDATE captures SET used=(SELECT n FROM counter) WHERE id=?");
    q.Bind(1, token);
    q.Next();
    c.Exec("COMMIT");
} catch (const std::exception&) {
}

bool SnapshotStore::Save(const std::wstring& path, INT64 token, INT64 at, const std::vector<SnapshotRow>& rows) const
try {
    if (!token || rows.empty()) {
        return false;
    }
    INT64 cost = 0;
    for (const auto& row : rows) {
        cost += 96 + 4 * static_cast<INT64>(row.name.size());
    }
    if (cost > budget_) {
        return false;
    }
    Connection c(directory_);
    const auto pagesize = Scalar(c, "PRAGMA page_size");
    c.Exec(("PRAGMA max_page_count=" + std::to_string((std::max)(1LL, budget_ / pagesize))).c_str());
    c.Exec("PRAGMA foreign_keys=ON");
    const auto key = Key(path);
    while (std::filesystem::space(directory_).available < static_cast<uintmax_t>(reserve_ + cost * 2)) {
        c.Exec("BEGIN IMMEDIATE");
        Query victim(c,
                     "DELETE FROM captures WHERE id=(SELECT id FROM captures WHERE root<>? ORDER BY used,id LIMIT 1)");
        victim.Bind(1, key);
        victim.Next();
        if (!sqlite3_changes(c.db)) {
            return false;
        }
        c.Exec("COMMIT");
    }
    c.Exec("BEGIN IMMEDIATE");
    Query newer(c, "SELECT 1 FROM captures WHERE root=? AND id>=?");
    newer.Bind(1, key);
    newer.Bind(2, token);
    if (newer.Next()) {
        return false;
    }
    Query drop(c, "DELETE FROM captures WHERE root=?");
    drop.Bind(1, key);
    drop.Next();
    auto remaining = Scalar(c, "SELECT coalesce(sum(cost),0) FROM captures");
    while (remaining + cost > budget_) {
        Query oldest(c, "SELECT id,cost FROM captures ORDER BY used,id LIMIT 1");
        if (!oldest.Next()) {
            return false;
        }
        Query erase(c, "DELETE FROM captures WHERE id=?");
        erase.Bind(1, oldest.Num(0));
        erase.Next();
        remaining -= oldest.Num(1);
    }
    c.Exec("UPDATE counter SET n=n+1");
    Query meta(c, "INSERT INTO captures VALUES(?,?,?,(SELECT n FROM counter),?)");
    meta.Bind(1, token);
    meta.Bind(2, key);
    meta.Bind(3, at);
    meta.Bind(4, cost);
    meta.Next();
    Query insert(c, "INSERT INTO nodes VALUES(?,?,?,?,?,?,?)");
    for (size_t i = 0; i < rows.size(); ++i) {
        const auto& row = rows[i];
        insert.Bind(1, token);
        insert.Bind(2, i);
        insert.Bind(3, row.parent);
        insert.Bind(4, row.last);
        insert.Bind(5, row.name);
        insert.Bind(6, Key(row.name));
        insert.Bind(7, row.bytes);
        insert.Next();
        insert.Reset();
    }
    c.Exec("COMMIT");
    return true;
} catch (const std::exception&) {
    return false;
}
