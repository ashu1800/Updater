#include "test_framework.h"
#include "ui_layout.h"

TEST(cancel_button_fits_inside_client_area) {
    RECT button = cancel_button_rect();

    ASSERT_TRUE(button.left >= 0);
    ASSERT_TRUE(button.top >= 0);
    ASSERT_TRUE(button.right <= UpdaterClientWidth);
    ASSERT_TRUE(button.bottom <= UpdaterClientHeight);
}

TEST(window_size_is_larger_than_client_area) {
    SIZE size = updater_window_size_for_client();

    ASSERT_TRUE(size.cx > UpdaterClientWidth);
    ASSERT_TRUE(size.cy > UpdaterClientHeight);
}
