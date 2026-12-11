#pragma once

#include <string>
#include <vector>

struct StartupRootResult {
    bool shouldOpenPicker;
    bool watchEnabled = true;
    std::wstring root;
    std::wstring warning;
};

struct ParsedCommandLine {
    bool watchEnabled = true;
    std::vector<std::wstring> scanRoots;
    std::wstring warning;
};

ParsedCommandLine ParseCommandLine();
StartupRootResult ResolveStartupRoot();
