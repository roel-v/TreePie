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
constexpr RGB hoverColor{174, 34, 102};
constexpr RGB palette[] = {{24, 126, 117}, {98, 129, 173}, {200, 149, 53},
                           {135, 150, 73}, {46, 143, 148}, {113, 123, 164}};

RGB BranchColor(const RadialLayout::Sector& sector)
{
    if (!sector.depth) {
        return {247, 248, 249};
    }
    unsigned hash = 2166136261u;
    for (wchar_t ch : sector.branch->Name()) {
        hash = (hash ^ ch) * 16777619u;
    }
    const auto base = palette[hash % _countof(palette)];
    const int tint = static_cast<int>((std::min<size_t>)(sector.depth - 1, 8)) * 3;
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

// Keep glow quads in the same preorder as the visible sectors. Any subtree
// can then be submitted as a single range, including its outward-facing edges.
void OpenGLRadialRenderer::CacheGlow()
{
    glowVertices_.clear();
    glowOffsets_.clear();
    outlineIndices_.clear();
    outlineOffsets_.clear();
    const double width = 9.0 / pixelsPerUnit_;
    for (const auto& sector : layout_.Sectors()) {
        glowOffsets_.push_back(static_cast<GLint>(glowVertices_.size()));
        outlineOffsets_.push_back(outlineIndices_.size());
        AppendGlow(sector, width);
    }
    glowOffsets_.push_back(static_cast<GLint>(glowVertices_.size()));
    outlineOffsets_.push_back(outlineIndices_.size());
}

void OpenGLRadialRenderer::AppendGlow(const RadialLayout::Sector& sector, double width)
{
    const double radians = 3.141592653589793 / 180.0;
    const int slices = (std::max)(2, static_cast<int>(sector.sweepAngle / 3));
    auto vertex = [&](double x, double y, GLubyte alpha) {
        // In the orthographic view, higher opacity is closer to the viewer.
        glowVertices_.push_back({static_cast<GLfloat>(x), static_cast<GLfloat>(y), alpha / 255.f,
                                 hoverColor.r, hoverColor.g, hoverColor.b, alpha});
    };
    // The first and last vertices of each innermost glow quad sit exactly
    // on the sector perimeter. Reuse those positions for the final white stroke.
    auto recordEdge = [&] {
        const auto first = static_cast<GLuint>(glowVertices_.size());
        outlineIndices_.push_back(first);
        outlineIndices_.push_back(first + 3);
    };
    auto arc = [&](double radius, double fadeRadius, GLubyte alpha, GLubyte fadeAlpha, bool outline) {
        double prevX = std::sin(sector.startAngle * radians), prevY = std::cos(sector.startAngle * radians);
        for (int i = 1; i <= slices; ++i) {
            const double angle = (sector.startAngle + sector.sweepAngle * i / slices) * radians;
            const double x = std::sin(angle), y = std::cos(angle);
            if (outline) recordEdge();
            vertex(prevX * radius, prevY * radius, alpha);
            vertex(prevX * fadeRadius, prevY * fadeRadius, fadeAlpha);
            vertex(x * fadeRadius, y * fadeRadius, fadeAlpha);
            vertex(x * radius, y * radius, alpha);
            prevX = x;
            prevY = y;
        }
    };
    auto band = [&](double start, double end, GLubyte alpha, GLubyte fadeAlpha) {
        const bool outline = start == 0;
        arc(sector.outerRadius + start, sector.outerRadius + end, alpha, fadeAlpha, outline);
        if (sector.innerRadius > 0) {
            arc((std::max)(0.0, sector.innerRadius - start), (std::max)(0.0, sector.innerRadius - end),
                alpha, fadeAlpha, outline);
        }
        if (sector.sweepAngle >= 360.0) return;
        auto edge = [&](double degrees, double side) {
            const double x = std::sin(degrees * radians), y = std::cos(degrees * radians);
            auto corner = [&](double radius, double offset, GLubyte opacity) {
                vertex(x * radius + y * offset * side, y * radius - x * offset * side, opacity);
            };
            if (outline) recordEdge();
            corner(sector.innerRadius, start, alpha);
            corner(sector.innerRadius, end, fadeAlpha);
            corner(sector.outerRadius, end, fadeAlpha);
            corner(sector.outerRadius, start, alpha);

            // Join the side's outward normal to the arc's outward normal.
            // Three chords approximate a 9-pixel quarter circle within a third of a pixel.
            auto roundJoin = [&](double radius, double radialSign) {
                double nx = y * side, ny = -x * side;
                for (int step = 1; step <= 3; ++step) {
                    const double turn = step * 30 * radians;
                    const double nextX = y * side * std::cos(turn) + x * radialSign * std::sin(turn);
                    const double nextY = -x * side * std::cos(turn) + y * radialSign * std::sin(turn);
                    vertex(x * radius + nx * start, y * radius + ny * start, alpha);
                    vertex(x * radius + nx * end, y * radius + ny * end, fadeAlpha);
                    vertex(x * radius + nextX * end, y * radius + nextY * end, fadeAlpha);
                    vertex(x * radius + nextX * start, y * radius + nextY * start, alpha);
                    nx = nextX;
                    ny = nextY;
                }
            };
            roundJoin(sector.outerRadius, 1);
            if (sector.innerRadius > 0) roundJoin(sector.innerRadius, -1);
        };
        edge(sector.startAngle, -1);
        edge(sector.startAngle + sector.sweepAngle, 1);
    };
    band(0, width * 0.45, 170, 55);
    band(width * 0.45, width, 55, 0);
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

    auto [r, g, b] = lit ? hoverColor : BranchColor(sector);
    if (!lit && sector.depth > 0) {
        ApplyDirtyTint(node, r, g, b);
        const double age = std::difftime(std::time(nullptr), node.ActivityTime());
        if (age >= 0 && age < 10) {
            const double pulse = (10 - age) / 30;
            r += static_cast<int>((255 - r) * pulse);
            g += static_cast<int>((190 - g) * pulse);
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
    previewTarget_ = nullptr;
    root_ = &root;
    viewportWidth_ = 0;
}

DirectoryNode& OpenGLRadialRenderer::PreviewRoot(DirectoryNode& current, DirectoryNode& target)
{
    if (root_ && previewFrom_ == &current && previewTarget_ == &target) return *root_;
    Prepare(current);
    if (layout_.IndexOf(target) == layout_.Sectors().size()) {
        if (target.Parent()) Prepare(*target.Parent());
        if (layout_.IndexOf(target) == layout_.Sectors().size()) Prepare(target);
    }
    previewFrom_ = &current;
    previewTarget_ = &target;
    return *root_;
}

void OpenGLRadialRenderer::CacheImages()
{
    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);
    viewportWidth_ = viewport[2];
    viewportHeight_ = viewport[3];
    CacheGlow();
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
    const double pixelsPerUnit = pixelsPerUnit_;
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

void OpenGLRadialRenderer::DrawChart(DirectoryNode& root, double pixelsPerUnit)
{
    Prepare(root);
    if (pixelsPerUnit != pixelsPerUnit_) {
        pixelsPerUnit_ = pixelsPerUnit;
        Resize();
    }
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
    const auto& selected = sectors[first];
    if (selected.innerRadius == 0) {
        DrawSector(selected, true);
    } else if (images_[1]) {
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

    glPushAttrib(GL_ENABLE_BIT | GL_LINE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT |
                 GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    const size_t end = selected.innerRadius == 0 ? first + 1 : selected.subtreeEnd;
    glPushClientAttrib(GL_CLIENT_VERTEX_ARRAY_BIT);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    glVertexPointer(3, GL_FLOAT, sizeof(GlowVertex), &glowVertices_.front().x);
    glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(GlowVertex), &glowVertices_.front().r);
    const auto drawGlow = [&] {
        glDrawArrays(GL_QUADS, glowOffsets_[first], glowOffsets_[end] - glowOffsets_[first]);
    };

    // The chart is complete. Reuse depth to select the strongest glow at each
    // pixel, including where rounded corners overlap adjacent straight edges.
    glClear(GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    drawGlow();

    // Blend the winner only once, even when several fragments tie for depth.
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthFunc(GL_EQUAL);
    glEnable(GL_STENCIL_TEST);
    glStencilFunc(GL_EQUAL, 0, 1);
    glStencilOp(GL_KEEP, GL_KEEP, GL_INCR);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    drawGlow();
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_DEPTH_TEST);
    glDisableClientState(GL_COLOR_ARRAY);
    glDisable(GL_BLEND);
    glColor3ub(255, 255, 255);
    glLineWidth(1);
    glDrawElements(GL_LINES, static_cast<GLsizei>(outlineOffsets_[end] - outlineOffsets_[first]),
                   GL_UNSIGNED_INT, outlineIndices_.data() + outlineOffsets_[first]);
    glPopClientAttrib();
    glPopAttrib();
}
const RadialLayout::Sector* OpenGLRadialRenderer::HitTest(DirectoryNode& root, double radius, double angle)
{
    Prepare(root);
    return layout_.HitTest(radius, angle);
}

COLORREF OpenGLRadialRenderer::Swatch(const DirectoryNode& node) const
{
    const auto index = layout_.IndexOf(node);
    if (!index || index == layout_.Sectors().size()) {
        return RGB(0, 75, 73);
    }
    const auto c = BranchColor(layout_.Sectors()[index]);
    return RGB(c.r, c.g, c.b);
}
