#include "OpenGLRadialRenderer.h"

#include "DirectoryNode.h"
#include "OpenGLText.h"
#include "Utf8.h"

#include <windows.h>
#include <GL/gl.h>
#include <GL/glu.h>
#include <time.h>

namespace {
const int kPaletteLength = 28;
int currentColor[3];
const int palette[] = {229, 236, 255, 255, 229, 249, 229, 249, 255, 168, 191, 255, 107, 147, 255, 255, 229,
                       236, 229, 255, 248, 255, 216, 107, 255, 232, 168, 255, 235, 229, 229, 255, 235, 236,
                       255, 229, 249, 255, 229, 255, 248, 229, 229, 236, 255, 255, 229, 249, 229, 249, 255,
                       168, 191, 255, 107, 147, 255, 255, 229, 236, 229, 255, 248, 255, 216, 111, 255, 232,
                       158, 255, 235, 221, 229, 255, 234, 236, 255, 220, 249, 255, 229, 255, 248, 228};

void GetColor(const DirectoryNode& node, bool lit, int& r, int& g, int& b)
{
    r = 250;
    g = 250;
    b = 250;

    int pos = static_cast<int>(node.StartAngle() / 360.0 * kPaletteLength);
    if (pos < 0) {
        pos = 0;
    }
    if (pos >= kPaletteLength) {
        pos = kPaletteLength - 1;
    }

    if (node.Step() == 2) {
        r = static_cast<int>(palette[pos * 3] * 0.9);
        g = static_cast<int>(palette[pos * 3 + 1] * 0.9);
        b = static_cast<int>(palette[pos * 3 + 2] * 0.9);
        currentColor[0] = static_cast<int>(r * 1.01);
        currentColor[1] = static_cast<int>(g * 1.01);
        currentColor[2] = static_cast<int>(b * 1.01);
    } else if (node.Step() > 2) {
        r = currentColor[0];
        g = currentColor[1];
        b = currentColor[2];
    }

    if (lit) {
        r = 10;
        g = 248;
        b = 10;
    }
}

int DirtyTintComponent(int component, int gray, int componentWeight, int grayWeight, int whiteWeight)
{
    return (component * componentWeight + gray * grayWeight + 255 * whiteWeight) /
           (componentWeight + grayWeight + whiteWeight);
}

void ApplyDirtyTint(const DirectoryNode& node, int& r, int& g, int& b)
{
    if (!node.IsDirectDirty() && !node.IsAggregateDirty()) {
        return;
    }

    const int gray = (r + g + b) / 3;
    if (node.IsDirectDirty()) {
        r = DirtyTintComponent(r, gray, 1, 2, 3);
        g = DirtyTintComponent(g, gray, 1, 2, 3);
        b = DirtyTintComponent(b, gray, 1, 2, 3);
    } else {
        r = DirtyTintComponent(r, gray, 4, 1, 1);
        g = DirtyTintComponent(g, gray, 4, 1, 1);
        b = DirtyTintComponent(b, gray, 4, 1, 1);
    }
}
} // namespace

OpenGLRadialRenderer::OpenGLRadialRenderer()
    : window_(0)
{
}

void OpenGLRadialRenderer::SetWindow(HWND window)
{
    window_ = window;
}

void OpenGLRadialRenderer::StatusMessage(DirectoryNode& node, const char* message, const char* centerMessage)
{
    if (!window_) {
        return;
    }

    glColor3ub(155, 67, 120);

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();

    RECT rect;
    GetClientRect(window_, &rect);
    glOrtho(rect.left, rect.right, rect.top, rect.bottom, -1, 1);

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    glRasterPos2f(5.0f, rect.bottom - 20.0f);
    if (node.Size() > 1073741824) {
        glPrint("%lld GB  ", static_cast<long long>(node.Size() / 1073741824));
    } else {
        glPrint("%lld MB  ", static_cast<long long>(node.Size() / 1048576));
    }
    glPrint("(%lld KB  )", static_cast<long long>(node.Size() / 1024));

    glRasterPos2f(rect.right / 2.0f, rect.bottom - 20.0f);
    glPrint("%s", message);

    glColor3ub(55, 67, 120);

    glRasterPos2f(5.0f, rect.bottom - 40.0f);

    glPrint("directory :");
    const std::string nodeName = W2U(node.FullPath());
    glPrint("%s", nodeName.c_str());

    glRasterPos2f(10, 20);
    glPrint("rightclick explore | doubleclick expand | F5 full rescan");

    glColor3ub(55, 67, 125);
    glTranslated(0.0, 0.0, 1.0);
    glRasterPos2f(rect.right / 2.0f - 5.0f, rect.bottom / 2.0f - 5.0f);
    glPrint("%s", centerMessage);

    glPopMatrix();

    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
}

void OpenGLRadialRenderer::DrawSector(DirectoryNode& node, double startAngle, double sweepAngle, double startRadius,
                                      double radius, bool lit)
{
    GLUquadricObj* quadObj = gluNewQuadric();
    if (!quadObj) {
        return;
    }

    glPushMatrix();
    GLint slices = static_cast<GLint>(sweepAngle / 3.0);
    slices = (slices > 1 ? slices : 2);

    int r;
    int g;
    int b;
    GetColor(node, lit, r, g, b);
    if (!lit) {
        ApplyDirtyTint(node, r, g, b);
    }

    gluQuadricDrawStyle(quadObj, GLU_SILHOUETTE);
    int redComponent = static_cast<int>(10 - (time(0) - node.ActivityTime()));
    if (redComponent <= 0) {
        redComponent = 0;
    } else {
        redComponent = redComponent * 5;
    }

    if (lit) {
        glColor3ub(180, 180, 180);
    } else {
        glColor3d(r * 0.55, r * 0.55, r * 0.55);
    }

    gluPartialDisk(quadObj, startRadius, radius, slices, 1, startAngle, sweepAngle);

    if (lit) {
        glColor3ub(static_cast<GLubyte>(148 + redComponent), 169, 201);
    } else {
        glColor3ub(255, static_cast<GLubyte>(255 - redComponent), static_cast<GLubyte>(255 - redComponent));
    }

    gluQuadricDrawStyle(quadObj, GLU_FILL);
    gluQuadricNormals(quadObj, GLU_NONE);

    glColor3ub(static_cast<GLubyte>(r), static_cast<GLubyte>(g - redComponent), static_cast<GLubyte>(b - redComponent));

    gluPartialDisk(quadObj, startRadius, radius, slices, 1, startAngle, sweepAngle);

    glPopMatrix();
    gluDeleteQuadric(quadObj);
}

double OpenGLRadialRenderer::Repaint(DirectoryNode& node, bool lit)
{
    glPushMatrix();
    const double paintedAngle = RadialLayout::Repaint(node, *this, lit);
    glPopMatrix();
    return paintedAngle;
}
