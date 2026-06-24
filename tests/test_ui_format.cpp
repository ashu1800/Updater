#include "test_framework.h"
#include "ui_format.h"

TEST(format_file_size_uses_bytes_for_small_values) {
    ASSERT_EQ(std::wstring(L"512 B"), format_file_size(512));
}

TEST(format_file_size_uses_kilobytes) {
    ASSERT_EQ(std::wstring(L"1.5 KB"), format_file_size(1536));
}

TEST(format_file_size_uses_megabytes) {
    ASSERT_EQ(std::wstring(L"5.0 MB"), format_file_size(5ull * 1024ull * 1024ull));
}

TEST(format_download_speed_uses_kilobytes_per_second) {
    ASSERT_EQ(std::wstring(L"512.0 KB/s"), format_download_speed(512.0 * 1024.0));
}

TEST(format_download_speed_uses_megabytes_per_second) {
    ASSERT_EQ(std::wstring(L"2.0 MB/s"), format_download_speed(2.0 * 1024.0 * 1024.0));
}

TEST(extract_file_name_keeps_extension_from_windows_path) {
    ASSERT_EQ(std::wstring(L"App.exe"), extract_file_name(L"C:\\Path\\App.exe"));
}
