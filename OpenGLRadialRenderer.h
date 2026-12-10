#pragma once

#include "RadialLayout.h"

#include <windows.h>
#include <GL/gl.h>

class OpenGLRadialRenderer {
public:

    void Invalidate() { root_ = nullptr; }
    void Resize() { viewportWidth_ = 0; }
    static COLORREF Swatch(const DirectoryNode& node);
    void Release();
    void DrawChart(DirectoryNode& root);
    void Highlight(const DirectoryNode& node);
    DirectoryNode* HitTest(DirectoryNode& root, double radius, double angle);

private:
    void Prepare(DirectoryNode& root);
    void CacheImages();
    void DrawImage(GLuint texture, const RadialLayout::Sector* selection) const;
    static void DrawSector(const RadialLayout::Sector& sector, bool lit);
    DirectoryNode* root_ = nullptr;
    RadialLayout layout_;
    GLuint images_[2] = {};
    int viewportWidth_ = 0;
    int viewportHeight_ = 0;
    int textureWidth_ = 0;
    int textureHeight_ = 0;
};
