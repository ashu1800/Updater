#include "args.h"
#include "test_framework.h"

#include <windows.h>

#include <fstream>
#include <string>

TEST(parse_requires_url) {
    const wchar_t* argv[] = {
        L"updater.exe",
        L"--sha256", L"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
        L"--target", L"C:\\App\\app.exe"
    };
    auto result = parse_arguments(5, const_cast<wchar_t**>(argv));
    ASSERT_TRUE(!result.ok);
    ASSERT_EQ(ExitCode::InvalidArguments, result.exit_code);
}

TEST(parse_rejects_bad_sha256) {
    const wchar_t* argv[] = {
        L"updater.exe",
        L"--url", L"https://example.com/app.exe",
        L"--sha256", L"bad",
        L"--target", L"C:\\App\\app.exe"
    };
    auto result = parse_arguments(7, const_cast<wchar_t**>(argv));
    ASSERT_TRUE(!result.ok);
    ASSERT_EQ(ExitCode::InvalidArguments, result.exit_code);
}

TEST(parse_rejects_when_no_hash_is_provided) {
    const wchar_t* argv[] = {
        L"updater.exe",
        L"--url", L"https://example.com/app.exe",
        L"--target", L"C:\\App\\app.exe"
    };
    auto result = parse_arguments(5, const_cast<wchar_t**>(argv));
    ASSERT_TRUE(!result.ok);
    ASSERT_EQ(ExitCode::InvalidArguments, result.exit_code);
}

TEST(parse_rejects_bad_md5) {
    const wchar_t* argv[] = {
        L"updater.exe",
        L"--url", L"https://example.com/app.exe",
        L"--md5", L"bad",
        L"--target", L"C:\\App\\app.exe"
    };
    auto result = parse_arguments(7, const_cast<wchar_t**>(argv));
    ASSERT_TRUE(!result.ok);
    ASSERT_EQ(ExitCode::InvalidArguments, result.exit_code);
}

TEST(parse_accepts_missing_target_file) {
    const wchar_t* argv[] = {
        L"updater.exe",
        L"--url", L"https://example.com/app.exe",
        L"--sha256", L"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
        L"--target", L"missing-target.exe"
    };
    auto result = parse_arguments(7, const_cast<wchar_t**>(argv));
    ASSERT_TRUE(result.ok);
    ASSERT_EQ(std::wstring(L"missing-target.exe"), result.options.target);
    ASSERT_EQ(std::wstring(L"missing-target.exe"), result.options.launch);
}

TEST(parse_accepts_help_without_required_arguments) {
    const wchar_t* argv[] = {
        L"updater.exe",
        L"--help"
    };
    auto result = parse_arguments(2, const_cast<wchar_t**>(argv));
    ASSERT_TRUE(result.ok);
    ASSERT_TRUE(result.options.help);
    ASSERT_EQ(ExitCode::Success, result.exit_code);
}

TEST(help_text_documents_supported_arguments) {
    auto text = help_text();
    ASSERT_TRUE(text.find(L"--url <download_url>") != std::wstring::npos);
    ASSERT_TRUE(text.find(L"--sha256 <hex>") != std::wstring::npos);
    ASSERT_TRUE(text.find(L"--md5 <hex>") != std::wstring::npos);
    ASSERT_TRUE(text.find(L"--target <path>") != std::wstring::npos);
    ASSERT_TRUE(text.find(L"--launch <path>") != std::wstring::npos);
    ASSERT_TRUE(text.find(L"--args <text>") != std::wstring::npos);
    ASSERT_TRUE(text.find(L"--title <text>") != std::wstring::npos);
    ASSERT_TRUE(text.find(L"--timeout <seconds>") != std::wstring::npos);
    ASSERT_TRUE(text.find(L"--help") != std::wstring::npos);
}

TEST(parse_accepts_required_arguments) {
    {
        std::ofstream file("target_arg_test.exe", std::ios::binary);
        file << "old";
    }

    const wchar_t* argv[] = {
        L"updater.exe",
        L"--url", L"https://example.com/app.exe",
        L"--sha256", L"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
        L"--target", L"target_arg_test.exe"
    };
    auto result = parse_arguments(7, const_cast<wchar_t**>(argv));
    DeleteFileW(L"target_arg_test.exe");

    ASSERT_TRUE(result.ok);
    ASSERT_EQ(std::wstring(L"https://example.com/app.exe"), result.options.url);
    ASSERT_EQ(std::wstring(L"target_arg_test.exe"), result.options.target);
    ASSERT_EQ(std::wstring(L"target_arg_test.exe"), result.options.launch);
    ASSERT_EQ(120, result.options.timeout_seconds);
}

TEST(parse_accepts_md5_without_sha256) {
    {
        std::ofstream file("target_arg_test.exe", std::ios::binary);
        file << "old";
    }

    const wchar_t* argv[] = {
        L"updater.exe",
        L"--url", L"https://example.com/app.exe",
        L"--md5", L"900150983cd24fb0d6963f7d28e17f72",
        L"--target", L"target_arg_test.exe"
    };
    auto result = parse_arguments(7, const_cast<wchar_t**>(argv));
    DeleteFileW(L"target_arg_test.exe");

    ASSERT_TRUE(result.ok);
    ASSERT_EQ(std::wstring(L"900150983cd24fb0d6963f7d28e17f72"), result.options.md5);
    ASSERT_TRUE(result.options.sha256.empty());
}

TEST(parse_accepts_optional_arguments) {
    {
        std::ofstream file("target_arg_test.exe", std::ios::binary);
        file << "old";
    }

    const wchar_t* argv[] = {
        L"updater.exe",
        L"--url", L"https://example.com/app.exe",
        L"--sha256", L"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
        L"--target", L"target_arg_test.exe",
        L"--launch", L"launcher.exe",
        L"--args", L"--from-updater",
        L"--title", L"Test Updater",
        L"--timeout", L"30"
    };
    auto result = parse_arguments(15, const_cast<wchar_t**>(argv));
    DeleteFileW(L"target_arg_test.exe");

    ASSERT_TRUE(result.ok);
    ASSERT_EQ(std::wstring(L"launcher.exe"), result.options.launch);
    ASSERT_EQ(std::wstring(L"--from-updater"), result.options.launch_args);
    ASSERT_EQ(std::wstring(L"Test Updater"), result.options.title);
    ASSERT_EQ(30, result.options.timeout_seconds);
}

TEST(build_argument_string_preserves_switch_like_args) {
    UpdaterOptions options;
    options.url = L"https://example.com/app.exe";
    options.sha256 = L"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    options.md5 = L"900150983cd24fb0d6963f7d28e17f72";
    options.target = L"C:\\Program Files\\App\\app.exe";
    options.launch = L"C:\\Program Files\\App\\app.exe";
    options.launch_args = L"--updated --path=\"C:\\Program Files\\App\"";
    options.title = L"Test Updater";
    options.timeout_seconds = 30;

    auto command_line = build_argument_string(options, true);

    ASSERT_TRUE(command_line.find(L"--args \"--updated --path=\\\"C:\\\\Program Files\\\\App\\\"\"") != std::wstring::npos);
    ASSERT_TRUE(command_line.find(L"--md5 \"900150983cd24fb0d6963f7d28e17f72\"") != std::wstring::npos);
    ASSERT_TRUE(command_line.find(L"--elevated-child") != std::wstring::npos);
}
