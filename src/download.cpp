#include "download.h"

#include "download_metadata.h"
#include "download_plan.h"
#include "log.h"

#include <windows.h>
#include <winhttp.h>

#include <array>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cwchar>
#include <exception>
#include <thread>
#include <string>
#include <vector>

namespace {

constexpr int MaxDownloadThreads = 4;
constexpr std::uint64_t UnknownTotalSize = 0;

struct UrlParts {
    bool https = false;
    std::wstring host;
    INTERNET_PORT port = 0;
    std::wstring path;
};

struct RangeProbe {
    bool supported = false;
    std::uint64_t total_size = 0;
    std::wstring content_disposition;
};

struct DownloadSession {
    std::wstring temp_directory;
    std::wstring id;
};

struct DownloadProgress {
    std::atomic<unsigned long long> downloaded{0};
    std::atomic<bool> cancel_requested{false};
    std::atomic<bool> failed{false};
    std::atomic<bool> completed{false};
};

struct InternetHandle {
    HINTERNET value = nullptr;
    void close() {
        HINTERNET handle = value;
        value = nullptr;
        if (handle) {
            WinHttpCloseHandle(handle);
        }
    }
    ~InternetHandle() {
        close();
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

bool create_request(const UrlParts& parts,
                    int timeout_seconds,
                    InternetHandle& session,
                    InternetHandle& connect,
                    InternetHandle& request,
                    const wchar_t* method) {
    session.value = WinHttpOpen(L"LightweightUpdater/1.0",
                                WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                WINHTTP_NO_PROXY_NAME,
                                WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session.value) {
        return false;
    }

    int timeout_ms = timeout_seconds * 1000;
    WinHttpSetTimeouts(session.value, timeout_ms, timeout_ms, timeout_ms, timeout_ms);

    connect.value = WinHttpConnect(session.value, parts.host.c_str(), parts.port, 0);
    if (!connect.value) {
        return false;
    }

    DWORD flags = parts.https ? WINHTTP_FLAG_SECURE : 0;
    request.value = WinHttpOpenRequest(connect.value, method, parts.path.c_str(),
                                       nullptr, WINHTTP_NO_REFERER,
                                       WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
    return request.value != nullptr;
}

bool query_status_code(HINTERNET request, DWORD& status_code) {
    DWORD status_size = sizeof(status_code);
    return WinHttpQueryHeaders(request,
                               WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                               WINHTTP_HEADER_NAME_BY_INDEX, &status_code, &status_size,
                               WINHTTP_NO_HEADER_INDEX);
}

std::uint64_t parse_content_range_total(const wchar_t* value) {
    const wchar_t* slash = wcsrchr(value, L'/');
    if (!slash || slash[1] == L'*') {
        return 0;
    }
    return _wtoi64(slash + 1);
}

std::uint64_t query_content_length(HINTERNET request) {
    wchar_t length_text[64]{};
    DWORD length_size = sizeof(length_text);
    if (WinHttpQueryHeaders(request, WINHTTP_QUERY_CONTENT_LENGTH,
                            WINHTTP_HEADER_NAME_BY_INDEX, length_text, &length_size,
                            WINHTTP_NO_HEADER_INDEX)) {
        return _wtoi64(length_text);
    }
    return 0;
}

std::wstring query_header_text(HINTERNET request, DWORD header) {
    DWORD size = 0;
    WinHttpQueryHeaders(request, header, WINHTTP_HEADER_NAME_BY_INDEX, nullptr, &size,
                        WINHTTP_NO_HEADER_INDEX);
    if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || size == 0) {
        return L"";
    }
    std::wstring value(size / sizeof(wchar_t), L'\0');
    if (!WinHttpQueryHeaders(request, header, WINHTTP_HEADER_NAME_BY_INDEX, value.data(), &size,
                             WINHTTP_NO_HEADER_INDEX)) {
        return L"";
    }
    while (!value.empty() && value.back() == L'\0') {
        value.pop_back();
    }
    return value;
}

RangeProbe probe_range_support(const UrlParts& parts, int timeout_seconds) {
    RangeProbe probe;
    InternetHandle session;
    InternetHandle connect;
    InternetHandle request;
    if (!create_request(parts, timeout_seconds, session, connect, request, L"GET")) {
        return probe;
    }

    const wchar_t range_header[] = L"Range: bytes=0-0\r\n";
    if (!WinHttpSendRequest(request.value, range_header,
                            static_cast<DWORD>(wcslen(range_header)),
                            WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(request.value, nullptr)) {
        return probe;
    }

    DWORD status_code = 0;
    if (!query_status_code(request.value, status_code) || status_code != 206) {
        return probe;
    }

    wchar_t content_range[128]{};
    DWORD content_range_size = sizeof(content_range);
    if (WinHttpQueryHeaders(request.value, WINHTTP_QUERY_CONTENT_RANGE,
                            WINHTTP_HEADER_NAME_BY_INDEX, content_range, &content_range_size,
                            WINHTTP_NO_HEADER_INDEX)) {
        probe.total_size = parse_content_range_total(content_range);
    }
    probe.content_disposition = query_header_text(request.value, WINHTTP_QUERY_CONTENT_DISPOSITION);
    probe.supported = probe.total_size > 0;
    return probe;
}

std::wstring updater_temp_directory() {
    wchar_t temp_path[MAX_PATH]{};
    DWORD length = GetTempPathW(MAX_PATH, temp_path);
    std::wstring directory = length > 0 ? std::wstring(temp_path, length) : L".\\";
    directory += L"Updater";
    CreateDirectoryW(directory.c_str(), nullptr);
    return directory;
}

DownloadSession create_download_session() {
    DownloadSession session;
    session.temp_directory = updater_temp_directory();
    LARGE_INTEGER counter{};
    QueryPerformanceCounter(&counter);
    session.id = std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(counter.QuadPart);
    return session;
}

std::wstring part_path_for_index(const DownloadSession& session, int index) {
    return build_part_path(session.temp_directory, session.id, index);
}

void cleanup_parts(const DownloadSession& session, const std::vector<DownloadPart>& parts) {
    for (const auto& part : parts) {
        DeleteFileW(part_path_for_index(session, part.index).c_str());
    }
}

bool append_file_to_output(const std::wstring& part_path, HANDLE output) {
    FileHandle input{CreateFileW(part_path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                                 OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)};
    if (input.value == INVALID_HANDLE_VALUE) {
        return false;
    }

    std::array<char, 64 * 1024> buffer{};
    while (true) {
        DWORD read = 0;
        if (!ReadFile(input.value, buffer.data(), static_cast<DWORD>(buffer.size()), &read, nullptr)) {
            return false;
        }
        if (read == 0) {
            return true;
        }
        DWORD written = 0;
        if (!WriteFile(output, buffer.data(), read, &written, nullptr) || written != read) {
            return false;
        }
    }
}

bool merge_parts(const DownloadSession& session,
                 const std::vector<DownloadPart>& parts,
                 const std::wstring& output_path) {
    FileHandle output{CreateFileW(output_path.c_str(), GENERIC_WRITE, 0, nullptr,
                                  CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr)};
    if (output.value == INVALID_HANDLE_VALUE) {
        return false;
    }

    for (const auto& part : parts) {
        if (!append_file_to_output(part_path_for_index(session, part.index), output.value)) {
            return false;
        }
    }
    return true;
}

bool download_range(const UrlParts& parts,
                    const DownloadSession& download_session,
                    const DownloadPart& part,
                    int timeout_seconds,
                    std::atomic<unsigned long long>& downloaded,
                    std::atomic<int>& completed_parts,
                    std::atomic<bool>& failed) {
    InternetHandle http_session;
    InternetHandle connect;
    InternetHandle request;
    if (!create_request(parts, timeout_seconds, http_session, connect, request, L"GET")) {
        failed = true;
        return false;
    }

    wchar_t header[128]{};
    swprintf(header, 128, L"Range: bytes=%llu-%llu\r\n",
             static_cast<unsigned long long>(part.start),
             static_cast<unsigned long long>(part.end));

    if (!WinHttpSendRequest(request.value, header, static_cast<DWORD>(wcslen(header)),
                            WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(request.value, nullptr)) {
        failed = true;
        return false;
    }

    DWORD status_code = 0;
    if (!query_status_code(request.value, status_code) || status_code != 206) {
        failed = true;
        return false;
    }

    FileHandle output{CreateFileW(part_path_for_index(download_session, part.index).c_str(), GENERIC_WRITE, 0, nullptr,
                                  CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr)};
    if (output.value == INVALID_HANDLE_VALUE) {
        failed = true;
        return false;
    }

    std::array<char, 64 * 1024> buffer{};
    unsigned long long expected = part.end - part.start + 1;
    unsigned long long part_downloaded = 0;
    while (!failed.load() && part_downloaded < expected) {
        DWORD available = 0;
        if (!WinHttpQueryDataAvailable(request.value, &available)) {
            failed = true;
            return false;
        }
        if (available == 0) {
            break;
        }
        while (available > 0 && !failed.load() && part_downloaded < expected) {
            DWORD remaining = static_cast<DWORD>(std::min<unsigned long long>(
                available, expected - part_downloaded));
            DWORD chunk = std::min<DWORD>(remaining, static_cast<DWORD>(buffer.size()));
            DWORD read = 0;
            if (!WinHttpReadData(request.value, buffer.data(), chunk, &read)) {
                failed = true;
                return false;
            }
            if (read == 0) {
                break;
            }
            DWORD written = 0;
            if (!WriteFile(output.value, buffer.data(), read, &written, nullptr) || written != read) {
                failed = true;
                return false;
            }
            part_downloaded += read;
            downloaded += read;
            available -= read;
        }
    }

    if (failed.load() || part_downloaded != expected) {
        failed = true;
        return false;
    }
    ++completed_parts;
    return true;
}

DownloadResult download_file_single_threaded(const UrlParts& parts,
                                             const std::wstring& original_url,
                                             const std::wstring& target_path,
                                             const std::wstring& output_path,
                                             int timeout_seconds,
                                             ProgressUi& ui,
                                             std::uint64_t known_total_size) {
    ui.set_status(L"正在下载...");

    InternetHandle session;
    InternetHandle connect;
    InternetHandle request;
    if (!create_request(parts, timeout_seconds, session, connect, request, L"GET")) {
        log_line(L"下载失败：创建请求失败");
        return {};
    }

    if (!WinHttpSendRequest(request.value, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                            WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(request.value, nullptr)) {
        log_line(L"下载失败：请求失败");
        return {};
    }

    DWORD status_code = 0;
    if (!query_status_code(request.value, status_code) || status_code < 200 || status_code >= 300) {
        log_line(L"下载失败：HTTP 状态码异常");
        return {};
    }

    std::uint64_t total_size = known_total_size != UnknownTotalSize
        ? known_total_size
        : query_content_length(request.value);
    std::wstring file_name = resolve_download_file_name(
        query_header_text(request.value, WINHTTP_QUERY_CONTENT_DISPOSITION),
        original_url, target_path);
    ui.set_file_info(file_name, total_size);

    FileHandle output{CreateFileW(output_path.c_str(), GENERIC_WRITE, 0, nullptr,
                                  CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr)};
    if (output.value == INVALID_HANDLE_VALUE) {
        log_line(L"下载失败：无法写入临时文件");
        return {};
    }

    DownloadProgress progress;
    std::array<char, 64 * 1024> buffer{};
    HINTERNET request_handle = request.value;
    std::thread worker([&]() {
        try {
            unsigned long long downloaded = 0;
            while (!progress.cancel_requested.load()) {
                DWORD available = 0;
                if (!WinHttpQueryDataAvailable(request_handle, &available)) {
                    log_line(L"下载失败：查询数据失败");
                    progress.failed = true;
                    return;
                }
                if (available == 0) {
                    break;
                }

                while (available > 0 && !progress.cancel_requested.load()) {
                    DWORD chunk = std::min<DWORD>(available, static_cast<DWORD>(buffer.size()));
                    DWORD read = 0;
                    if (!WinHttpReadData(request_handle, buffer.data(), chunk, &read)) {
                        log_line(L"下载失败：读取数据失败");
                        progress.failed = true;
                        return;
                    }
                    if (read == 0) {
                        break;
                    }
                    DWORD written = 0;
                    if (!WriteFile(output.value, buffer.data(), read, &written, nullptr) || written != read) {
                        log_line(L"下载失败：写入临时文件失败");
                        progress.failed = true;
                        return;
                    }
                    downloaded += read;
                    progress.downloaded = downloaded;
                    available -= read;
                }
            }

            progress.completed = !progress.cancel_requested.load();
        } catch (const std::exception&) {
            progress.failed = true;
        }
    });

    while (!progress.completed.load() && !progress.failed.load()) {
        if (ui.cancelled()) {
            progress.cancel_requested = true;
            request.close();
            break;
        }
        ui.set_download_stats(progress.downloaded.load(), total_size);
        Sleep(100);
    }

    if (ui.cancelled()) {
        progress.cancel_requested = true;
        request.close();
    }

    if (worker.joinable()) {
        worker.join();
    }

    if (progress.cancel_requested.load()) {
        log_line(L"下载取消");
        return {};
    }
    if (progress.failed.load()) {
        return {};
    }

    ui.set_progress(100);
    ui.set_download_stats(progress.downloaded.load(), total_size);
    log_line(L"单线程下载完成");
    return {true, file_name};
}

DownloadResult download_file_multithreaded(const UrlParts& parts,
                                           const std::wstring& resolved_file_name,
                                           const std::wstring& output_path,
                                           int timeout_seconds,
                                           ProgressUi& ui,
                                           std::uint64_t total_size) {
    auto download_parts = split_download_parts(total_size, MaxDownloadThreads);
    if (download_parts.empty()) {
        return {};
    }

    DownloadSession session = create_download_session();
    cleanup_parts(session, download_parts);
    DeleteFileW(output_path.c_str());

    std::atomic<unsigned long long> downloaded{0};
    std::atomic<int> completed_parts{0};
    std::atomic<bool> failed{false};
    std::vector<std::thread> threads;
    threads.reserve(download_parts.size());

    ui.set_status(L"正在多线程下载...");
    ui.set_file_info(resolved_file_name, total_size);
    for (const auto& part : download_parts) {
        threads.emplace_back([&, part]() {
            download_range(parts, session, part, timeout_seconds, downloaded, completed_parts, failed);
        });
    }

    while (!failed.load() && !ui.cancelled() &&
           completed_parts.load() < static_cast<int>(download_parts.size())) {
        ui.set_download_stats(downloaded.load(), total_size);
        Sleep(100);
    }

    if (ui.cancelled()) {
        failed = true;
    }

    for (auto& thread : threads) {
        if (thread.joinable()) {
            thread.join();
        }
    }

    if (failed.load()) {
        cleanup_parts(session, download_parts);
        log_line(L"多线程下载失败");
        return {};
    }

    ui.set_status(L"正在合并分片...");
    if (!merge_parts(session, download_parts, output_path)) {
        cleanup_parts(session, download_parts);
        DeleteFileW(output_path.c_str());
        log_line(L"分片合并失败");
        return {};
    }

    cleanup_parts(session, download_parts);
    ui.set_progress(100);
    ui.set_download_stats(total_size, total_size);
    log_line(L"多线程下载完成");
    return {true, resolved_file_name};
}

}  // namespace

DownloadResult download_file(const std::wstring& url,
                             const std::wstring& target_path,
                             const std::wstring& output_path,
                             int timeout_seconds,
                             ProgressUi& ui) {
    UrlParts parts;
    if (!parse_url(url, parts)) {
        log_line(L"下载失败：URL 无效");
        return {};
    }

    ui.set_status(L"连接服务器...");
    RangeProbe probe = probe_range_support(parts, timeout_seconds);
    if (should_use_multithreaded_download(probe.supported, probe.total_size)) {
        log_line(L"启用多线程下载，总大小：" + std::to_wstring(probe.total_size));
        return download_file_multithreaded(parts,
                                           resolve_download_file_name(probe.content_disposition,
                                                                      url, target_path),
                                           output_path, timeout_seconds, ui, probe.total_size);
    }

    log_line(L"使用单线程下载");
    return download_file_single_threaded(parts, url, target_path, output_path, timeout_seconds, ui,
                                         UnknownTotalSize);
}
