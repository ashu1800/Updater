#include "ui_layout.h"

namespace {

constexpr DWORD WindowStyle = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU;

}

RECT progress_rect() {
    return RECT{24, 150, 360, 168};
}

RECT cancel_button_rect() {
    return RECT{372, 188, 436, 222};
}

SIZE updater_window_size_for_client() {
    RECT rect{0, 0, UpdaterClientWidth, UpdaterClientHeight};
    AdjustWindowRectEx(&rect, WindowStyle, FALSE, 0);
    return SIZE{rect.right - rect.left, rect.bottom - rect.top};
}
