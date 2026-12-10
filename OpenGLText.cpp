#include "OpenGLText.h"
#include <GL/gl.h>
#include <algorithm>

namespace TreePieUI {
using namespace Gdiplus;
static ULONG_PTR token;

void Initialize()
{
    GdiplusStartupInput input;
    GdiplusStartup(&token, &input, nullptr);
}

void Shutdown()
{
    if (token) {
        GdiplusShutdown(token);
    }
    token = 0;
}

void Label(Graphics& graphics, const std::wstring& text, RectF bounds, float pixels, Color color,
           StringAlignment alignment, bool semibold)
{
    if (bounds.Width <= 0 || bounds.Height <= 0 || text.empty()) {
        return;
    }
    Font font(semibold ? L"Segoe UI Semibold" : L"Segoe UI", pixels, FontStyleRegular, UnitPixel);
    SolidBrush brush(color);
    StringFormat format;
    format.SetAlignment(alignment);
    format.SetLineAlignment(StringAlignmentCenter);
    format.SetFormatFlags(StringFormatFlagsNoWrap);
    format.SetTrimming(StringTrimmingEllipsisCharacter);
    graphics.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    graphics.DrawString(text.c_str(), static_cast<INT>(text.size()), &font, bounds, &format, &brush);
}

// Blend the premultiplied GDI+ surface into the existing double-buffered GL frame.
void Composite(Bitmap& bitmap, int left, int top, int width, int height)
{
    Rect rect(0, 0, bitmap.GetWidth(), bitmap.GetHeight());
    BitmapData data{};
    if (bitmap.LockBits(&rect, ImageLockModeRead | ImageLockModeWrite, PixelFormat32bppPARGB, &data) != Ok) {
        return;
    }
    for (int y = 0; y < rect.Height; ++y) {
        auto row = static_cast<BYTE*>(data.Scan0) + y * data.Stride;
        for (int x = 0; x < rect.Width; ++x) {
            std::swap(row[4 * x], row[4 * x + 2]);
        }
    }
    glPushAttrib(GL_ENABLE_BIT | GL_PIXEL_MODE_BIT | GL_COLOR_BUFFER_BIT | GL_CURRENT_BIT);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, width, height, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glRasterPos2i(left, top);
    glPixelZoom(1, -1);
    glDrawPixels(rect.Width, rect.Height, GL_RGBA, GL_UNSIGNED_BYTE, data.Scan0);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopAttrib();
    bitmap.UnlockBits(&data);
}
} // namespace TreePieUI
