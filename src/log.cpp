#include "log.h"

#include <windows.h>

#include <string>

namespace {

std::string to_utf8(const std::wstring& value) {
    if (value.empty()) {
        return {};
    }
    int needed = WideCharToMultiByte(CP_UTF8, 0, value.c_str(), static_cast<int>(value.size()),
                                     nullptr, 0, nullptr, nullptr);
    if (needed <= 0) {
        return {};
    }
    std::string output(static_cast<size_t>(needed), '\0');
    WideCharToMultiByte(CP_UTF8, 0, value.c_str(), static_cast<int>(value.size()),
                        output.data(), needed, nullptr, nullptr);
    return output;
}

}  // namespace

std::wstring log_path() {
    wchar_t temp_path[MAX_PATH]{};
    DWORD length = GetTempPathW(MAX_PATH, temp_path);
    std::wstring directory = length > 0 ? std::wstring(temp_path, length) : L".\\";
    directory += L"Updater";
    CreateDirectoryW(directory.c_str(), nullptr);
    return directory + L"\\updater.log";
}

void log_line(const std::wstring& message) {
    SYSTEMTIME time{};
    GetLocalTime(&time);

    HANDLE file = CreateFileW(log_path().c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr,
                              OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return;
    }

    wchar_t prefix[64]{};
    wsprintfW(prefix, L"[%04u-%02u-%02u %02u:%02u:%02u] ",
              time.wYear, time.wMonth, time.wDay, time.wHour, time.wMinute, time.wSecond);
    std::string line = to_utf8(std::wstring(prefix) + message + L"\r\n");
    DWORD written = 0;
    WriteFile(file, line.data(), static_cast<DWORD>(line.size()), &written, nullptr);
    CloseHandle(file);
}
