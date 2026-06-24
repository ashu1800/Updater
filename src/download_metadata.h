#pragma once

#include <string>

std::wstring resolve_download_file_name(const std::wstring& content_disposition,
                                        const std::wstring& url,
                                        const std::wstring& target);
