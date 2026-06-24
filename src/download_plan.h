#pragma once

#include <cstdint>
#include <vector>

struct DownloadPart {
    int index = 0;
    std::uint64_t start = 0;
    std::uint64_t end = 0;
};

bool should_use_multithreaded_download(bool range_supported, std::uint64_t total_size);
std::vector<DownloadPart> split_download_parts(std::uint64_t total_size, int max_parts);
