#include "file_ops.h"

#include "log.h"

#include <windows.h>
#include <shellapi.h>

namespace {

bool needs_elevation_for_write(const std::wstring& path) {
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        DWORD error = GetLastError();
        return error == ERROR_ACCESS_DENIED;
    }
    CloseHandle(file);
    return false;
}

std::wstring backup_path(const std::wstring& target_path) {
    return target_path + L".bak";
}

}  // namespace

std::wstring temp_download_path() {
    wchar_t temp_path[MAX_PATH]{};
    DWORD length = GetTempPathW(MAX_PATH, temp_path);
    std::wstring directory = length > 0 ? std::wstring(temp_path, length) : L".\\";
    directory += L"Updater";
    CreateDirectoryW(directory.c_str(), nullptr);
    return directory + L"\\download.tmp";
}

bool ensure_admin_or_relaunch(const UpdaterOptions& options) {
    if (options.elevated_child || !needs_elevation_for_write(options.target)) {
        return true;
    }

    wchar_t exe_path[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exe_path, MAX_PATH);
    std::wstring arguments = build_argument_string(options, true);

    SHELLEXECUTEINFOW execute{};
    execute.cbSize = sizeof(execute);
    execute.fMask = SEE_MASK_NOCLOSEPROCESS;
    execute.lpVerb = L"runas";
    execute.lpFile = exe_path;
    execute.lpParameters = arguments.c_str();
    execute.nShow = SW_SHOWNORMAL;

    if (!ShellExecuteExW(&execute)) {
        log_line(L"提权重启失败");
        return false;
    }
    if (execute.hProcess) {
        CloseHandle(execute.hProcess);
    }
    log_line(L"已请求管理员权限重启");
    return false;
}

ExitCode replace_target(const std::wstring& downloaded_path,
                        const std::wstring& target_path,
                        ProgressUi& ui) {
    ui.set_status(L"正在备份旧版本...");
    std::wstring backup = backup_path(target_path);
    DeleteFileW(backup.c_str());

    for (int attempt = 0; attempt < 30; ++attempt) {
        if (MoveFileExW(target_path.c_str(), backup.c_str(), MOVEFILE_REPLACE_EXISTING)) {
            break;
        }
        DWORD error = GetLastError();
        if (error == ERROR_SHARING_VIOLATION || error == ERROR_ACCESS_DENIED) {
            ui.set_status(L"等待目标程序退出...");
            Sleep(1000);
            ui.pump();
            if (ui.cancelled()) {
                return ExitCode::TargetBusy;
            }
            continue;
        }
        log_line(L"备份旧版本失败");
        return ExitCode::ReplaceFailed;
    }

    if (GetFileAttributesW(backup.c_str()) == INVALID_FILE_ATTRIBUTES) {
        log_line(L"目标程序仍被占用");
        return ExitCode::TargetBusy;
    }

    ui.set_status(L"正在替换新版本...");
    if (!MoveFileExW(downloaded_path.c_str(), target_path.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        MoveFileExW(backup.c_str(), target_path.c_str(), MOVEFILE_REPLACE_EXISTING);
        log_line(L"替换失败，已尝试回滚");
        return ExitCode::ReplaceFailed;
    }

    log_line(L"替换完成");
    return ExitCode::Success;
}

ExitCode launch_target(const std::wstring& launch_path, const std::wstring& args) {
    SHELLEXECUTEINFOW execute{};
    execute.cbSize = sizeof(execute);
    execute.lpFile = launch_path.c_str();
    execute.lpParameters = args.empty() ? nullptr : args.c_str();
    execute.nShow = SW_SHOWNORMAL;

    if (!ShellExecuteExW(&execute)) {
        log_line(L"启动目标程序失败");
        return ExitCode::LaunchFailed;
    }
    log_line(L"已启动目标程序");
    return ExitCode::Success;
}
