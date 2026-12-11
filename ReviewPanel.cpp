#include "ReviewPanel.h"
#include "ChartMetrics.h"
#include "Utf8.h"
#include <imgui.h>
#include <imgui_impl_opengl2.h>
#include <imgui_impl_win32.h>
#include <windowsx.h>
#include <algorithm>
#include <cstring>
#include <filesystem>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

namespace {
bool CopyPaths(HWND owner, const std::wstring& text)
{
    const size_t bytes = (text.size() + 1) * sizeof(wchar_t);
    auto memory = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!memory) return false;
    bool copied = false;
    if (void* data = GlobalLock(memory)) {
        std::memcpy(data, text.c_str(), bytes);
        GlobalUnlock(memory);
        if (OpenClipboard(owner)) {
            copied = EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, memory);
            CloseClipboard();
        }
    }
    if (!copied) GlobalFree(memory);
    return copied;
}
}

void ReviewPanel::Initialize(HWND window)
{
    window_ = window;
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    // The window procedure renders each button transition before returning.
    io.ConfigInputTrickleEventQueue = false;
    wchar_t windows[MAX_PATH];
    if (GetWindowsDirectoryW(windows, MAX_PATH)) {
        auto font = std::filesystem::path(windows) / L"Fonts" / L"segoeui.ttf";
        if (std::filesystem::exists(font)) io.Fonts->AddFontFromFileTTF(WideToUtf8(font.native()).c_str(), 15.f);
    }
    ImGui::StyleColorsLight();
    auto& style = ImGui::GetStyle();
    style.WindowRounding = 5;
    style.FrameRounding = 3;
    style.Colors[ImGuiCol_WindowBg] = ImVec4(.97f,.98f,.98f,1);
    style.Colors[ImGuiCol_HeaderHovered] = ImVec4(.93f,.83f,.88f,1);
    style.Colors[ImGuiCol_Button] = ImVec4(.78f,.90f,.87f,1);
    style.Colors[ImGuiCol_ButtonHovered] = ImVec4(.65f,.84f,.80f,1);
    ImGui_ImplWin32_InitForOpenGL(window);
    ImGui_ImplOpenGL2_Init();
}

void ReviewPanel::Shutdown()
{
    ImGui_ImplOpenGL2_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
}

void ReviewPanel::TogglePath(const std::wstring& path)
{
    list.Toggle(path);
    // Load the larger Windows fallback face only when a reviewed name needs it.
    if (loadedCjkFont_ || std::none_of(path.begin(), path.end(), [](wchar_t ch) {
            return ch >= 0x2e80 && ch <= 0xd7af;
        })) return;
    loadedCjkFont_ = true;
    wchar_t windows[MAX_PATH];
    if (!GetWindowsDirectoryW(windows, MAX_PATH)) return;
    auto* atlas = ImGui::GetIO().Fonts;
    ImFontConfig config;
    config.MergeMode = !atlas->Fonts.empty();
    for (const auto* name : {L"msyh.ttc", L"msgothic.ttc", L"malgun.ttf"}) {
        const auto font = std::filesystem::path(windows) / L"Fonts" / name;
        if (std::filesystem::exists(font) && atlas->AddFontFromFileTTF(WideToUtf8(font.native()).c_str(), 15.f, &config))
            break;
    }
}

bool ReviewPanel::HandleInput(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (!ImGui::GetCurrentContext() || list.Rows().empty()) return false;
    if (!menuPath_.empty() && message == WM_KEYDOWN && wParam == VK_ESCAPE) {
        menuPath_.clear();
        return true;
    }
    if (message == WM_CAPTURECHANGED) dragging_ = false;
    if (message == WM_MOUSELEAVE || message == WM_KILLFOCUS || message == WM_SETFOCUS) {
        ImGui_ImplWin32_WndProcHandler(window, message, wParam, lParam);
        return false;
    }
    if (message < WM_MOUSEFIRST || message > WM_MOUSELAST) return false;
    POINT pt{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
    if (message == WM_MOUSEWHEEL || message == WM_MOUSEHWHEEL) ScreenToClient(window, &pt);
    const bool inside = !list.Rows().empty() && PtInRect(&bounds_, pt);
    if (message == WM_MOUSEMOVE && inside != pointerInside_) {
        pointerInside_ = inside;
        InvalidateRect(window, nullptr, FALSE);
    }
    const bool consume = inside || dragging_ || !menuPath_.empty();
    if (consume && message >= WM_LBUTTONDOWN && message <= WM_RBUTTONDBLCLK)
        ImGui::GetIO().AddMousePosEvent(float(pt.x), float(pt.y));
    if (consume || message == WM_MOUSEMOVE)
        ImGui_ImplWin32_WndProcHandler(window, message, wParam, lParam);
    if (inside && (message == WM_LBUTTONDOWN || message == WM_LBUTTONDBLCLK)) dragging_ = true;
    if (message == WM_LBUTTONUP) dragging_ = false;
    return consume;
}

const ReviewList::Row* ReviewPanel::Frame(int width, int height)
{
    if (list.Rows().empty()) {
        bounds_ = {};
        menuPath_.clear();
        return nullptr;
    }
    ImGui_ImplOpenGL2_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();
    const auto& rows = list.Rows();
    const ReviewList::Row* hovered = nullptr;
    const int right = (std::max)(1, width - ChartMetrics::reviewRightMargin);
    const int bottom = (std::max)(1, height - ChartMetrics::reviewBottomMargin);
    const int w = ChartMetrics::ReviewWidth(width);
    const int h = ChartMetrics::ReviewHeight(height, static_cast<int>(rows.size()));
    bounds_ = {right-w, bottom-h, right, bottom};
    ImGui::SetNextWindowPos(ImVec2(float(right-w), float(bottom-h)));
    ImGui::SetNextWindowSize(ImVec2(float(w), float(h)));
    ImGui::Begin("Path review", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                         ImGuiWindowFlags_NoSavedSettings);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Review list");
    ImGui::SameLine();
    ImGui::SetCursorPosX((std::max)(ImGui::GetCursorPosX(), w - 136.f));
    if (ImGui::Button(copyFailed_ ? "Retry copy###copy" : "Copy to clipboard###copy")) {
        copyFailed_ = !CopyPaths(window_, list.ClipboardText());
    }
    ImGui::Separator();
    ImGui::BeginChild("Paths");
    ImGuiListClipper clipper;
    bool openMenu = false;
    clipper.Begin(static_cast<int>(rows.size()));
    while (clipper.Step()) {
        for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
            const auto& row = rows[i];
            ImGui::PushID(i);
            auto pos = ImGui::GetCursorScreenPos();
            ImGui::Selectable("##path", false, 0, ImVec2(0, ImGui::GetTextLineHeight()));
            if (ImGui::IsItemHovered() && ImGui::IsMouseReleased(ImGuiMouseButton_Right)) {
                menuPath_ = row.path;
                openMenu = true;
            }
            auto* draw = ImGui::GetWindowDrawList();
            const auto ink = IM_COL32(19,47,45,255);
            if (!row.included) {
                pos.x += 8;
                draw->AddText(pos, IM_COL32(112,47,80,255), "except");
                pos.x += ImGui::CalcTextSize("except  ").x;
            }
            const float rightEdge = ImGui::GetItemRectMax().x - 3;
            const float textWidth = ImGui::CalcTextSize(row.label.c_str()).x;
            const bool shortened = pos.x + textWidth > rightEdge;
            if (shortened) {
                draw->AddText(pos, ink, "...");
                draw->PushClipRect(ImVec2(pos.x + ImGui::CalcTextSize("... ").x, pos.y),
                                   ImVec2(rightEdge, pos.y + ImGui::GetTextLineHeight()), true);
                pos.x = rightEdge - textWidth;
            }
            draw->AddText(pos, ink, row.label.c_str());
            if (shortened) draw->PopClipRect();
            if (ImGui::IsItemHovered()) {
                hovered = &row;
                if (shortened) {
                    ImGui::BeginTooltip();
                    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + (std::min)(width * .75f, 500.f));
                    ImGui::TextUnformatted(row.label.c_str());
                    ImGui::PopTextWrapPos();
                    ImGui::EndTooltip();
                }
            }
            ImGui::PopID();
        }
    }
    ImGui::EndChild();
    if (openMenu) ImGui::OpenPopup("Row actions");
    bool remove = false;
    if (ImGui::BeginPopup("Row actions")) {
        if (menuPath_.empty()) ImGui::CloseCurrentPopup();
        else remove = ImGui::MenuItem("Remove");
        ImGui::EndPopup();
    }
    ImGui::End();
    ImGui::Render();
    if (remove) {
        // The clipped list and its hovered row both refer to the current vector.
        // Finish the frame before invalidating either reference.
        const auto target = std::find_if(rows.begin(), rows.end(), [&](const ReviewList::Row& row) {
            return row.path == menuPath_;
        });
        if (target != rows.end()) list.Toggle(menuPath_);
        hovered = nullptr;
    }
    if (!ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup)) menuPath_.clear();
    return hovered;
}

void ReviewPanel::Paint()
{
    if (!list.Rows().empty()) ImGui_ImplOpenGL2_RenderDrawData(ImGui::GetDrawData());
}
