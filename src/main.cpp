#include "args.h"
#include "download.h"
#include "download_metadata.h"
#include "file_ops.h"
#include "hash.h"
#include "log.h"
#include "ui.h"
#include "ui_format.h"

#include <windows.h>
#include <shellapi.h>

#include <exception>

namespace {

bool test_no_ui_enabled() {
    wchar_t value[8]{};
    DWORD length = GetEnvironmentVariableW(L"UPDATER_TEST_NO_UI", value, 8);
    return length > 0 && wcscmp(value, L"1") == 0;
}

bool abort_if_cancelled(ProgressUi& ui, const std::wstring& download_path) {
    ui.pump();
    if (!ui.cancelled()) {
        return false;
    }
    log_line(L"更新已取消");
    DeleteFileW(download_path.c_str());
    return true;
}

void show_help(const std::wstring& text) {
    HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    if (output && output != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        DWORD mode = 0;
        if (GetConsoleMode(output, &mode)) {
            WriteConsoleW(output, text.c_str(), static_cast<DWORD>(text.size()), &written, nullptr);
            WriteConsoleW(output, L"\r\n", 2, &written, nullptr);
            return;
        }

        int needed = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()),
                                         nullptr, 0, nullptr, nullptr);
        if (needed > 0) {
            std::string utf8(static_cast<size_t>(needed), '\0');
            WideCharToMultiByte(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()),
                                utf8.data(), needed, nullptr, nullptr);
            WriteFile(output, utf8.data(), static_cast<DWORD>(utf8.size()), &written, nullptr);
            WriteFile(output, "\r\n", 2, &written, nullptr);
            return;
        }
    }

    if (AttachConsole(ATTACH_PARENT_PROCESS)) {
        output = GetStdHandle(STD_OUTPUT_HANDLE);
        if (output && output != INVALID_HANDLE_VALUE) {
            DWORD written = 0;
            WriteConsoleW(output, text.c_str(), static_cast<DWORD>(text.size()), &written, nullptr);
            WriteConsoleW(output, L"\r\n", 2, &written, nullptr);
            FreeConsole();
            return;
        }
        FreeConsole();
        return;
    }
    MessageBoxW(nullptr, text.c_str(), L"更新器帮助", MB_ICONINFORMATION);
}

}  // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) {
        return static_cast<int>(ExitCode::InvalidArguments);
    }

    ParseResult parsed = parse_arguments(argc, argv);
    LocalFree(argv);

    bool no_ui = test_no_ui_enabled();

    if (parsed.options.help) {
        show_help(help_text());
        return static_cast<int>(ExitCode::Success);
    }

    if (!parsed.ok) {
        log_line(L"参数错误：" + parsed.error);
        if (!no_ui) {
            MessageBoxW(nullptr, parsed.error.c_str(), L"更新器", MB_ICONERROR);
        }
        return static_cast<int>(parsed.exit_code);
    }

    UpdaterOptions options = parsed.options;
    log_line(L"更新开始：" + options.target);

    ElevationResult elevation = ensure_admin_or_relaunch(options);
    if (!elevation.should_continue) {
        return static_cast<int>(elevation.exit_code);
    }

    ProgressUi ui(options.title);
    if (!no_ui && !ui.create()) {
        log_line(L"进度窗口创建失败，继续执行更新");
    }
    ui.set_file_info(extract_file_name(options.target), 0);

    std::wstring download_path = temp_download_path();
    DeleteFileW(download_path.c_str());

    DownloadResult download_result = download_file(options.url, options.target, download_path,
                                                  options.timeout_seconds, ui);
    if (!download_result.ok) {
        DeleteFileW(download_path.c_str());
        return static_cast<int>(ExitCode::DownloadFailed);
    }
    std::wstring effective_target = target_path_with_download_file_name(options.target,
                                                                        download_result.file_name);
    if (effective_target != options.target) {
        log_line(L"目标文件名更新为：" + effective_target);
        options.target = effective_target;
        if (options.launch == parsed.options.target) {
            options.launch = effective_target;
        }
    }
    if (abort_if_cancelled(ui, download_path)) {
        return static_cast<int>(ExitCode::DownloadFailed);
    }

    ui.set_status(L"正在校验文件...");
    try {
        if (!options.sha256.empty() && sha256_file_hex(download_path) != options.sha256) {
            log_line(L"SHA256 校验失败");
            DeleteFileW(download_path.c_str());
            return static_cast<int>(ExitCode::HashMismatch);
        }
        if (!options.md5.empty() && md5_file_hex(download_path) != options.md5) {
            log_line(L"MD5 校验失败");
            DeleteFileW(download_path.c_str());
            return static_cast<int>(ExitCode::HashMismatch);
        }
    } catch (const std::exception&) {
        log_line(L"文件校验计算失败");
        DeleteFileW(download_path.c_str());
        return static_cast<int>(ExitCode::HashMismatch);
    }
    log_line(L"文件校验通过");
    if (abort_if_cancelled(ui, download_path)) {
        return static_cast<int>(ExitCode::DownloadFailed);
    }

    ExitCode replace_code = replace_target(download_path, options.target, ui);
    if (replace_code != ExitCode::Success) {
        DeleteFileW(download_path.c_str());
        return static_cast<int>(replace_code);
    }

    ui.set_status(L"正在启动新版本...");
    ExitCode launch_code = launch_target(options.launch, options.launch_args);
    if (launch_code != ExitCode::Success) {
        return static_cast<int>(launch_code);
    }

    ui.set_status(L"更新完成");
    ui.set_progress(100);
    if (!no_ui) {
        Sleep(700);
    }
    return static_cast<int>(ExitCode::Success);
}
