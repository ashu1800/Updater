#include "download.h"

#include "log.h"

#include <windows.h>
#include <winhttp.h>

#include <array>
#include <algorithm>
#include <string>
#include <vector>

namespace {

struct UrlParts {
    bool https = false;
    std::wstring host;
    INTERNET_PORT port = 0;
    std::wstring path;
};

struct InternetHandle {
    HINTERNET value = nullptr;
    ~InternetHandle() {
        if (value) {
            WinHttpCloseHandle(value);
        }
    }
};

struct FileHandle {
    HANDLE value = INVALID_HANDLE_VALUE;
    ~FileHandle() {
        if (value != INVALID_HANDLE_VALUE) {
            CloseHandle(value);
        }
    }
};

bool parse_url(const std::wstring& url, UrlParts& parts) {
    URL_COMPONENTS components{};
    components.dwStructSize = sizeof(components);
    components.dwSchemeLength = static_cast<DWORD>(-1);
    components.dwHostNameLength = static_cast<DWORD>(-1);
    components.dwUrlPathLength = static_cast<DWORD>(-1);
    components.dwExtraInfoLength = static_cast<DWORD>(-1);

    if (!WinHttpCrackUrl(url.c_str(), static_cast<DWORD>(url.size()), 0, &components)) {
        return false;
    }

    parts.https = components.nScheme == INTERNET_SCHEME_HTTPS;
    parts.host.assign(components.lpszHostName, components.dwHostNameLength);
    parts.port = components.nPort;
    parts.path.assign(components.lpszUrlPath, components.dwUrlPathLength);
    if (components.dwExtraInfoLength > 0) {
        parts.path.append(components.lpszExtraInfo, components.dwExtraInfoLength);
    }
    if (parts.path.empty()) {
        parts.path = L"/";
    }
    return components.nScheme == INTERNET_SCHEME_HTTP || components.nScheme == INTERNET_SCHEME_HTTPS;
}

}  // namespace

bool download_file(const std::wstring& url,
                   const std::wstring& output_path,
                   int timeout_seconds,
                   ProgressUi& ui) {
    UrlParts parts;
    if (!parse_url(url, parts)) {
        log_line(L"下载失败：URL 无效");
        return false;
    }

    ui.set_status(L"连接服务器...");
    InternetHandle session{WinHttpOpen(L"LightweightUpdater/1.0",
                                       WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                       WINHTTP_NO_PROXY_NAME,
                                       WINHTTP_NO_PROXY_BYPASS, 0)};
    if (!session.value) {
        log_line(L"下载失败：WinHttpOpen 失败");
        return false;
    }

    int timeout_ms = timeout_seconds * 1000;
    WinHttpSetTimeouts(session.value, timeout_ms, timeout_ms, timeout_ms, timeout_ms);

    InternetHandle connect{WinHttpConnect(session.value, parts.host.c_str(), parts.port, 0)};
    if (!connect.value) {
        log_line(L"下载失败：WinHttpConnect 失败");
        return false;
    }

    DWORD flags = parts.https ? WINHTTP_FLAG_SECURE : 0;
    InternetHandle request{WinHttpOpenRequest(connect.value, L"GET", parts.path.c_str(),
                                             nullptr, WINHTTP_NO_REFERER,
                                             WINHTTP_DEFAULT_ACCEPT_TYPES, flags)};
    if (!request.value) {
        log_line(L"下载失败：WinHttpOpenRequest 失败");
        return false;
    }

    ui.set_status(L"正在下载...");
    if (!WinHttpSendRequest(request.value, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                            WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(request.value, nullptr)) {
        log_line(L"下载失败：请求失败");
        return false;
    }

    DWORD status_code = 0;
    DWORD status_size = sizeof(status_code);
    WinHttpQueryHeaders(request.value,
                        WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &status_code, &status_size,
                        WINHTTP_NO_HEADER_INDEX);
    if (status_code < 200 || status_code >= 300) {
        log_line(L"下载失败：HTTP 状态码异常");
        return false;
    }

    unsigned long long total_size = 0;
    wchar_t length_text[64]{};
    DWORD length_size = sizeof(length_text);
    if (WinHttpQueryHeaders(request.value, WINHTTP_QUERY_CONTENT_LENGTH,
                            WINHTTP_HEADER_NAME_BY_INDEX, length_text, &length_size,
                            WINHTTP_NO_HEADER_INDEX)) {
        total_size = _wtoi64(length_text);
    }

    FileHandle output{CreateFileW(output_path.c_str(), GENERIC_WRITE, 0, nullptr,
                                  CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr)};
    if (output.value == INVALID_HANDLE_VALUE) {
        log_line(L"下载失败：无法写入临时文件");
        return false;
    }

    std::array<char, 64 * 1024> buffer{};
    unsigned long long downloaded = 0;
    while (!ui.cancelled()) {
        DWORD available = 0;
        if (!WinHttpQueryDataAvailable(request.value, &available)) {
            log_line(L"下载失败：查询数据失败");
            return false;
        }
        if (available == 0) {
            break;
        }

        while (available > 0 && !ui.cancelled()) {
            DWORD chunk = std::min<DWORD>(available, static_cast<DWORD>(buffer.size()));
            DWORD read = 0;
            if (!WinHttpReadData(request.value, buffer.data(), chunk, &read)) {
                log_line(L"下载失败：读取数据失败");
                return false;
            }
            if (read == 0) {
                break;
            }
            DWORD written = 0;
            if (!WriteFile(output.value, buffer.data(), read, &written, nullptr) || written != read) {
                log_line(L"下载失败：写入临时文件失败");
                return false;
            }
            downloaded += read;
            available -= read;
            if (total_size > 0) {
                ui.set_progress(static_cast<int>((downloaded * 100) / total_size));
            }
        }
    }

    if (ui.cancelled()) {
        log_line(L"下载取消");
        return false;
    }

    ui.set_progress(100);
    log_line(L"下载完成");
    return true;
}
