#pragma once

#include <windows.h>
#include <GL/gl.h>

BOOL SetupOpenGLPixelFormat(HDC deviceContext);
void ResizeOpenGLViewport(GLsizei x, GLsizei y, GLsizei width, GLsizei height, double& projectionWidth,
                          bool reviewing = false);
void InitializeOpenGLView(HDC deviceContext);
void ShutdownOpenGLView();
