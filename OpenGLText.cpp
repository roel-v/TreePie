#include "OpenGLText.h"

#include "Utf8.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>

namespace {
GLuint g_fontBase = 0;

HFONT CreateTreePieFont()
{
    return CreateFontW(-12, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, ANSI_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                       ANTIALIASED_QUALITY, FF_DONTCARE | DEFAULT_PITCH, L"Arial");
}

int MeasureTextWidth(HDC deviceContext, const char* text)
{
    SIZE size = {0, 0};
    HFONT font = CreateTreePieFont();
    HFONT oldfont = static_cast<HFONT>(SelectObject(deviceContext, font));

    const std::wstring wideText = U2W(text);
    GetTextExtentPoint32W(deviceContext, wideText.c_str(), static_cast<int>(wideText.size()), &size);

    SelectObject(deviceContext, oldfont);
    DeleteObject(font);
    return size.cx;
}

GLfloat CenteredRasterX(HDC deviceContext, double projectionWidth, const char* text)
{
    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);
    if (viewport[2] <= 0) {
        return 0.0f;
    }

    const double textWidth = MeasureTextWidth(deviceContext, text) * projectionWidth / viewport[2];
    return static_cast<GLfloat>(-textWidth / 2.0);
}
} // namespace

void BuildTreePieFont(HDC deviceContext)
{
    HFONT font = CreateTreePieFont();
    HFONT oldfont = static_cast<HFONT>(SelectObject(deviceContext, font));

    g_fontBase = glGenLists(96);
    wglUseFontBitmaps(deviceContext, 32, 96, g_fontBase);

    SelectObject(deviceContext, oldfont);
    DeleteObject(font);
}

void KillTreePieFont()
{
    if (g_fontBase != 0) {
        glDeleteLists(g_fontBase, 96);
        g_fontBase = 0;
    }
}

void glPrint(const char* fmt, ...)
{
    char text[256];
    va_list ap;

    if (fmt == NULL || g_fontBase == 0) {
        return;
    }

    va_start(ap, fmt);
    vsnprintf(text, sizeof(text), fmt, ap);
    va_end(ap);

    glPushAttrib(GL_LIST_BIT);
    glListBase(g_fontBase - 32);
    glCallLists(static_cast<GLsizei>(strlen(text)), GL_UNSIGNED_BYTE, text);
    glPopAttrib();
}

void glPrintCentered(HDC deviceContext, double projectionWidth, float y, const char* text)
{
    glRasterPos2f(CenteredRasterX(deviceContext, projectionWidth, text), y);
    glPrint("%s", text);
}
