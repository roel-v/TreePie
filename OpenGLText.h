#pragma once

#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <string>

namespace TreePieUI {
inline const Gdiplus::Color canvas(247, 248, 249), ink(19, 47, 45), secondary(73, 92, 92);
void Initialize();
void Shutdown();
void DrawLogo(Gdiplus::Graphics& graphics, float x, float y, float size);
void Label(Gdiplus::Graphics& graphics, const std::wstring& text, Gdiplus::RectF bounds, float pixels,
           Gdiplus::Color color, Gdiplus::StringAlignment alignment, bool semibold = false);
void Composite(Gdiplus::Bitmap& bitmap, int left, int top, int width, int height);
} // namespace TreePieUI
