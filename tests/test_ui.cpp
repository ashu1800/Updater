#include "test_framework.h"
#include "ui.h"

TEST(progress_ui_request_cancel_marks_cancelled_without_window) {
    ProgressUi ui(L"test");

    ui.request_cancel();

    ASSERT_TRUE(ui.cancelled());
}
