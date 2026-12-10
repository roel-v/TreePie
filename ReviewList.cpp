#include "ReviewList.h"
#include "DirectoryModel.h"
#include "PathUtils.h"
#include "Utf8.h"

#include <algorithm>
#include <iterator>

void ReviewList::Toggle(const std::wstring& path)
{
    const auto display = NormalizeRootPath(path);
    if (display.empty()) return;
    const auto key = DirectoryIndexKey(display);
    const Row* closest = nullptr;
    for (const auto& row : rows_) {
        if (DirectoryModel::IsSameOrDescendantPath(key, row.key) &&
            (!closest || row.key.size() > closest->key.size())) {
            closest = &row;
        }
    }

    const bool remove = closest && closest->key == key;
    const bool include = !closest || !closest->included;
    const std::wstring owner = include ? L"" : closest->key;
    rows_.erase(std::remove_if(rows_.begin(), rows_.end(), [&](const Row& row) {
        return DirectoryModel::IsSameOrDescendantPath(row.key, key);
    }), rows_.end());
    if (remove) return;

    auto position = rows_.end();
    if (!include) {
        auto parent = std::find_if(rows_.begin(), rows_.end(), [&](const Row& row) { return row.key == owner; });
        position = std::find_if(std::next(parent), rows_.end(), [](const Row& row) { return row.included; });
    }
    rows_.insert(position, {display, key, WideToUtf8(display), include});
}

std::wstring ReviewList::ClipboardText() const
{
    std::wstring text;
    bool firstException = true;
    for (const auto& row : rows_) {
        if (row.included) {
            if (!text.empty()) text += L"\r\n";
            firstException = true;
        } else {
            text += firstException ? L" except " : L", ";
            firstException = false;
        }
        text += row.path;
    }
    return text;
}
