#include "test_framework.h"
#include "ui_layout.h"

namespace {

void assert_rect_inside_client(RECT rect) {
    ASSERT_TRUE(rect.left >= 0);
    ASSERT_TRUE(rect.top >= 0);
    ASSERT_TRUE(rect.right <= UpdaterClientWidth);
    ASSERT_TRUE(rect.bottom <= UpdaterClientHeight);
    ASSERT_TRUE(rect.right > rect.left);
    ASSERT_TRUE(rect.bottom > rect.top);
}

}  // namespace

TEST(scifi_ui_uses_large_client_area) {
    ASSERT_EQ(720, UpdaterClientWidth);
    ASSERT_EQ(480, UpdaterClientHeight);
}

TEST(scifi_ui_controls_fit_inside_client_area) {
    assert_rect_inside_client(close_button_rect());
    assert_rect_inside_client(progress_rect());
    assert_rect_inside_client(info_card_rect());
}

TEST(close_button_remains_available_after_cancel_button_removal) {
    RECT button = close_button_rect();

    ASSERT_TRUE(button.right - button.left >= 28);
    ASSERT_TRUE(button.bottom - button.top >= 28);
}

TEST(info_card_keeps_comfortable_window_margins) {
    RECT card = info_card_rect();

    ASSERT_TRUE(card.left >= 56);
    ASSERT_TRUE(UpdaterClientWidth - card.right >= 56);
    ASSERT_TRUE(UpdaterClientHeight - card.bottom >= 32);
}

TEST(progress_bar_leaves_room_for_percentage_badge) {
    RECT progress = progress_rect();

    ASSERT_TRUE(progress.bottom - progress.top >= 28);
    ASSERT_TRUE(progress.right - progress.left <= 504);
}

TEST(borderless_window_size_matches_client_area) {
    SIZE size = updater_window_size_for_client();

    ASSERT_EQ(UpdaterClientWidth, size.cx);
    ASSERT_EQ(UpdaterClientHeight, size.cy);
}
