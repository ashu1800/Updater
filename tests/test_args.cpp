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

TEST(parse_rejects_missing_target_file) {
    const wchar_t* argv[] = {
        L"updater.exe",
        L"--url", L"https://example.com/app.exe",
        L"--sha256", L"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
        L"--target", L"missing-target.exe"
    };
    auto result = parse_arguments(7, const_cast<wchar_t**>(argv));
    ASSERT_TRUE(!result.ok);
    ASSERT_EQ(ExitCode::InvalidArguments, result.exit_code);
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
