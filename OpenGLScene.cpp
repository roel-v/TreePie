#include "OpenGLScene.h"

#include "OpenGLText.h"
#include "RadialLayout.h"
#include "Utf8.h"

#include <windows.h>
#include <GL/gl.h>

bool DrawSplash();

namespace {
const double SPLASH_CENTER_X = 14.3851289749145;
const double SPLASH_CENTER_Y = -0.5;
const double SPLASH_CENTER_Z = 2.91845142841339;
const GLfloat SPLASH_ROTATION_DEGREES = -45.0f;
} // namespace

void DrawTreePieStartupScreen(TreePieApp& app, const std::wstring& watchStatus)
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
    glPrintCentered(app.window.hDC, app.projectionWidth, 1.2f, "working ");

    if (!app.window.commandLine.empty()) {
        const std::string commandLine = W2U(app.window.commandLine);
        glPrintCentered(app.window.hDC, app.projectionWidth, 1.0f, commandLine.c_str());
    }
    if (!app.scanStatus.empty()) {
        const std::string scanStatus = W2U(app.scanStatus);
        glPrintCentered(app.window.hDC, app.projectionWidth, 0.8f, scanStatus.c_str());
    }
    if (!watchStatus.empty()) {
        const std::string watchStatusUtf8 = W2U(watchStatus);
        glPrintCentered(app.window.hDC, app.projectionWidth, 0.6f, watchStatusUtf8.c_str());
    }
    glPopMatrix();
    glFlush();

    SwapBuffers(app.window.hDC);
}

void DrawTreePieScene(TreePieApp& app, const std::wstring& statusText)
{
    DirectoryNode* rootDirectory = app.directoryModel.Root();
    if (!app.currentDirectory) {
        app.currentDirectory = rootDirectory;
    }
    if (!app.currentDirectory) {
        return;
    }

    glClearColor(1, 1, 1, 0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glPushMatrix();
    glTranslated(0.0, 0.0, -0.9);

    RadialLayout::Paint(*app.currentDirectory, app.radialRenderer, 360.0f, 0, 1, 0, false);

    glPopMatrix();

    const std::string status = W2U(statusText);
    if (app.foundDirectory) {
        app.radialRenderer.Repaint(*app.foundDirectory, true);

        if (app.currentDirectory != rootDirectory) {
            app.radialRenderer.StatusMessage(*app.foundDirectory, status.c_str(), "UP");
        } else {
            app.radialRenderer.StatusMessage(*app.foundDirectory, status.c_str(), " ");
        }
    } else {
        app.radialRenderer.StatusMessage(*app.currentDirectory, status.c_str(), " ");
    }

    SwapBuffers(app.window.hDC);
}
