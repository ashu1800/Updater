#include "download_plan.h"

namespace {

constexpr std::uint64_t MultiThreadThresholdBytes = 4ull * 1024ull * 1024ull;

}  // namespace

bool should_use_multithreaded_download(bool range_supported, std::uint64_t total_size) {
    return range_supported && total_size >= MultiThreadThresholdBytes;
}

std::vector<DownloadPart> split_download_parts(std::uint64_t total_size, int max_parts) {
    std::vector<DownloadPart> parts;
    if (total_size == 0 || max_parts <= 0) {
        return parts;
    }

    std::uint64_t part_count = static_cast<std::uint64_t>(max_parts);
    if (part_count > total_size) {
        part_count = total_size;
    }

    std::uint64_t base_size = total_size / part_count;
    std::uint64_t remainder = total_size % part_count;
    std::uint64_t start = 0;
    for (std::uint64_t index = 0; index < part_count; ++index) {
        std::uint64_t size = base_size + (index < remainder ? 1 : 0);
        std::uint64_t end = start + size - 1;
        parts.push_back({static_cast<int>(index), start, end});
        start = end + 1;
    }
    return parts;
}

std::wstring build_part_path(const std::wstring& directory, const std::wstring& session_id, int index) {
    std::wstring result = directory;
    if (!result.empty() && result.back() != L'\\' && result.back() != L'/') {
        result += L"\\";
    }
    result += L"part-";
    result += session_id;
    result += L"-";
    result += std::to_wstring(index);
    result += L".tmp";
    return result;
}
