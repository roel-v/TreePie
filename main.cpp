/**********************************************************
FILE:	main.cpp
AUTHOR:	Marco Borgna borgna.marco@gmail.com
DATE:	August 2001

note:

Windows message loop and obj creation

***********************************************************
Copyright (c) 2001/2009, Marco Borgna (mailto:borgna.marco@gmail.com)
*/

#include <windows.h>
#include <shellapi.h>
#include <GL/gl.h>
#include <GL/glu.h>

#include <commctrl.h>
#include <stdio.h>
#include <math.h>
#include "DirectoryNode.h"
#include "DirectoryScanner.h"
#include "OpenGLRadialRenderer.h"
#include "RadialLayout.h"
#include "Utf8.h"
#include "resource.h"
#include "main.h"        // Classi di winmain
#include "OpenfileBox.h" // Classi di winmain

#include <boost/program_options.hpp>
#include <filesystem>
#include <vector>

bool DrawSplash();
extern unsigned long __stdcall Threadwatch(LPVOID lpParam);

/* Windows globals, defines, and prototypes */
WCHAR szAppName[] = L"TreePie";

#define SWAPBUFFERS SwapBuffers(gW.hDC)
#define BLACK_INDEX 0
#define WHITE_INDEX 1

#define RED_INDEX 13
#define GREEN_INDEX 14
#define BLUE_INDEX 16
#define WIDTH 600
#define HEIGHT 400
#define WM_COMPLETE (WM_USER + 0)

LRESULT CALLBACK MainWndProc(HWND, UINT, WPARAM, LPARAM);
BOOL bSetupPixelFormat(HDC);

#define GLOBE 1
#define FIND 2
#define WM_SHELLNOTIFY WM_USER + 2

GLvoid resize(GLsizei, GLsizei, GLsizei, GLsizei);
GLvoid initializeGL();
GLvoid drawScene(GLvoid);
DWORD WINAPI createObjects(LPVOID);

void mb_log(const char*);

namespace {
std::wstring FirstDirectoryArgument()
{
    namespace po = boost::program_options;

    int argumentCount = 0;
    LPWSTR* arguments = CommandLineToArgvW(GetCommandLineW(), &argumentCount);
    if (!arguments) {
        return std::wstring();
    }

    std::vector<std::wstring> tokens;
    tokens.reserve(argumentCount > 1 ? argumentCount - 1 : 0);
    for (int index = 1; index < argumentCount; ++index) {
        tokens.push_back(arguments[index]);
    }

    LocalFree(arguments);

    po::options_description options("TreePie options");
    options.add_options()("scan-root", po::wvalue<std::vector<std::wstring>>(), "directory to scan");

    po::positional_options_description positional;
    positional.add("scan-root", -1);

    try {
        po::variables_map parsed;
        po::store(po::wcommand_line_parser(tokens).options(options).positional(positional).allow_unregistered().run(),
                  parsed);
        po::notify(parsed);

        if (parsed.count("scan-root") == 0) {
            return std::wstring();
        }

        const std::vector<std::wstring>& scanRoots = parsed["scan-root"].as<std::vector<std::wstring>>();
        if (scanRoots.empty()) {
            return std::wstring();
        }

        return scanRoots.front();
    } catch (const po::error&) {
        return std::wstring();
    }
}

std::wstring AbsolutePath(const std::wstring& path)
{
    if (path.empty()) {
        return std::wstring();
    }

    std::error_code error;
    const std::filesystem::path absolutePath = std::filesystem::absolute(std::filesystem::path(path), error);
    if (error) {
        return path;
    }

    return absolutePath.wstring();
}
} // namespace

DirectoryNode g_rootDirectory;
DirectoryNode* g_foundDirectory = 0;
DirectoryNode* g_currentDirectory = &g_rootDirectory;
DirectoryScanner g_directoryScanner;
OpenGLRadialRenderer g_radialRenderer;
HANDLE ghThread = 0;
bool gScanning = false;

// double gnStartAngle=0.;
double pi = 3.141592654;
bool gbCreate = FALSE;
bool gbAnimate = FALSE;

winmain gW;

GLuint base;

const double SPLASH_CENTER_X = 14.3851289749145;
const double SPLASH_CENTER_Y = -0.5;
const double SPLASH_CENTER_Z = 2.91845142841339;
const GLfloat SPLASH_ROTATION_DEGREES = -45.0f;
double g_projectionWidth = 6.0;

// NEHE :D
GLvoid BuildFont(GLvoid) // Build Our Bitmap Font
{
    HFONT font;    // Windows Font ID
    HFONT oldfont; // Used For Good House Keeping

    base = glGenLists(96); // Storage For 96 Characters

    font = CreateFontW(-12,                         // Height Of Font
                       0,                           // Width Of Font
                       0,                           // Angle Of Escapement
                       0,                           // Orientation Angle
                       FW_BOLD,                     // Font Weight
                       FALSE,                       // Italic
                       FALSE,                       // Underline
                       FALSE,                       // Strikeout
                       ANSI_CHARSET,                // Character Set Identifier
                       OUT_TT_PRECIS,               // Output Precision
                       CLIP_DEFAULT_PRECIS,         // Clipping Precision
                       ANTIALIASED_QUALITY,         // Output Quality
                       FF_DONTCARE | DEFAULT_PITCH, // Family And Pitch
                       L"Arial");                   // Font Name

    oldfont = (HFONT)SelectObject(gW.hDC, font); // Selects The Font We Want
    wglUseFontBitmaps(gW.hDC, 32, 96, base);     // Builds 96 Characters Starting At Character 32
    SelectObject(gW.hDC, oldfont);               // Selects The Font We Want
    DeleteObject(font);                          // Delete The Font
}

GLvoid KillFont(GLvoid) // Delete The Font List
{
    glDeleteLists(base, 96); // Delete All 96 Characters
}

HFONT CreateTreePieFont()
{
    return CreateFontW(-12, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, ANSI_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                       ANTIALIASED_QUALITY, FF_DONTCARE | DEFAULT_PITCH, L"Arial");
}

int MeasureTextWidth(const char* text)
{
    SIZE size = {0, 0};
    HFONT font = CreateTreePieFont();
    HFONT oldfont = (HFONT)SelectObject(gW.hDC, font);

    const std::wstring wideText = U2W(text);
    GetTextExtentPoint32W(gW.hDC, wideText.c_str(), static_cast<int>(wideText.size()), &size);

    SelectObject(gW.hDC, oldfont);
    DeleteObject(font);
    return size.cx;
}

GLfloat CenteredRasterX(const char* text)
{
    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);
    if (viewport[2] <= 0) {
        return 0.0f;
    }

    const double textWidth = MeasureTextWidth(text) * g_projectionWidth / viewport[2];
    return static_cast<GLfloat>(-textWidth / 2.0);
}

void glPrintCentered(float y, const char* text)
{
    glRasterPos2f(CenteredRasterX(text), y);
    glPrint("%s", text);
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, PWSTR lpCmdLine, int nCmdShow)
{
    UNREFERENCED_PARAMETER(hPrevInstance);
    UNREFERENCED_PARAMETER(lpCmdLine);

    MSG msg;
    WNDCLASSW wndclass = {};
    HICON hLargeIcon;
    HICON hSmallIcon;

    gW.hInst = hInstance;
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
    gW.hWnd = CreateWindowW(szAppName, L"TreePie - http://treepie.sf.net",
                            WS_OVERLAPPEDWINDOW | WS_CLIPSIBLINGS | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT,
                            WIDTH, HEIGHT, NULL, NULL, hInstance, NULL);

    // win ?
    if (!gW.hWnd) {
        return FALSE;
    }

    SendMessage(gW.hWnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(hLargeIcon));
    SendMessage(gW.hWnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(hSmallIcon));

    const std::wstring directoryArgument = FirstDirectoryArgument();
    if (!directoryArgument.empty()) {
        gW.commandLine = AbsolutePath(directoryArgument);
    } else {
        CBrowseForFolder sb(gW.hWnd, 0, L"TreePie.sf.net:\n Choose a folder or a drive to scan:");
        sb.SetFlags(BIF_RETURNONLYFSDIRS | BIF_STATUSTEXT);
        sb.SetSelection(std::wstring());
        if (sb.SelectFolder()) {
            gW.commandLine = sb.GetSelectedFolder();
        } else {
            PostQuitMessage(0);
        }
    }

    /*gW.hStatusWnd = CreateWindow(STATUSCLASSNAME,"",
    WS_CHILD|WS_VISIBLE,0,0,0,0,gW.hWnd,NULL,hInstance,NULL);
    */
    /* show and update main window */
    ShowWindow(gW.hWnd, nCmdShow);
    InitCommonControls();
    UpdateWindow(gW.hWnd);
    // complicate loop to support animation (still not implemented)
    do {
        while (gbAnimate && PeekMessage(&msg, NULL, 0, 0, PM_NOREMOVE) == TRUE) {
            if (GetMessage(&msg, NULL, 0, 0)) {
                TranslateMessage(&msg);
                DispatchMessage(&msg);
            } else {
                return TRUE;
            }
        }
        while (!gbAnimate && GetMessage(&msg, NULL, 0, 0)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        if (gbAnimate && gbCreate) {
            drawScene();
        }
    } while (gbAnimate);
    return 0;
}

void manage_WM_CREATE(HWND hWnd)
{
    RECT rect;
    gW.hDC = GetDC(hWnd);

    if (!bSetupPixelFormat(gW.hDC)) {
        MessageBoxW(NULL, L"bSetupPixelFormat failed!", NULL, MB_OK);
    }
    gW.hRC = wglCreateContext(gW.hDC);
    wglMakeCurrent(gW.hDC, gW.hRC);
    GetClientRect(hWnd, &rect);
    resize(0, 0, rect.right, rect.bottom);
    initializeGL();
}

void manage_WM_COMPLETE(HWND hWnd, WPARAM wParam, LPARAM lParam)
{
    RECT rect;

    GetClientRect(hWnd, &rect);
    resize(0, 0, rect.right, rect.bottom);

    drawScene();
}
void manage_WM_SIZE(HWND hWnd, WPARAM wParam, LPARAM lParam)
{
    RECT rect;
    GetClientRect(hWnd, &rect);

    resize(0, 0, rect.right, rect.bottom);

    drawScene();
}

void manage_WM_LBUTTONDOWN(HWND hWnd, WPARAM wParam, LPARAM lParam)
{

    double nAngle, nX, nY, Dummy;
    RECT rect;
    GLdouble mp[16], mw[16];
    GLint vw[4];

    GetClientRect(hWnd, &rect);

    // calcolo nX e ny rispetto al centro
    nX = (double)LOWORD(lParam);
    nY = (double)HIWORD(lParam);

    glGetDoublev(GL_MODELVIEW_MATRIX, mw);
    glGetDoublev(GL_PROJECTION_MATRIX, mp);
    glGetIntegerv(GL_VIEWPORT, vw);

    // punti nella view !
    gluUnProject(nX, nY, 0.0f, mw, mp, vw, &nX, &nY, &Dummy);

    // angolo
    nAngle = 360 - ((atan2(nX, nY) + pi) / (2 * pi)) * 360.0;

    DirectoryNode* icFound;

    g_foundDirectory = 0;
    // cerco nella lista distanza e angolo
    if (RadialLayout::FindByPolar(*g_currentDirectory, sqrt(nX * nX + nY * nY), nAngle, &icFound) >= 0) {
        gluUnProject(0., 30., 0.0f, mw, mp, vw, &nX, &nY, &Dummy);

        g_foundDirectory = icFound;

        drawScene();
    } else {
        /*	char sbuffer[2000];
        sprintf(sbuffer,"%f %f nAngle %f %s ",nX,nY,nAngle," ok");
        SendMessage(gW.hStatusWnd, SB_SETTEXT, (WPARAM) 0,(LPARAM) sbuffer);*/
    }
}

void startup()
{
    glClearColor(0.4f, 0.4f, 0.9f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glPushMatrix();
    glPushMatrix();
    glScalef(0.09f, 0.09f, 0.09f);
    glRotatef(SPLASH_ROTATION_DEGREES, 1.0f, 0.1f, 0.1f);
    glTranslated(-SPLASH_CENTER_X, -SPLASH_CENTER_Y, -SPLASH_CENTER_Z);

    DrawSplash();
    glPopMatrix();

    glColor3ub(220, 220, 220);
    glTranslated(0.0, 0.0, -0.1);
    glPrintCentered(1.2f, "working ");

    if (!gW.commandLine.empty()) {
        const std::string commandLine = W2U(gW.commandLine);
        glPrintCentered(1.0f, commandLine.c_str());
    }
    glPopMatrix();
    glFlush();

    SWAPBUFFERS;

    if (!gScanning) { //&& !ghThread
        g_foundDirectory = 0;
        DWORD dwThreadId;

        ghThread = CreateThread(NULL,          // default security attributes
                                0,             // use default stack size
                                createObjects, // thread function
                                0,             // argument to thread function
                                0,             // use default creation flags
                                &dwThreadId);  // returns the thread identifier
    }
}
/* main window procedure */
LRESULT CALLBACK MainWndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    LRESULT lRet = 1;
    PAINTSTRUCT ps;

    switch (uMsg) {

    case WM_CREATE:
        manage_WM_CREATE(hWnd);
        break;

    case WM_RBUTTONDOWN:
        if (!gScanning) {
            manage_WM_LBUTTONDOWN(hWnd, wParam, lParam);
        }

        if (!gScanning) {
            if (g_foundDirectory) {
                const std::wstring directory = g_foundDirectory->FullPath();
                ShellExecuteW(hWnd, L"explore", directory.c_str(), NULL, NULL, SW_SHOWNORMAL);
            }
        }
        break;

    case WM_PAINT:
        if (!gbCreate) {
            BeginPaint(hWnd, &ps);
            startup();
            EndPaint(hWnd, &ps);
        } else {
            if (!gScanning) {
                BeginPaint(hWnd, &ps);
                drawScene();
                EndPaint(hWnd, &ps);
            }
        }
        break;
    case WM_COMPLETE:
        manage_WM_COMPLETE(hWnd, wParam, lParam);
        break;

    case WM_SIZE:
        if (gScanning && !gbCreate) {
            RECT rect;
            GetClientRect(hWnd, &rect);
            resize(0, 0, rect.right, rect.bottom);
            startup();
        } else if (!gScanning) {
            manage_WM_SIZE(hWnd, wParam, lParam);
        }
        break;

    case WM_CLOSE:
        if (gW.hRC) {
            wglDeleteContext(gW.hRC);
        }
        if (gW.hDC) {
            ReleaseDC(hWnd, gW.hDC);
        }
        gW.hRC = 0;
        gW.hDC = 0;

        DestroyWindow(hWnd);
        break;

    case WM_DESTROY:
        KillFont();
        if (gW.hRC) {
            wglDeleteContext(gW.hRC);
        }
        if (gW.hDC) {
            ReleaseDC(hWnd, gW.hDC);
        }

        PostQuitMessage(0);
        break;

        /*case WM_LBUTTONDOWN:
        manage_WM_LBUTTONDOWN(hWnd,wParam, lParam);

        break;*/

    case WM_LBUTTONDBLCLK:
        if (!gScanning) {
            manage_WM_LBUTTONDOWN(hWnd, wParam, lParam);

            if (g_foundDirectory && g_foundDirectory->Step() != 1) {
                g_currentDirectory = g_foundDirectory;
            } else if (g_foundDirectory && g_foundDirectory->Step() == 1) {
                g_currentDirectory = &g_rootDirectory;
            }

            g_foundDirectory = NULL;

            drawScene();
        }

        break;

    case WM_MOUSEMOVE:
        if (!gScanning) {
            manage_WM_LBUTTONDOWN(hWnd, wParam, lParam);
        }
        break;
    case WM_KEYDOWN:
        if (!gScanning) {
            switch (wParam) {
            case VK_LEFT:

                // Process the LEFT ARROW key.

                break;

            case VK_RIGHT:

                // Process the RIGHT ARROW key.

                break;

            case VK_UP:

                // Process the UP ARROW key.

                break;

            case VK_DOWN:

                // Process the DOWN ARROW key.

                break;
            case VK_F5:

                // Process the F5 key.
                BeginPaint(hWnd, &ps);
                startup();
                EndPaint(hWnd, &ps);

                break;

                // Process other non-character keystrokes.

            default:
                break;
            }
        }

    default:
        lRet = DefWindowProc(hWnd, uMsg, wParam, lParam);
        break;
    }

    return lRet;
}

BOOL bSetupPixelFormat(HDC hdc)
{
    PIXELFORMATDESCRIPTOR pfd, *ppfd;
    int pixelformat;

    ppfd = &pfd;

    ppfd->nSize = sizeof(PIXELFORMATDESCRIPTOR);
    ppfd->nVersion = 1;
    ppfd->dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    // PFD_DOUBLEBUFFER; PFD_SUPPORT_GDI
    ppfd->dwLayerMask = PFD_MAIN_PLANE;
    ppfd->iPixelType = PFD_TYPE_RGBA; // PFD_TYPE_COLORINDEX;
    ppfd->cColorBits = 8;
    ppfd->cDepthBits = 16;
    ppfd->cAccumBits = 0;
    ppfd->cStencilBits = 0;

    pixelformat = ChoosePixelFormat(hdc, ppfd);

    if ((pixelformat = ChoosePixelFormat(hdc, ppfd)) == 0) {
        MessageBoxW(NULL, L"ChoosePixelFormat failed", L"Error", MB_OK);
        return FALSE;
    }

    if (SetPixelFormat(hdc, pixelformat, ppfd) == FALSE) {
        MessageBoxW(NULL, L"SetPixelFormat failed", L"Error", MB_OK);
        return FALSE;
    }

    return TRUE;
}

/* OpenGL code */

GLvoid resize(GLsizei x, GLsizei y, GLsizei width, GLsizei height)
{
    GLfloat aspect;

    /*	char s[1024];
    mb_log("resize: \n");
    mb_log("\tglViewport( x, y, width, height ): \n");

    sprintf(s,"\tx: %d y: %d w: %d h: %d\n",x,y,width,height);
    mb_log(s);
    */
    glViewport(x, y, width, height);
    if (width > height) {
        aspect = (GLfloat)width / height;
        g_projectionWidth = 6.0 * aspect;
        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        gluOrtho2D(-3.0 * aspect, 3.0 * aspect, -3.0, 3.0);
    } else {
        aspect = (GLfloat)height / width;
        g_projectionWidth = 6.0;
        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        gluOrtho2D(-3.0, 3.0, -3.0 * aspect, 3.0 * aspect);
    }
    glMatrixMode(GL_MODELVIEW);
}

DWORD WINAPI createObjects(LPVOID lpParam)
{
    gScanning = true;
    g_currentDirectory = &g_rootDirectory;
    if (!gW.commandLine.empty()) {
        std::wstring path = gW.commandLine;
        if (path.back() != L'\\' && path.back() != L'/') {
            path += L"\\";
        }

        g_directoryScanner.Scan(*g_currentDirectory, path, gW.commandLine);
    } else {
        g_directoryScanner.Scan(*g_currentDirectory, L"c:\\", L"c:");
    }

    gbCreate = true;
    gScanning = false;

    DWORD lTime = GetCurrentTime();
    PostMessage(gW.hWnd, WM_COMPLETE, 0, lTime);

    return 0;
}

DWORD WINAPI deleteObjects()
{
    g_currentDirectory->ClearChildren();
    return 0;
}

GLvoid initializeGL()
{
    glClearColor(.9f, .9f, .9f, 1.f);
    glClearDepth(1.0);
    glEnable(GL_DEPTH_TEST);
    BuildFont();
}

GLvoid drawScene(GLvoid)
{
    glClearColor(1, 1, 1, 0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glPushMatrix();
    //
    glTranslated(0.0, 0.0, -0.9);

    RadialLayout::Paint(*g_currentDirectory, g_radialRenderer, 360.0f, 0, 1, 0, false);
    // todo fix this double call and use vertex buffer

    glPopMatrix();

    if (g_foundDirectory) {

        g_radialRenderer.Repaint(*g_foundDirectory, true);

        const std::string status = W2U(L"current root: '" + g_currentDirectory->FullPath() + L"'");

        if (g_currentDirectory != &g_rootDirectory) {
            g_radialRenderer.StatusMessage(*g_foundDirectory, status.c_str(), "UP");
        } else {
            g_radialRenderer.StatusMessage(*g_foundDirectory, status.c_str(), " ");
        }
    } else {

        const std::string status = W2U(L"current root: '" + g_currentDirectory->FullPath() + L"'");

        g_radialRenderer.StatusMessage(*g_currentDirectory, status.c_str(), " ");
    }

    SWAPBUFFERS;
}

GLvoid glPrint(const char* fmt, ...) // Custom GL "Print" Routine
{
    char text[256]; // Holds Our String
    va_list ap;     // Pointer To List Of Arguments

    if (fmt == NULL) { // If There's No Text
        return;        // Do Nothing
    }

    va_start(ap, fmt);                      // Parses The String For Variables
    vsnprintf(text, sizeof(text), fmt, ap); // And Converts Symbols To Actual Numbers
    va_end(ap);                             // Results Are Stored In Text

    glPushAttrib(GL_LIST_BIT);                                               // Pushes The Display List Bits
    glListBase(base - 32);                                                   // Sets The Base Character to 32
    glCallLists(static_cast<GLsizei>(strlen(text)), GL_UNSIGNED_BYTE, text); // Draws The Display List Text
    glPopAttrib();                                                           // Pops The Display List Bits
}

// DEBUG FUNCTIONS
// ---------------

void mb_log(const char* sL)
{
    /*
    FILE *f;
    f=fopen("c:\\easylog.txt","a+");
    fprintf(f,sL);
    fclose(f);*/
}
