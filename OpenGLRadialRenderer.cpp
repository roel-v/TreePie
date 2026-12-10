#include "ChartMetrics.h"
#include "OpenGLRadialRenderer.h"

#include "DirectoryNode.h"

#include <windows.h>
#include <GL/gl.h>
#include <GL/glu.h>
#include <ctime>
#include <algorithm>
#include <cmath>

namespace {
struct RGB {
    int r, g, b;
};
constexpr RGB palette[] = {{24, 126, 117}, {98, 129, 173}, {200, 149, 53},
                           {135, 150, 73}, {46, 143, 148}, {113, 123, 164}};

RGB BranchColor(const DirectoryNode& node)
{
    if (node.Step() == 1) {
        return {247, 248, 249};
    }
    const DirectoryNode* branch = &node;
    while (branch->Step() > 2) {
        branch = branch->Parent();
    }
    unsigned hash = 2166136261u;
    for (wchar_t ch : branch->Name()) {
        hash = (hash ^ ch) * 16777619u;
    }
    const auto base = palette[hash % _countof(palette)];
    const int tint = (std::min)(node.Step() - 2, 8) * 3;
    auto shade = [tint](int c) { return c + (255 - c) * tint / 100; };
    return {shade(base.r), shade(base.g), shade(base.b)};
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

    auto [r, g, b] = BranchColor(node);
    if (node.Step() > 1) {
        ApplyDirtyTint(node, r, g, b);
        const double age = std::difftime(std::time(nullptr), node.ActivityTime());
        if (age >= 0 && age < 10) {
            const double pulse = (10 - age) / 30;
            r += static_cast<int>((255 - r) * pulse);
            g += static_cast<int>((190 - g) * pulse);
        }
        if (lit) {
            r = r * 4 / 5;
            g = g * 4 / 5;
            b = b * 4 / 5;
        }
    }
    gluQuadricDrawStyle(quadObj, GLU_FILL);
    gluQuadricNormals(quadObj, GLU_NONE);
    glColor3ub(r, g, b);
    gluPartialDisk(quadObj, startRadius, radius, slices, 1, startAngle, sweepAngle);
    glTranslated(0, 0, 0.001);
    glColor3ub(247, 248, 249);
    gluQuadricDrawStyle(quadObj, GLU_SILHOUETTE);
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
    const double pixelsPerUnit = ChartMetrics::PixelsPerUnit(viewportWidth_, viewportHeight_);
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
            const double radians =
                (selection->startAngle + selection->sweepAngle * i / slices) * (3.141592653589793 / 180.0);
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

    const auto& selected = sectors[first];
    if (auto* outline = gluNewQuadric()) {
        glPushAttrib(GL_ENABLE_BIT | GL_LINE_BIT | GL_CURRENT_BIT);
        glDisable(GL_DEPTH_TEST);
        glColor3ub(19, 47, 45);
        glLineWidth(2);
        gluQuadricDrawStyle(outline, GLU_SILHOUETTE);
        gluPartialDisk(outline, selected.innerRadius, selected.outerRadius,
                       (std::max)(2, static_cast<int>(selected.sweepAngle / 3)), 1, selected.startAngle,
                       selected.sweepAngle);
        glPopAttrib();
        gluDeleteQuadric(outline);
    }
}
DirectoryNode* OpenGLRadialRenderer::HitTest(DirectoryNode& root, double radius, double angle)
{
    Prepare(root);
    return layout_.HitTest(radius, angle);
}

COLORREF OpenGLRadialRenderer::Swatch(const DirectoryNode& node)
{
    if (node.Step() == 1) {
        return RGB(0, 75, 73);
    }
    const auto c = BranchColor(node);
    return RGB(c.r, c.g, c.b);
}
