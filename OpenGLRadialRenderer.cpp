#include "OpenGLRadialRenderer.h"

#include "DirectoryNode.h"
#include "OpenGLText.h"
#include "Utf8.h"

#include <windows.h>
#include <GL/gl.h>
#include <GL/glu.h>
#include <time.h>
#include <algorithm>
#include <cmath>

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

void OpenGLRadialRenderer::DrawSector(const RadialLayout::Sector& sector, bool lit)
{
    const DirectoryNode& node = *sector.node;
    const double startAngle = sector.startAngle;
    const double sweepAngle = sector.sweepAngle;
    const double startRadius = sector.innerRadius;
    const double radius = sector.outerRadius;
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

void OpenGLRadialRenderer::Release()
{
    glDeleteTextures(2, images_);
    images_[0] = images_[1] = 0;
    viewportWidth_ = 0;
    root_ = nullptr;
}

void OpenGLRadialRenderer::Prepare(DirectoryNode& root)
{
    if (root_ == &root) {
        return;
    }
    layout_.Build(root);
    root_ = &root;
    viewportWidth_ = 0;
}

void OpenGLRadialRenderer::CacheImages()
{
    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);
    viewportWidth_ = viewport[2];
    viewportHeight_ = viewport[3];
    glDeleteTextures(2, images_);
    images_[0] = images_[1] = 0;
    GLint limit = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &limit);
    if (!viewportWidth_ || !viewportHeight_ || viewportWidth_ > limit || viewportHeight_ > limit) {
        return;
    }

    // Power-of-two storage also works on the Windows OpenGL 1.1 implementation.
    textureWidth_ = textureHeight_ = 1;
    while (textureWidth_ < viewportWidth_) {
        textureWidth_ *= 2;
    }
    while (textureHeight_ < viewportHeight_) {
        textureHeight_ *= 2;
    }
    glGenTextures(2, images_);
    for (int lit = 0; lit < 2; ++lit) {
        glBindTexture(GL_TEXTURE_2D, images_[lit]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, textureWidth_, textureHeight_, 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
        GLint width = 0;
        glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &width);
        if (width != textureWidth_) {
            glDeleteTextures(2, images_);
            images_[0] = images_[1] = 0;
            break;
        }
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        for (const auto& sector : layout_.Sectors()) {
            DrawSector(sector, lit != 0);
        }
        glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, viewportWidth_, viewportHeight_);
    }
    glBindTexture(GL_TEXTURE_2D, 0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void OpenGLRadialRenderer::DrawImage(GLuint texture, const RadialLayout::Sector* selection) const
{
    const double pixelsPerUnit = (std::min)(viewportWidth_, viewportHeight_) / 6.0;
    auto vertex = [&](double x, double y) {
        glTexCoord2d((viewportWidth_ * 0.5 + x * pixelsPerUnit) / textureWidth_,
                     (viewportHeight_ * 0.5 + y * pixelsPerUnit) / textureHeight_);
        glVertex2d(x, y);
    };
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, texture);
    glColor3ub(255, 255, 255);
    if (!selection || selection->innerRadius == 0) {
        const double right = viewportWidth_ * 0.5 / pixelsPerUnit;
        const double top = viewportHeight_ * 0.5 / pixelsPerUnit;
        glBegin(GL_QUADS);
        vertex(-right, -top);
        vertex(right, -top);
        vertex(right, top);
        vertex(-right, top);
        glEnd();
    } else {
        // All visible descendants lie in this angular interval and outside its inner ring.
        // Both images have the same background in empty spaces between descendants.
        const int slices = (std::max)(2, static_cast<int>(selection->sweepAngle / 3.0));
        glBegin(GL_QUAD_STRIP);
        for (int i = 0; i <= slices; ++i) {
            const double radians = (selection->startAngle + selection->sweepAngle * i / slices) *
                                   (3.141592653589793 / 180.0);
            const double x = std::sin(radians), y = std::cos(radians);
            vertex(x * selection->innerRadius, y * selection->innerRadius);
            vertex(x * 4.1, y * 4.1);
        }
        glEnd();
    }
    glDisable(GL_TEXTURE_2D);
}

void OpenGLRadialRenderer::DrawChart(DirectoryNode& root)
{
    Prepare(root);
    if (!viewportWidth_) {
        CacheImages();
    }
    if (images_[0]) {
        DrawImage(images_[0], nullptr);
    } else {
        for (const auto& sector : layout_.Sectors()) {
            DrawSector(sector, false);
        }
    }
}

void OpenGLRadialRenderer::Highlight(const DirectoryNode& node)
{
    const auto& sectors = layout_.Sectors();
    const size_t first = layout_.IndexOf(node);
    if (first == sectors.size()) {
        return;
    }
    if (images_[1]) {
        // The clipped texture includes white space. Keep it out of the depth
        // buffer so the status text can still be drawn anywhere in the window.
        glDepthMask(GL_FALSE);
        DrawImage(images_[1], &sectors[first]);
        glDepthMask(GL_TRUE);
    } else {
        for (size_t i = first; i < sectors[first].subtreeEnd; ++i) {
            DrawSector(sectors[i], true);
        }
    }
}

DirectoryNode* OpenGLRadialRenderer::HitTest(DirectoryNode& root, double radius, double angle)
{
    Prepare(root);
    return layout_.HitTest(radius, angle);
}
