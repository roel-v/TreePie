#include "OpenGLText.h"

namespace TreePieUI {
void DrawLogo(Gdiplus::Graphics& graphics, float x, float y, float size)
{
    using namespace Gdiplus;
    const auto state = graphics.Save();
    graphics.TranslateTransform(x, y);
    graphics.ScaleTransform(size / 128, size / 128);
    graphics.SetSmoothingMode(SmoothingModeAntiAlias);
#include "assets/brand/logo-paths.inc"
    graphics.Restore(state);
}
} // namespace TreePieUI
