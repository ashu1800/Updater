#pragma once

#include <string>

enum class ExitCode : int {
    Success = 0,
    InvalidArguments = 10,
    DownloadFailed = 20,
    HashMismatch = 30,
    TargetBusy = 40,
    ReplaceFailed = 50,
    LaunchFailed = 60,
};

struct ElevationResult {
    bool should_continue = true;
    ExitCode exit_code = ExitCode::Success;
};

struct UpdaterOptions {
    std::wstring url;
    std::wstring sha256;
    std::wstring md5;
    std::wstring target;
    std::wstring launch;
    std::wstring launch_args;
    std::wstring title = L"正在更新";
    int timeout_seconds = 120;
    bool elevated_child = false;
    bool help = false;
};

struct ParseResult {
    bool ok = false;
    ExitCode exit_code = ExitCode::InvalidArguments;
    std::wstring error;
    UpdaterOptions options;
};

ParseResult parse_arguments(int argc, wchar_t** argv);
std::wstring build_argument_string(const UpdaterOptions& options, bool elevated_child);
std::wstring help_text();
