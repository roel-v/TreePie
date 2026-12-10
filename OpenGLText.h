#pragma once

#include <windows.h>
#include <GL/gl.h>

void BuildTreePieFont(HDC deviceContext);
void KillTreePieFont();
void glPrint(const char* fmt, ...);
void glPrintCentered(HDC deviceContext, double projectionWidth, float y, const char* text);
