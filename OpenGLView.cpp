#include "ChartMetrics.h"
#include "OpenGLView.h"

#include "OpenGLText.h"

#include <GL/glu.h>

BOOL SetupOpenGLPixelFormat(HDC deviceContext)
{
    PIXELFORMATDESCRIPTOR pixelFormatDescriptor = {};
    pixelFormatDescriptor.nSize = sizeof(PIXELFORMATDESCRIPTOR);
    pixelFormatDescriptor.nVersion = 1;
    pixelFormatDescriptor.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pixelFormatDescriptor.dwLayerMask = PFD_MAIN_PLANE;
    pixelFormatDescriptor.iPixelType = PFD_TYPE_RGBA;
    pixelFormatDescriptor.cColorBits = 32;
    pixelFormatDescriptor.cDepthBits = 16;
    pixelFormatDescriptor.cAccumBits = 0;
    pixelFormatDescriptor.cStencilBits = 0;

    const int pixelFormat = ChoosePixelFormat(deviceContext, &pixelFormatDescriptor);
    if (pixelFormat == 0) {
        MessageBoxW(NULL, L"ChoosePixelFormat failed", L"Error", MB_OK);
        return FALSE;
    }

    if (SetPixelFormat(deviceContext, pixelFormat, &pixelFormatDescriptor) == FALSE) {
        MessageBoxW(NULL, L"SetPixelFormat failed", L"Error", MB_OK);
        return FALSE;
    }

    return TRUE;
}

void ResizeOpenGLViewport(GLsizei x, GLsizei y, GLsizei width, GLsizei height, double& projectionWidth, bool reviewing)
{
    glViewport(x, y, width, height);
    if (!width || !height) return;
    const double scale = ChartMetrics::PixelsPerUnit(width, height, reviewing);
    projectionWidth = width / scale;
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluOrtho2D(-projectionWidth / 2, projectionWidth / 2, -height / (2 * scale), height / (2 * scale));
    glMatrixMode(GL_MODELVIEW);
}

void InitializeOpenGLView(HDC deviceContext)
{
    glClearColor(.9f, .9f, .9f, 1.f);
    glClearDepth(1.0);
    glEnable(GL_DEPTH_TEST);
    TreePieUI::Initialize();
}

void ShutdownOpenGLView()
{
    TreePieUI::Shutdown();
}
