#pragma once

#include <windows.h>
#include "ReviewList.h"

class ReviewPanel {
public:
    ReviewList list;
    void TogglePath(const std::wstring& path);
    void Initialize(HWND window);
    void Shutdown();
    bool HandleInput(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    const ReviewList::Row* Frame(int width, int height);
    void Paint();

private:
    HWND window_ = nullptr;
    RECT bounds_{};
    bool copyFailed_ = false;
    bool dragging_ = false;
    bool pointerInside_ = false;
    bool loadedCjkFont_ = false;
    std::wstring menuPath_;
};
