#pragma once

#include "TreePieApp.h"

#include <string>

void DrawTreePieStartupScreen(TreePieApp& app, const std::wstring& watchStatus);
void DrawTreePieScene(TreePieApp& app, DirectoryNode& current, DirectoryNode* hovered, int w, int h,
                      double scale, const std::wstring& statusText);
