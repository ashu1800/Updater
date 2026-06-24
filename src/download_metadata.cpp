#include "download_metadata.h"

#include "ui_format.h"

#include <windows.h>

#include <cwctype>
#include <string>
#include <vector>

namespace {

bool is_hex(wchar_t ch) {
    return (ch >= L'0' && ch <= L'9') ||
           (ch >= L'a' && ch <= L'f') ||
           (ch >= L'A' && ch <= L'F');
}

int hex_value(wchar_t ch) {
    if (ch >= L'0' && ch <= L'9') {
        return ch - L'0';
    }
    if (ch >= L'a' && ch <= L'f') {
        return ch - L'a' + 10;
    }
    return ch - L'A' + 10;
}

std::wstring trim(std::wstring value) {
    while (!value.empty() && iswspace(value.front())) {
        value.erase(value.begin());
    }
    while (!value.empty() && iswspace(value.back())) {
        value.pop_back();
    }
    return value;
}

std::wstring lowercase(std::wstring value) {
    for (wchar_t& ch : value) {
        ch = static_cast<wchar_t>(towlower(ch));
    }
    return value;
}

std::wstring strip_quotes(std::wstring value) {
    value = trim(value);
    if (value.size() >= 2 && value.front() == L'"' && value.back() == L'"') {
        value = value.substr(1, value.size() - 2);
    }
    return value;
}

std::wstring percent_decode_ascii(const std::wstring& value) {
    std::wstring output;
    output.reserve(value.size());
    for (size_t index = 0; index < value.size(); ++index) {
        if (value[index] == L'%' && index + 2 < value.size() &&
            is_hex(value[index + 1]) && is_hex(value[index + 2])) {
            wchar_t decoded = static_cast<wchar_t>((hex_value(value[index + 1]) << 4) |
                                                   hex_value(value[index + 2]));
            output.push_back(decoded);
            index += 2;
        } else {
            output.push_back(value[index]);
        }
    }
    return output;
}

std::wstring utf8_percent_decode(const std::wstring& value) {
    std::string bytes;
    bytes.reserve(value.size());
    for (size_t index = 0; index < value.size(); ++index) {
        if (value[index] == L'%' && index + 2 < value.size() &&
            is_hex(value[index + 1]) && is_hex(value[index + 2])) {
            bytes.push_back(static_cast<char>((hex_value(value[index + 1]) << 4) |
                                              hex_value(value[index + 2])));
            index += 2;
        } else if (value[index] <= 0x7f) {
            bytes.push_back(static_cast<char>(value[index]));
        }
    }
    if (bytes.empty()) {
        return L"";
    }
    int required = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(),
                                       static_cast<int>(bytes.size()), nullptr, 0);
    if (required <= 0) {
        return percent_decode_ascii(value);
    }
    std::wstring output(required, L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(),
                        static_cast<int>(bytes.size()), output.data(), required);
    return output;
}

std::wstring sanitize_file_name(const std::wstring& value) {
    std::wstring name = extract_file_name(strip_quotes(value));
    if (name == L"." || name == L"..") {
        return L"";
    }
    return name;
}

std::wstring parameter_value(const std::wstring& header, const std::wstring& key) {
    std::wstring lower_header = lowercase(header);
    std::wstring lower_key = lowercase(key) + L"=";
    size_t start = lower_header.find(lower_key);
    if (start == std::wstring::npos) {
        return L"";
    }
    start += lower_key.size();
    bool quoted = start < header.size() && header[start] == L'"';
    size_t end = start;
    if (quoted) {
        ++end;
        while (end < header.size() && header[end] != L'"') {
            ++end;
        }
        return header.substr(start, end - start + (end < header.size() ? 1 : 0));
    }
    while (end < header.size() && header[end] != L';') {
        ++end;
    }
    return header.substr(start, end - start);
}

std::wstring from_content_disposition(const std::wstring& header) {
    std::wstring filename_star = parameter_value(header, L"filename*");
    if (!filename_star.empty()) {
        filename_star = strip_quotes(filename_star);
        std::wstring lower = lowercase(filename_star);
        constexpr wchar_t Utf8Prefix[] = L"utf-8''";
        if (lower.rfind(Utf8Prefix, 0) == 0) {
            filename_star = filename_star.substr(7);
        }
        std::wstring decoded = sanitize_file_name(utf8_percent_decode(filename_star));
        if (!decoded.empty()) {
            return decoded;
        }
    }

    std::wstring filename = sanitize_file_name(parameter_value(header, L"filename"));
    return filename;
}

std::wstring from_url(const std::wstring& url) {
    size_t query = url.find_first_of(L"?#");
    std::wstring without_query = query == std::wstring::npos ? url : url.substr(0, query);
    if (!without_query.empty() && without_query.back() == L'/') {
        return L"";
    }
    std::wstring name = sanitize_file_name(utf8_percent_decode(without_query));
    if (name.find(L":") != std::wstring::npos) {
        return L"";
    }
    return name;
}

}  // namespace

std::wstring resolve_download_file_name(const std::wstring& content_disposition,
                                        const std::wstring& url,
                                        const std::wstring& target) {
    std::wstring name = from_content_disposition(content_disposition);
    if (!name.empty()) {
        return name;
    }
    name = from_url(url);
    if (!name.empty()) {
        return name;
    }
    return extract_file_name(target);
}

std::wstring target_path_with_download_file_name(const std::wstring& target,
                                                 const std::wstring& download_file_name) {
    std::wstring file_name = sanitize_file_name(download_file_name);
    if (file_name.empty()) {
        return target;
    }

    size_t slash = target.find_last_of(L"\\/");
    if (slash == std::wstring::npos) {
        return file_name;
    }
    return target.substr(0, slash + 1) + file_name;
}
