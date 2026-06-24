#include "download_plan.h"
#include "test_framework.h"

TEST(split_download_parts_covers_tail_when_not_evenly_divisible) {
    auto parts = split_download_parts(10, 4);

    ASSERT_EQ(static_cast<size_t>(4), parts.size());
    ASSERT_EQ(static_cast<std::uint64_t>(0), parts[0].start);
    ASSERT_EQ(static_cast<std::uint64_t>(2), parts[0].end);
    ASSERT_EQ(static_cast<std::uint64_t>(3), parts[1].start);
    ASSERT_EQ(static_cast<std::uint64_t>(5), parts[1].end);
    ASSERT_EQ(static_cast<std::uint64_t>(6), parts[2].start);
    ASSERT_EQ(static_cast<std::uint64_t>(7), parts[2].end);
    ASSERT_EQ(static_cast<std::uint64_t>(8), parts[3].start);
    ASSERT_EQ(static_cast<std::uint64_t>(9), parts[3].end);
}

TEST(download_strategy_uses_single_thread_for_small_files) {
    ASSERT_TRUE(!should_use_multithreaded_download(true, 4ull * 1024ull * 1024ull - 1));
}

TEST(download_strategy_uses_single_thread_without_range_support) {
    ASSERT_TRUE(!should_use_multithreaded_download(false, 10ull * 1024ull * 1024ull));
}

TEST(download_strategy_uses_multithread_for_large_range_supported_files) {
    ASSERT_TRUE(should_use_multithreaded_download(true, 4ull * 1024ull * 1024ull));
}

TEST(part_paths_include_session_id_to_avoid_cross_instance_collisions) {
    auto first = build_part_path(L"C:\\Temp\\Updater", L"session-a", 0);
    auto second = build_part_path(L"C:\\Temp\\Updater", L"session-b", 0);

    ASSERT_TRUE(first != second);
    ASSERT_TRUE(first.find(L"session-a") != std::wstring::npos);
    ASSERT_TRUE(second.find(L"session-b") != std::wstring::npos);
}
