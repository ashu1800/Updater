#include "args.h"

#include <windows.h>

#include <cwctype>
#include <sstream>

namespace {

bool is_switch(const wchar_t* value) {
    return value != nullptr && wcsncmp(value, L"--", 2) == 0;
}

bool is_hex_digest(const std::wstring& value, size_t expected_length) {
    if (value.size() != expected_length) {
        return false;
    }
    for (wchar_t ch : value) {
        if (!iswxdigit(ch)) {
            return false;
        }
    }
    return true;
}

std::wstring lowercase(std::wstring value) {
    for (wchar_t& ch : value) {
        ch = static_cast<wchar_t>(towlower(ch));
    }
    return value;
}

bool has_http_scheme(const std::wstring& value) {
    auto lower = lowercase(value);
    return lower.rfind(L"http://", 0) == 0 || lower.rfind(L"https://", 0) == 0;
}

std::wstring quote_arg(const std::wstring& value) {
    std::wstring quoted = L"\"";
    for (wchar_t ch : value) {
        if (ch == L'\\' || ch == L'"') {
            quoted.push_back(L'\\');
        }
        quoted.push_back(ch);
    }
    quoted.push_back(L'"');
    return quoted;
}

void append_arg(std::wstringstream& stream, const wchar_t* name, const std::wstring& value) {
    if (!value.empty()) {
        stream << L" " << name << L" " << quote_arg(value);
    }
}

}  // namespace

ParseResult parse_arguments(int argc, wchar_t** argv) {
    ParseResult result;

    for (int index = 1; index < argc; ++index) {
        std::wstring name = argv[index] ? argv[index] : L"";
        if (name == L"--help" || name == L"-h" || name == L"/?") {
            result.options.help = true;
            result.ok = true;
            result.exit_code = ExitCode::Success;
            return result;
        }
        if (name == L"--elevated-child") {
            result.options.elevated_child = true;
            continue;
        }

        if (!is_switch(argv[index]) || index + 1 >= argc) {
            result.error = L"参数格式错误";
            return result;
        }

        bool value_may_look_like_switch = name == L"--args";
        if (!value_may_look_like_switch && is_switch(argv[index + 1])) {
            result.error = L"参数格式错误";
            return result;
        }

        std::wstring value = argv[++index];
        if (name == L"--url") {
            result.options.url = value;
        } else if (name == L"--sha256") {
            result.options.sha256 = lowercase(value);
        } else if (name == L"--md5") {
            result.options.md5 = lowercase(value);
        } else if (name == L"--target") {
            result.options.target = value;
        } else if (name == L"--launch") {
            result.options.launch = value;
        } else if (name == L"--args") {
            result.options.launch_args = value;
        } else if (name == L"--title") {
            result.options.title = value;
        } else if (name == L"--timeout") {
            wchar_t* end = nullptr;
            long parsed = wcstol(value.c_str(), &end, 10);
            if (end == value.c_str() || *end != L'\0' || parsed <= 0 || parsed > 3600) {
                result.error = L"timeout 参数无效";
                return result;
            }
            result.options.timeout_seconds = static_cast<int>(parsed);
        } else {
            result.error = L"未知参数: " + name;
            return result;
        }
    }

    if (result.options.url.empty() || !has_http_scheme(result.options.url)) {
        result.error = L"url 参数缺失或无效";
        return result;
    }
    if (result.options.sha256.empty() && result.options.md5.empty()) {
        result.error = L"sha256 或 md5 参数至少需要提供一个";
        return result;
    }
    if (!result.options.sha256.empty() && !is_hex_digest(result.options.sha256, 64)) {
        result.error = L"sha256 参数无效";
        return result;
    }
    if (!result.options.md5.empty() && !is_hex_digest(result.options.md5, 32)) {
        result.error = L"md5 参数无效";
        return result;
    }
    if (result.options.target.empty()) {
        result.error = L"target 参数缺失";
        return result;
    }
    if (result.options.launch.empty()) {
        result.options.launch = result.options.target;
    }
    if (result.options.title.empty()) {
        result.options.title = L"正在更新";
    }

    result.ok = true;
    result.exit_code = ExitCode::Success;
    return result;
}

std::wstring build_argument_string(const UpdaterOptions& options, bool elevated_child) {
    std::wstringstream stream;
    append_arg(stream, L"--url", options.url);
    append_arg(stream, L"--sha256", options.sha256);
    append_arg(stream, L"--md5", options.md5);
    append_arg(stream, L"--target", options.target);
    append_arg(stream, L"--launch", options.launch);
    append_arg(stream, L"--args", options.launch_args);
    append_arg(stream, L"--title", options.title);
    stream << L" --timeout " << options.timeout_seconds;
    if (elevated_child) {
        stream << L" --elevated-child";
    }
    auto value = stream.str();
    if (!value.empty() && value[0] == L' ') {
        value.erase(value.begin());
    }
    return value;
}

std::wstring help_text() {
    return LR"(轻量 Windows 自动更新器

用法:
  updater.exe --url <download_url> (--sha256 <hex> | --md5 <hex>) --target <path> [options]

必填参数:
  --url <download_url>   新版本 exe 的 HTTP/HTTPS 直链。
  --target <path>        目标路径。目录部分会被保留；若响应头或 URL 可解析文件名，
                         最终落盘文件名会使用下载文件名，否则使用此路径自带文件名。
  --sha256 <hex>         期望 SHA256，64 位十六进制。与 --md5 至少提供一个。
  --md5 <hex>            期望 MD5，32 位十六进制。与 --sha256 至少提供一个。

可选参数:
  --launch <path>        更新成功后启动的程序，默认等于最终目标路径。
  --args <text>          更新成功后传给启动程序的参数。
  --title <text>         更新窗口标题，默认“正在更新”。
  --timeout <seconds>    下载超时时间，默认 120，范围 1-3600。
  --help, -h, /?         显示此帮助并退出。

退出码:
  0  成功
  10 参数错误
  20 下载失败
  30 校验失败
  40 目标占用
  50 替换失败
  60 启动失败
)";
}
