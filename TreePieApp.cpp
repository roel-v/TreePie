#include "TreePieApp.h"
#include "ChartMetrics.h"
#include <windowsx.h>
#include <cmath>
#include <numbers>

TreePieApp::TreePieApp()
    : foundDirectory(0)
    , currentDirectory(directoryModel.Root())
    , session(*this)
    , created(false)
    , animate(false)
    , projectionWidth(6.0)
{
}

std::wstring TreePieApp::ViewedPath() const
{
    return created && currentDirectory ? currentDirectory->FullPath() : L"";
}

void TreePieApp::RestorePublishedView(const std::wstring& path)
{
    currentDirectory = path.empty() ? nullptr : directoryModel.FindNearestIndexedDirectory(path);
    if (!currentDirectory) currentDirectory = directoryModel.Root();
    foundDirectory = nullptr;
    radialRenderer.Invalidate();
    POINT pt;
    const auto window = this->window.hWnd;
    if (GetCursorPos(&pt) && WindowFromPoint(pt) == window && ScreenToClient(window, &pt) &&
        !review.CoversPoint(pt)) {
        UpdateHover(MAKELPARAM(pt.x, pt.y));
    }
}

bool TreePieApp::UpdateHover(LPARAM position)
{
    const HWND handle = window.hWnd;
    RECT rect;
    GetClientRect(handle, &rect);
    if (!rect.right || !rect.bottom || !currentDirectory) {
        return false;
    }
    const double unitsPerPixel = 1.0 / ChartMetrics::PixelsPerUnit(rect.right, rect.bottom, !review.list.Rows().empty());
    const double x = (GET_X_LPARAM(position) - rect.right * 0.5) * unitsPerPixel;
    const double y = (rect.bottom * 0.5 - GET_Y_LPARAM(position)) * unitsPerPixel;
    double angle = std::atan2(x, y) * 180.0 / std::numbers::pi;
    if (angle < 0.0) {
        angle += 360.0;
    }
    const bool overChrome = GET_Y_LPARAM(position) >= rect.bottom - ChartMetrics::inspectorHeight ||
        (currentDirectory->Parent() && GET_X_LPARAM(position) < ChartMetrics::parentWidth && GET_Y_LPARAM(position) < ChartMetrics::parentHeight);
    const auto* sector = overChrome ? nullptr : radialRenderer.HitTest(*currentDirectory, std::hypot(x, y), angle);
    DirectoryNode* hit = sector ? sector->node : nullptr;
    if (hit == foundDirectory) {
        return false;
    }
    if (!foundDirectory && hit) {
        TRACKMOUSEEVENT tracking = {sizeof(tracking), TME_LEAVE, handle, 0};
        TrackMouseEvent(&tracking);
    }
    foundDirectory = hit;
    return true;
}
