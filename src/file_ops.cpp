#include "file_ops.h"

#include "log.h"

#include <windows.h>
#include <shellapi.h>

namespace {

bool split_parent_directory(const std::wstring& path, std::wstring& parent) {
    size_t slash = path.find_last_of(L"\\/");
    if (slash == std::wstring::npos) {
        parent = L".";
        return true;
    }
    if (slash == 0 || (slash == 2 && path[1] == L':')) {
        parent = path.substr(0, slash + 1);
        return true;
    }
    parent = path.substr(0, slash);
    return true;
}

bool directory_allows_create(const std::wstring& target_path) {
    std::wstring parent;
    split_parent_directory(target_path, parent);

    wchar_t temp_name[MAX_PATH]{};
    if (!GetTempFileNameW(parent.c_str(), L"upd", 0, temp_name)) {
        return false;
    }

    HANDLE file = CreateFileW(temp_name, GENERIC_WRITE, 0, nullptr,
                              CREATE_ALWAYS, FILE_ATTRIBUTE_TEMPORARY | FILE_ATTRIBUTE_NORMAL,
                              nullptr);
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }
    DeleteFileW(temp_name);
    return file != INVALID_HANDLE_VALUE;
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

ElevationResult ensure_admin_or_relaunch(const UpdaterOptions& options) {
    if (options.elevated_child || directory_allows_create(options.target)) {
        return {true, ExitCode::Success};
    }

    wchar_t exe_path[MAX_PATH]{};
    if (!GetModuleFileNameW(nullptr, exe_path, MAX_PATH)) {
        log_line(L"获取更新器路径失败");
        return {false, ExitCode::ReplaceFailed};
    }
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
        return {false, ExitCode::ReplaceFailed};
    }

    ExitCode child_exit_code = ExitCode::ReplaceFailed;
    if (execute.hProcess) {
        WaitForSingleObject(execute.hProcess, INFINITE);
        DWORD raw_exit_code = static_cast<DWORD>(ExitCode::ReplaceFailed);
        if (GetExitCodeProcess(execute.hProcess, &raw_exit_code)) {
            child_exit_code = static_cast<ExitCode>(raw_exit_code);
        }
        CloseHandle(execute.hProcess);
    }
    log_line(L"管理员权限子进程已结束");
    return {false, child_exit_code};
}

ExitCode replace_target(const std::wstring& downloaded_path,
                        const std::wstring& target_path,
                        ProgressUi& ui) {
    ui.set_status(L"正在备份旧版本...");
    std::wstring backup = backup_path(target_path);
    DWORD target_attributes = GetFileAttributesW(target_path.c_str());
    bool target_exists = target_attributes != INVALID_FILE_ATTRIBUTES;

    if (target_exists && (target_attributes & FILE_ATTRIBUTE_DIRECTORY)) {
        log_line(L"目标路径是目录，无法替换");
        return ExitCode::ReplaceFailed;
    }

    if (target_exists) {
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
    }

    ui.set_status(L"正在替换新版本...");
    if (!MoveFileExW(downloaded_path.c_str(), target_path.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        if (target_exists) {
            MoveFileExW(backup.c_str(), target_path.c_str(), MOVEFILE_REPLACE_EXISTING);
        }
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
