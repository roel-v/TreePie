#pragma once

#include "RadialLayout.h"

#include <windows.h>
#include <GL/gl.h>

class OpenGLRadialRenderer {
public:

    void Invalidate() { root_ = nullptr; }
    void Resize() { viewportWidth_ = 0; }
    COLORREF Swatch(const DirectoryNode& node) const;
    void Release();
    void DrawChart(DirectoryNode& root, double pixelsPerUnit);
    void Highlight(const DirectoryNode& node);
    DirectoryNode& PreviewRoot(DirectoryNode& current, DirectoryNode& target);
    const RadialLayout::Sector* HitTest(DirectoryNode& root, double radius, double angle);

private:
    struct GlowVertex {
        GLfloat x, y, z;
        GLubyte r, g, b, alpha;
    };
    void CacheGlow();
    void AppendGlow(const RadialLayout::Sector& sector, double width);
    std::vector<GlowVertex> glowVertices_;
    std::vector<GLint> glowOffsets_;
    std::vector<GLuint> outlineIndices_;
    std::vector<size_t> outlineOffsets_;
    void Prepare(DirectoryNode& root);
    void CacheImages();
    void DrawImage(GLuint texture, const RadialLayout::Sector* selection) const;
    static void DrawSector(const RadialLayout::Sector& sector, bool lit);
    DirectoryNode* root_ = nullptr;
    const DirectoryNode* previewFrom_ = nullptr;
    const DirectoryNode* previewTarget_ = nullptr;
    RadialLayout layout_;
    GLuint images_[2] = {};
    int viewportWidth_ = 0;
    int viewportHeight_ = 0;
    int textureWidth_ = 0;
    int textureHeight_ = 0;
    double pixelsPerUnit_ = 1;
};
