/**********************************************************
FILE:	main.cpp
AUTHOR:	Marco Borgna borgna.marco@gmail.com
DATE:	August 2001

note:

Windows message loop and obj creation

***********************************************************
Copyright (c) 2001/2009, Marco Borgna (mailto:borgna.marco@gmail.com)
*/

#include "ChartMetrics.h"
#include "WindowPlacement.h"
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <GL/gl.h>

#include <commctrl.h>
#include <stdio.h>
#include <math.h>
#include "CommandLineOptions.h"
#include "DirectoryModel.h"
#include "DirectoryNode.h"
#include "DirectoryScanner.h"
#include "OpenGLRadialRenderer.h"
#include "OpenGLScene.h"
#include "OpenGLView.h"
#include "PathUtils.h"
#include "ScanCoordinator.h"
#include "TreePieApp.h"
#include "Utf8.h"
#include "resource.h"
#include "OpenfileBox.h" // Classi di winmain
#include "WatchCoordinator.h"
#include "Watcher.h"

#include <numbers>
#include <ctime>
#include <filesystem>
#include <memory>
#include <vector>

/* Windows globals, defines, and prototypes */
WCHAR szAppName[] = L"TreePie";

#define BLACK_INDEX 0
#define WHITE_INDEX 1

#define RED_INDEX 13
#define GREEN_INDEX 14
#define BLUE_INDEX 16
#define WIDTH 800
#define HEIGHT 700
#include "ScanWorker.h"
#define TIMER_REVIEW_CLICK 4

LRESULT CALLBACK MainWndProc(HWND, UINT, WPARAM, LPARAM);

#define GLOBE 1
#define FIND 2
#define WM_SHELLNOTIFY WM_USER + 2

bool UpdateHover(HWND window, LPARAM position);
GLvoid drawScene(GLvoid);


TreePieApp g_app;

namespace {
std::wstring pressedPath;
bool pressedWatch = false;

bool OverWatchControl(HWND window, LPARAM position)
{
    RECT rect;
    GetClientRect(window, &rect);
    const int x = GET_X_LPARAM(position), y = GET_Y_LPARAM(position);
    return x >= rect.right - ChartMetrics::watchWidth && x < rect.right &&
           y >= rect.bottom - ChartMetrics::watchHeight && y < rect.bottom;
}

std::wstring pendingReviewPath;

void ApplyPendingReviewClick(HWND window)
{
    KillTimer(window, TIMER_REVIEW_CLICK);
    if (pendingReviewPath.empty()) return;
    g_app.review.TogglePath(pendingReviewPath);
    pendingReviewPath.clear();
    InvalidateRect(window, nullptr, FALSE);
}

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
        UpdateHover(window, MAKELPARAM(pt.x, pt.y));
    }
}
int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, PWSTR lpCmdLine, int nCmdShow)
{
    UNREFERENCED_PARAMETER(hPrevInstance);
    UNREFERENCED_PARAMETER(lpCmdLine);

    MSG msg;
    WNDCLASSW wndclass = {};
    HICON hLargeIcon;
    HICON hSmallIcon;

    g_app.window.hInst = hInstance;
    hLargeIcon =
        static_cast<HICON>(LoadImageW(hInstance, MAKEINTRESOURCEW(IDI_ICON1), IMAGE_ICON, GetSystemMetrics(SM_CXICON),
                                      GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR));
    hSmallIcon =
        static_cast<HICON>(LoadImageW(hInstance, MAKEINTRESOURCEW(IDI_ICON1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON),
                                      GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR));
    if (!hLargeIcon) {
        hLargeIcon = LoadIconW(hInstance, MAKEINTRESOURCEW(IDI_ICON1));
    }
    if (!hSmallIcon) {
        hSmallIcon = hLargeIcon;
    }

    /* Register the frame class */
    wndclass.style = CS_DBLCLKS;
    wndclass.lpfnWndProc = MainWndProc;
    wndclass.cbClsExtra = 0;
    wndclass.cbWndExtra = 0;
    wndclass.hInstance = hInstance;
    wndclass.hIcon = hLargeIcon;
    wndclass.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wndclass.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wndclass.lpszMenuName = szAppName;
    wndclass.lpszClassName = szAppName;

    if (!RegisterClassW(&wndclass)) {
        return FALSE;
    }

    // creo la finestre
    g_app.window.hWnd = CreateWindowW(szAppName, L"TreePie",
                            WS_OVERLAPPEDWINDOW | WS_CLIPSIBLINGS | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT,
                            WIDTH, HEIGHT, NULL, NULL, hInstance, NULL);

    // win ?
    if (!g_app.window.hWnd) {
        return FALSE;
    }


    SendMessage(g_app.window.hWnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(hLargeIcon));
    SendMessage(g_app.window.hWnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(hSmallIcon));

    const StartupRootResult startupRoot = ResolveStartupRoot();
    std::wstring openedRoot;
    g_app.session.status = startupRoot.warning;
    if (!startupRoot.root.empty()) {
        openedRoot = startupRoot.root;
    } else if (startupRoot.shouldOpenPicker) {
        CBrowseForFolder sb(g_app.window.hWnd, 0, L"Choose a folder or drive to scan");
        sb.SetFlags(BIF_RETURNONLYFSDIRS | BIF_STATUSTEXT);
        sb.SetSelection(std::wstring());
        if (sb.SelectFolder()) {
            openedRoot = NormalizeRootPath(sb.GetSelectedFolder());
        } else {
            PostQuitMessage(0);
        }
    }

    /*g_app.window.hStatusWnd = CreateWindow(STATUSCLASSNAME,"",
    WS_CHILD|WS_VISIBLE,0,0,0,0,g_app.window.hWnd,NULL,hInstance,NULL);
    */
    /* show and update main window */
    if (!openedRoot.empty()) g_app.session.Open(openedRoot, startupRoot.watchEnabled);
    ShowTreePieWindow(g_app.window.hWnd, nCmdShow);
    InitCommonControls();
    UpdateWindow(g_app.window.hWnd);
    // complicate loop to support animation (still not implemented)
    do {
        while (g_app.animate && PeekMessage(&msg, NULL, 0, 0, PM_NOREMOVE) == TRUE) {
            if (GetMessage(&msg, NULL, 0, 0)) {
                TranslateMessage(&msg);
                DispatchMessage(&msg);
            } else {
                return TRUE;
            }
        }
        while (!g_app.animate && GetMessage(&msg, NULL, 0, 0)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        if (g_app.animate && g_app.created) {
            drawScene();
        }
    } while (g_app.animate);
    return 0;
}

void manage_WM_CREATE(HWND hWnd)
{
    RECT rect;
    g_app.window.hDC = GetDC(hWnd);

    if (!SetupOpenGLPixelFormat(g_app.window.hDC)) {
        MessageBoxW(NULL, L"SetupOpenGLPixelFormat failed!", NULL, MB_OK);
    }
    g_app.window.hRC = wglCreateContext(g_app.window.hDC);
    wglMakeCurrent(g_app.window.hDC, g_app.window.hRC);
    GetClientRect(hWnd, &rect);
    ResizeOpenGLViewport(0, 0, rect.right, rect.bottom, g_app.projectionWidth);
    InitializeOpenGLView(g_app.window.hDC);
    g_app.review.Initialize(hWnd);
}

void manage_WM_SIZE(HWND hWnd, WPARAM wParam, LPARAM lParam)
{
    RECT rect;
    GetClientRect(hWnd, &rect);

    ResizeOpenGLViewport(0, 0, rect.right, rect.bottom, g_app.projectionWidth);

    drawScene();
}

bool UpdateHover(HWND window, LPARAM position)
{
    RECT rect;
    GetClientRect(window, &rect);
    if (!rect.right || !rect.bottom || !g_app.currentDirectory) {
        return false;
    }
    const double unitsPerPixel = g_app.projectionWidth / rect.right;
    const double x = (GET_X_LPARAM(position) - rect.right * 0.5) * unitsPerPixel;
    const double y = (rect.bottom * 0.5 - GET_Y_LPARAM(position)) * unitsPerPixel;
    double angle = atan2(x, y) * 180.0 / std::numbers::pi;
    if (angle < 0.0) {
        angle += 360.0;
    }
    const bool overChrome = GET_Y_LPARAM(position) >= rect.bottom - ChartMetrics::inspectorHeight ||
        (g_app.currentDirectory->Parent() && GET_X_LPARAM(position) < ChartMetrics::parentWidth && GET_Y_LPARAM(position) < ChartMetrics::parentHeight);
    DirectoryNode* hit = overChrome ? nullptr : g_app.radialRenderer.HitTest(*g_app.currentDirectory, sqrt(x * x + y * y), angle);
    if (hit == g_app.foundDirectory) {
        return false;
    }
    if (!g_app.foundDirectory && hit) {
        TRACKMOUSEEVENT tracking = {sizeof(tracking), TME_LEAVE, window, 0};
        TrackMouseEvent(&tracking);
    }
    g_app.foundDirectory = hit;
    return true;
}

void startup()
{
    DrawTreePieStartupScreen(g_app, g_app.session.WatcherStatusText());

}
/* main window procedure */
LRESULT CALLBACK MainWndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    LRESULT lRet = 1;
    PAINTSTRUCT ps;

    if (g_app.created && g_app.review.HandleInput(hWnd, uMsg, wParam, lParam)) {
        if (uMsg == WM_LBUTTONDOWN || uMsg == WM_LBUTTONUP) {
            pressedPath.clear();
            pressedWatch = false;
        }
        g_app.foundDirectory = nullptr;
        // Consume each button transition in its own UI frame, even when Windows
        // coalesces paints between the press and release.
        drawScene();
        InvalidateRect(hWnd, nullptr, FALSE); // Apply the scroll target on the following frame.
        return 0;
    }
    switch (uMsg) {

    case WM_CREATE:
        manage_WM_CREATE(hWnd);
        break;

    case WM_RBUTTONDOWN:
        if (g_app.created) {
            if (UpdateHover(hWnd, lParam)) {
                drawScene();
            }
            if (g_app.foundDirectory) {
                const std::wstring directory = g_app.foundDirectory->FullPath();
                ShellExecuteW(hWnd, L"explore", directory.c_str(), NULL, NULL, SW_SHOWNORMAL);
            }
        }
        break;

    case WM_PAINT:
        BeginPaint(hWnd, &ps);
        if (!g_app.created) {
            startup();
        } else {
            drawScene();
        }
        EndPaint(hWnd, &ps);
        break;
    case WM_COMPLETE:
        g_app.session.Accept(std::unique_ptr<ScanResult>(reinterpret_cast<ScanResult*>(lParam)));
        break;
    case WM_TIMER:
        if (wParam == TIMER_REVIEW_CLICK) {
            ApplyPendingReviewClick(hWnd);
            break;
        }
        if (wParam == TIMER_STARTUP_PROGRESS) {
            if (!g_app.created && g_app.session.Progress() && !IsIconic(hWnd)) {
                InvalidateRect(hWnd, nullptr, FALSE);
            }
            break;
        }
        if (wParam == TIMER_WATCHER_BATCH) {
            g_app.session.TakeWatcherEvents();
            break;
        }
        if (wParam == TIMER_REFRESH_SCHEDULER) {
            g_app.session.HandleRefreshSchedulerTimer();
            break;
        }
        lRet = DefWindowProc(hWnd, uMsg, wParam, lParam);
        break;

    case WM_SIZE:
        g_app.radialRenderer.Resize();
        if (!g_app.created) {
            RECT rect;
            GetClientRect(hWnd, &rect);
            ResizeOpenGLViewport(0, 0, rect.right, rect.bottom, g_app.projectionWidth);
            startup();
        } else {
            manage_WM_SIZE(hWnd, wParam, lParam);
        }
        break;

    case WM_CLOSE:
        SaveTreePiePlacement(hWnd);
        DestroyWindow(hWnd);
        break;
    case WM_ENDSESSION:
        if (wParam) SaveTreePiePlacement(hWnd);
        break;

    case WM_DESTROY:
        g_app.session.Close();
        g_app.radialRenderer.Release();
        g_app.review.Shutdown();
        ShutdownOpenGLView();
        if (g_app.window.hRC) {
            wglMakeCurrent(nullptr, nullptr);
            wglDeleteContext(g_app.window.hRC);
        }
        if (g_app.window.hDC) {
            ReleaseDC(hWnd, g_app.window.hDC);
        }

        PostQuitMessage(0);
        break;

    case WM_LBUTTONDOWN:
        if (g_app.created) {
            ApplyPendingReviewClick(hWnd);
            UpdateHover(hWnd, lParam);
            pressedWatch = OverWatchControl(hWnd, lParam);
            pressedPath = g_app.foundDirectory ? g_app.foundDirectory->FullPath() : L"";
        }
        break;
    case WM_LBUTTONUP:
        if (pressedWatch) {
            pressedWatch = false;
            if (OverWatchControl(hWnd, lParam)) g_app.session.ToggleWatchMode();
            break;
        }
        if (g_app.created && g_app.currentDirectory && g_app.currentDirectory->Parent() &&
            GET_X_LPARAM(lParam) >= 0 && GET_X_LPARAM(lParam) < ChartMetrics::parentWidth &&
            GET_Y_LPARAM(lParam) >= 0 && GET_Y_LPARAM(lParam) < ChartMetrics::parentHeight) {
            g_app.currentDirectory = g_app.currentDirectory->Parent();
            g_app.foundDirectory = nullptr;
            drawScene();
        } else if (g_app.created && !pressedPath.empty()) {
            UpdateHover(hWnd, lParam);
            if (g_app.foundDirectory && pressedPath == g_app.foundDirectory->FullPath()) {
                pendingReviewPath = pressedPath;
                if (!SetTimer(hWnd, TIMER_REVIEW_CLICK, GetDoubleClickTime(), nullptr))
                    ApplyPendingReviewClick(hWnd);
            }
        }
        pressedPath.clear();
        break;

    case WM_LBUTTONDBLCLK:
        if (g_app.created) {
            KillTimer(hWnd, TIMER_REVIEW_CLICK);
            pressedPath.clear();
            pendingReviewPath.clear();
            UpdateHover(hWnd, lParam);

            if (g_app.foundDirectory && g_app.foundDirectory->Step() != 1) {
                g_app.currentDirectory = g_app.foundDirectory;
            } else if (g_app.foundDirectory && g_app.foundDirectory->Step() == 1) {
                g_app.currentDirectory = g_app.directoryModel.Root();
            }

            g_app.foundDirectory = NULL;

            drawScene();
        }

        break;

    case WM_MOUSEMOVE:
        if (g_app.created && UpdateHover(hWnd, lParam)) {
            InvalidateRect(hWnd, nullptr, FALSE);
        }
        break;
    case WM_MOUSELEAVE:
        if (g_app.foundDirectory || !g_app.review.list.Rows().empty()) {
            g_app.foundDirectory = nullptr;
            InvalidateRect(hWnd, nullptr, FALSE);
        }
        break;
    case WM_KEYDOWN:
        switch (wParam) {
        case 'W':
            if (g_app.created && !(lParam & (1L << 30)) && !(GetKeyState(VK_CONTROL) & 0x8000))
                g_app.session.ToggleWatchMode();
            break;
        case VK_F5:

            // Process the F5 key.
            g_app.session.StartFullScan();
            break;

#ifdef _DEBUG
        case 'R':
            if ((GetKeyState(VK_CONTROL) & 0x8000) && (GetKeyState(VK_SHIFT) & 0x8000)) {
                DirectoryNode* targetDirectory = g_app.foundDirectory ? g_app.foundDirectory : g_app.currentDirectory;
                if (targetDirectory) {
                    g_app.session.StartSubtreeScanFromPath(targetDirectory->FullPath());
                }
                break;
            }
            break;

        case 'D':
            if ((GetKeyState(VK_CONTROL) & 0x8000) && (GetKeyState(VK_SHIFT) & 0x8000)) {
                DirectoryNode* targetDirectory = g_app.foundDirectory ? g_app.foundDirectory : g_app.currentDirectory;
                if (targetDirectory) {
                    if (!g_app.directoryModel.MarkNearestDirectoryDirtyFromPath(targetDirectory->FullPath())) {
                        g_app.directoryModel.MarkDirectoryDirectDirty(targetDirectory);
                    }
                    g_app.session.status = L"Marked cached directory stale.";
                    g_app.radialRenderer.Invalidate();
                    drawScene();
                }
                break;
            }
            break;

        case 'C':
            if ((GetKeyState(VK_CONTROL) & 0x8000) && (GetKeyState(VK_SHIFT) & 0x8000)) {
                DirectoryNode* targetDirectory = g_app.foundDirectory ? g_app.foundDirectory : g_app.currentDirectory;
                if (targetDirectory) {
                    g_app.directoryModel.ClearDirtySubtree(targetDirectory);
                    g_app.session.status = L"Cleared cached stale state.";
                    g_app.radialRenderer.Invalidate();
                    drawScene();
                }
                break;
            }
            break;

        case VK_DELETE:
            if ((GetKeyState(VK_CONTROL) & 0x8000) && (GetKeyState(VK_SHIFT) & 0x8000)) {
                DirectoryNode* targetDirectory = g_app.foundDirectory ? g_app.foundDirectory : g_app.currentDirectory;
                if (targetDirectory) {
                    g_app.session.ApplyKnownDirectoryDeleteFromPath(targetDirectory->FullPath());
                }
                break;
            }
            break;
#endif

        }
        break;

    default:
        lRet = DefWindowProc(hWnd, uMsg, wParam, lParam);
        break;
    }

    return lRet;
}

GLvoid drawScene(GLvoid)
{
    DrawTreePieScene(g_app, g_app.session.CurrentStatusText());
}
