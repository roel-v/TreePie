#include "ChartMetrics.h"
#include "OpenGLScene.h"

#include "OpenGLText.h"
#include "Utf8.h"

#include <windows.h>
#include <GL/gl.h>

#include <algorithm>
#include <cmath>

using namespace Gdiplus;
using namespace TreePieUI;

namespace {
std::string CountText(ULONGLONG count)
{
    std::string text = std::to_string(count);
    for (size_t pos = text.size(); pos > 3; pos -= 3) {
        text.insert(pos - 3, ",");
    }
    return text;
}

std::string DurationText(ULONGLONG seconds)
{
    if (seconds < 60) {
        return std::to_string(seconds) + "s";
    }
    return std::to_string(seconds / 60) + "m " + std::to_string(seconds % 60) + "s";
}

std::string StartupTiming(const ScanProgress& progress)
{
    const ULONGLONG elapsed = (GetTickCount64() - progress.started) / 1000;
    std::string timing = DurationText(elapsed) + " elapsed";
    if (progress.indexing.load(std::memory_order_relaxed)) {
        return timing + "   |   Preparing chart";
    }
    const unsigned done = progress.perMille.load(std::memory_order_relaxed);
    if (elapsed < 5 || done < 10) {
        return timing + "   |   Estimating time left...";
    }
    if (done >= 999) {
        return timing + "   |   Counting remaining entries";
    }
    const ULONGLONG remaining = (elapsed * (1000 - done) + done - 1) / done;
    return timing + "   |   Roughly " + std::to_string(done / 10) + "% scanned   |   About " + DurationText(remaining) +
           " left";
}
std::wstring LeafName(const std::wstring& path)
{
    size_t end = path.find_last_not_of(L"\\/");
    if (end == std::wstring::npos) {
        return path;
    }
    size_t slash = path.find_last_of(L"\\/", end);
    if (slash == std::wstring::npos) {
        return path;
    }
    return path.substr(slash + 1, end - slash);
}

std::wstring SizeText(INT64 bytes)
{
    const wchar_t* units[] = {L"B", L"KiB", L"MiB", L"GiB", L"TiB", L"PiB", L"EiB"};
    double size = static_cast<double>(bytes);
    size_t unit = 0;
    while (size >= 1024 && unit + 1 < _countof(units)) {
        size /= 1024;
        ++unit;
    }
    wchar_t result[48];
    swprintf_s(result, unit ? L"%.1f %s" : L"%.0f %s", size, units[unit]);
    return result;
}

void SetTitle(HWND window, const std::wstring& title)
{
    static std::wstring previous;
    if (title != previous) {
        SetWindowTextW(window, title.c_str());
        previous = title;
    }
}

void ClearCanvas()
{
    glClearColor(canvas.GetR() / 255.f, canvas.GetG() / 255.f, canvas.GetB() / 255.f, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}
} // namespace

void DrawTreePieStartupScreen(TreePieApp& app, const std::wstring& watchStatus)
{
    RECT rect{};
    GetClientRect(app.window.hWnd, &rect);
    const int w = rect.right, h = rect.bottom;
    if (!w || !h) {
        return;
    }
    ClearCanvas();
    SetTitle(app.window.hWnd, L"TreePie");
    const auto* progress = app.scanCoordinator.Progress();
    const auto& path = app.window.commandLine;
    const bool showStatus = !app.scanStatus.empty() && (!progress || app.scanStatus != L"Scanning...");
    const float scale = (std::min)({1.5f, h / 380.f, w / 340.f});
    const float logo = (std::min)(w * 0.42f, h * 0.35f);
    const float block = logo + (146 + 20 * showStatus + 20 * !watchStatus.empty()) * scale;
    const float top = (h - block) / 2;
    Bitmap surface(w, h, PixelFormat32bppPARGB);
    {
        Graphics g(&surface);
        g.Clear(canvas);
        DrawLogo(g, (w - logo) / 2, top, logo);
        float y = top + logo + 12 * scale;
        auto line = [&](const std::wstring& text, float height, float font, bool strong = false) {
            Label(g, text, RectF(8, y, w - 16.f, height * scale), font * scale, strong ? ink : secondary,
                  StringAlignmentCenter, strong);
            y += height * scale;
        };
        line(path.empty() ? L"TreePie" : L"Scanning " + LeafName(path), 38, 27, true);
        line(path, 24, 16);
        y += 12 * scale;
        if (progress) {
            const unsigned done = progress->perMille.load(std::memory_order_relaxed);
            if (done >= 10 && GetTickCount64() - progress->started >= 5000 && !progress->indexing.load()) {
                const float track = (std::min)(w * 0.72f, 340 * scale);
                SolidBrush base(Color(216, 223, 224)), fill(Color(24, 126, 117));
                g.FillRectangle(&base, (w - track) / 2, y, track, 4 * scale);
                g.FillRectangle(&fill, (w - track) / 2, y, track * (std::min)(done, 1000u) / 1000, 4 * scale);
            }
            y += 10 * scale;
            line(U2W(CountText(progress->directories.load()) + " folders     " + CountText(progress->files.load()) +
                     " files"),
                 26, 16);
            line(U2W(StartupTiming(*progress)), 22, 13);
        }
        if (showStatus) {
            line(app.scanStatus, 20, 13);
        }
        if (!watchStatus.empty()) {
            line(watchStatus, 20, 13);
        }
    }
    Composite(surface, 0, 0, w, h);
    SwapBuffers(app.window.hDC);
}

void DrawTreePieScene(TreePieApp& app, const std::wstring& statusText)
{
    if (!app.currentDirectory) {
        app.currentDirectory = app.directoryModel.Root();
    }
    if (!app.currentDirectory) {
        return;
    }
    RECT rect{};
    GetClientRect(app.window.hWnd, &rect);
    const int w = rect.right, h = rect.bottom;
    if (!w || !h) {
        return;
    }
    auto& current = *app.currentDirectory;
    SetTitle(app.window.hWnd, L"TreePie   |   " + current.FullPath());
    ClearCanvas();
    glPushMatrix();
    glTranslated(0, 0, -0.9);
    app.radialRenderer.DrawChart(current);
    glPopMatrix();
    if (app.foundDirectory) {
        app.radialRenderer.Highlight(*app.foundDirectory);
    }

    const float diameter = static_cast<float>(ChartMetrics::PixelsPerUnit(w, h) * 2 * ChartMetrics::hubRadius);
    const int side = (std::max)(1, static_cast<int>(diameter * 0.84f));
    const float font = (std::clamp)(side / 6.5f, 7.f, 23.f);
    Bitmap hub(side, side, PixelFormat32bppPARGB);
    {
        Graphics g(&hub);
        g.Clear(Color(0, 0, 0, 0));
        Label(g, LeafName(current.Name()), RectF(0, side / 2.f - font * 1.35f, (float)side, font * 1.4f), font, ink,
              StringAlignmentCenter, true);
        Label(g, SizeText(current.Size()), RectF(0, side / 2.f, (float)side, font * 1.4f), font * 0.82f, secondary,
              StringAlignmentCenter);
    }
    Composite(hub, (w - side) / 2, (h - side) / 2, w, h);

    if (current.Parent()) {
        Bitmap navigation(ChartMetrics::parentWidth, ChartMetrics::parentHeight, PixelFormat32bppPARGB);
        {
            Graphics g(&navigation);
            g.Clear(canvas);
            Label(g, L"\u2039  Parent", RectF(8, 0, 84, 28), 14, ink, StringAlignmentNear, true);
        }
        Composite(navigation, 0, 0, w, h);
    }

    const auto& selected = app.foundDirectory ? *app.foundDirectory : current;
    const int band = (std::min)(h, ChartMetrics::inspectorHeight);
    Bitmap footer(w, band, PixelFormat32bppPARGB);
    {
        Graphics g(&footer);
        g.Clear(canvas);
        Pen rule(Color(209, 217, 218));
        g.DrawLine(&rule, 0, 0, w, 0);
        const auto color = app.radialRenderer.Swatch(selected);
        SolidBrush swatch(Color(GetRValue(color), GetGValue(color), GetBValue(color)));
        g.FillRectangle(&swatch, 12, 9, 10, 10);
        Label(g, selected.FullPath(), RectF(28, 1, (float)w - 176, 25), 15, ink, StringAlignmentNear, true);
        const int percent =
            current.Size() ? static_cast<int>(std::lround(100.0 * selected.Size() / current.Size())) : 0;
        Label(g, SizeText(selected.Size()) + L"    " + std::to_wstring(percent) + L"%", RectF(0, 1, w - 10.f, 25), 15,
              ink, StringAlignmentFar);
        Label(
            g,
            statusText.empty()
                ? L"Double-click to expand or return to root   \u00b7   Right-click to explore   \u00b7   F5 to rescan"
                : statusText,
            RectF(10, 25, w - 20.f, 22), 12, secondary, StringAlignmentNear);
    }
    Composite(footer, 0, h - band, w, h);
    SwapBuffers(app.window.hDC);
}
