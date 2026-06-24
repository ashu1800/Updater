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

TEST(format_download_size_progress_uses_total_size) {
    ASSERT_EQ(std::wstring(L"684.7 MB / 1.0 GB"),
              format_download_size_progress(6847ull * 1024ull * 1024ull / 10ull,
                                            1024ull * 1024ull * 1024ull));
}

TEST(format_download_size_progress_uses_unknown_total) {
    ASSERT_EQ(std::wstring(L"5.3 MB / 未知"),
              format_download_size_progress(53ull * 1024ull * 1024ull / 10ull, 0));
}

TEST(format_compact_download_size_progress_omits_decimal_for_whole_units) {
    ASSERT_EQ(std::wstring(L"679 KB / 5.3 MB"),
              format_compact_download_size_progress(679ull * 1024ull,
                                                    53ull * 1024ull * 1024ull / 10ull));
}

TEST(extract_file_name_keeps_extension_from_windows_path) {
    ASSERT_EQ(std::wstring(L"App.exe"), extract_file_name(L"C:\\Path\\App.exe"));
}
