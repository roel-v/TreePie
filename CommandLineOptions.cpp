#include "CommandLineOptions.h"

#include "PathUtils.h"

#include <windows.h>
#include <shellapi.h>

#include <boost/program_options.hpp>

ParsedCommandLine ParseCommandLine()
{
    namespace po = boost::program_options;

    ParsedCommandLine result = {};
    int argumentCount = 0;
    LPWSTR* arguments = CommandLineToArgvW(GetCommandLineW(), &argumentCount);
    if (!arguments) {
        result.warning = L"Could not parse command line.";
        return result;
    }

    std::vector<std::wstring> tokens;
    tokens.reserve(argumentCount > 1 ? argumentCount - 1 : 0);
    for (int index = 1; index < argumentCount; ++index) {
        tokens.push_back(arguments[index]);
    }

    LocalFree(arguments);

    po::options_description options("TreePie options");
    options.add_options()("watch", "enable filesystem watch mode (default)")("no-watch", "start with filesystem watch disabled")(
        "scan-root", po::wvalue<std::vector<std::wstring>>(), "directory to scan");

    po::positional_options_description positional;
    positional.add("scan-root", -1);

    try {
        po::variables_map parsed;
        po::store(po::wcommand_line_parser(tokens).options(options).positional(positional).run(), parsed);
        po::notify(parsed);

        if (parsed.count("scan-root") != 0) {
            result.scanRoots = parsed["scan-root"].as<std::vector<std::wstring>>();
        }
        result.watchEnabled = parsed.count("no-watch") == 0;
    } catch (const po::error&) {
        result.warning = L"Invalid command line; choose a folder to scan.";
    }

    return result;
}

StartupRootResult ResolveStartupRoot()
{
    StartupRootResult result = {};
    result.shouldOpenPicker = true;

    const ParsedCommandLine parsed = ParseCommandLine();
    if (!parsed.warning.empty()) {
        result.warning = parsed.warning;
        return result;
    }
    result.watchEnabled = parsed.watchEnabled;

    if (parsed.scanRoots.empty()) {
        return result;
    }

    if (parsed.scanRoots.size() > 1) {
        result.warning = L"Multiple scan roots are not supported; choose one folder to scan.";
        return result;
    }

    const std::wstring normalizedRoot = NormalizeRootPath(parsed.scanRoots.front());
    if (!IsExistingDirectory(normalizedRoot)) {
        result.warning = L"Scan root does not exist or is not a directory; choose a folder to scan.";
        return result;
    }

    result.shouldOpenPicker = false;
    result.root = normalizedRoot;
    return result;
}
