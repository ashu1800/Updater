#include "ui_format.h"

#include <cstdio>

namespace {

std::wstring format_one_decimal(double value, const wchar_t* suffix) {
    wchar_t buffer[64]{};
    swprintf(buffer, 64, L"%.1f %ls", value, suffix);
    return buffer;
}

}  // namespace

std::wstring format_file_size(std::uint64_t bytes) {
    constexpr double KB = 1024.0;
    constexpr double MB = 1024.0 * 1024.0;
    constexpr double GB = 1024.0 * 1024.0 * 1024.0;
    if (bytes < 1024) {
        return std::to_wstring(bytes) + L" B";
    }
    if (bytes < static_cast<std::uint64_t>(MB)) {
        return format_one_decimal(static_cast<double>(bytes) / KB, L"KB");
    }
    if (bytes < static_cast<std::uint64_t>(GB)) {
        return format_one_decimal(static_cast<double>(bytes) / MB, L"MB");
    }
    return format_one_decimal(static_cast<double>(bytes) / GB, L"GB");
}

std::wstring format_download_size_progress(std::uint64_t downloaded, std::uint64_t total_size) {
    std::wstring total = total_size > 0 ? format_file_size(total_size) : L"未知";
    return format_file_size(downloaded) + L" / " + total;
}

std::wstring format_compact_file_size(std::uint64_t bytes) {
    constexpr std::uint64_t KB = 1024;
    constexpr std::uint64_t MB = 1024 * 1024;
    constexpr std::uint64_t GB = 1024 * 1024 * 1024;
    if (bytes < KB) {
        return std::to_wstring(bytes) + L" B";
    }

    const wchar_t* suffix = L"KB";
    std::uint64_t unit = KB;
    if (bytes >= GB) {
        suffix = L"GB";
        unit = GB;
    } else if (bytes >= MB) {
        suffix = L"MB";
        unit = MB;
    }

    std::uint64_t rounded_tenths = (bytes * 10 + unit / 2) / unit;
    std::uint64_t whole = rounded_tenths / 10;
    std::uint64_t decimal = rounded_tenths % 10;
    wchar_t buffer[64]{};
    if (decimal == 0) {
        swprintf(buffer, 64, L"%llu %ls", static_cast<unsigned long long>(whole), suffix);
    } else {
        swprintf(buffer, 64, L"%llu.%llu %ls",
                 static_cast<unsigned long long>(whole),
                 static_cast<unsigned long long>(decimal),
                 suffix);
    }
    return buffer;
}

std::wstring format_compact_download_size_progress(std::uint64_t downloaded, std::uint64_t total_size) {
    std::wstring total = total_size > 0 ? format_compact_file_size(total_size) : L"未知";
    return format_compact_file_size(downloaded) + L" / " + total;
}

std::wstring format_download_speed(double bytes_per_second) {
    constexpr double KB = 1024.0;
    constexpr double MB = 1024.0 * 1024.0;
    if (bytes_per_second < MB) {
        return format_one_decimal(bytes_per_second / KB, L"KB/s");
    }
    return format_one_decimal(bytes_per_second / MB, L"MB/s");
}


std::wstring extract_file_name(const std::wstring& path) {
    size_t slash = path.find_last_of(L"\\/");
    if (slash == std::wstring::npos) {
        return path;
    }
    return path.substr(slash + 1);
}
