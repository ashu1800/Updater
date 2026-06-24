#pragma once

#include <cstdint>
#include <string>

std::wstring format_file_size(std::uint64_t bytes);
std::wstring format_download_size_progress(std::uint64_t downloaded, std::uint64_t total_size);
std::wstring format_compact_download_size_progress(std::uint64_t downloaded, std::uint64_t total_size);
std::wstring format_download_speed(double bytes_per_second);
std::wstring extract_file_name(const std::wstring& path);
