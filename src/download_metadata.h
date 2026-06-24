#pragma once

#include <string>

std::wstring resolve_download_file_name(const std::wstring& content_disposition,
                                        const std::wstring& url,
                                        const std::wstring& target);
std::wstring target_path_with_download_file_name(const std::wstring& target,
                                                 const std::wstring& download_file_name);
