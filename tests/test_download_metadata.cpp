#include "download_metadata.h"
#include "test_framework.h"

TEST(download_file_name_prefers_content_disposition_filename) {
    auto name = resolve_download_file_name(L"attachment; filename=\"HeaderApp.exe\"",
                                           L"https://example.com/url-app.exe",
                                           L"C:\\Target\\TargetApp.exe");
    ASSERT_EQ(std::wstring(L"HeaderApp.exe"), name);
}

TEST(download_file_name_supports_utf8_filename_star) {
    auto name = resolve_download_file_name(L"attachment; filename*=UTF-8''My%20App.exe",
                                           L"https://example.com/url-app.exe",
                                           L"C:\\Target\\TargetApp.exe");
    ASSERT_EQ(std::wstring(L"My App.exe"), name);
}

TEST(download_file_name_decodes_utf8_filename_star) {
    auto name = resolve_download_file_name(L"attachment; filename*=UTF-8''%E6%96%B0%E7%89%88.exe",
                                           L"https://example.com/url-app.exe",
                                           L"C:\\Target\\TargetApp.exe");
    ASSERT_EQ(std::wstring(L"新版.exe"), name);
}

TEST(download_file_name_falls_back_to_url_path) {
    auto name = resolve_download_file_name(L"",
                                           L"https://example.com/download/My%20App.exe?token=1",
                                           L"C:\\Target\\TargetApp.exe");
    ASSERT_EQ(std::wstring(L"My App.exe"), name);
}

TEST(download_file_name_decodes_utf8_url_path) {
    auto name = resolve_download_file_name(L"",
                                           L"https://example.com/download/%E5%90%AF%E5%8A%A8%E6%9B%B4%E6%96%B0.exe",
                                           L"C:\\Target\\TargetApp.exe");
    ASSERT_EQ(std::wstring(L"启动更新.exe"), name);
}

TEST(download_file_name_falls_back_to_target) {
    auto name = resolve_download_file_name(L"",
                                           L"https://example.com/download/",
                                           L"C:\\Target\\TargetApp.exe");
    ASSERT_EQ(std::wstring(L"TargetApp.exe"), name);
}
