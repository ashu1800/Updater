#include "ui_layout.h"

RECT progress_rect() {
    return RECT{88, 336, 560, 366};
}

RECT cancel_button_rect() {
    return RECT{508, 388, 620, 424};
}

RECT close_button_rect() {
    return RECT{676, 16, 704, 44};
}

RECT info_card_rect() {
    return RECT{72, 264, 644, 444};
}

SIZE updater_window_size_for_client() {
    return SIZE{UpdaterClientWidth, UpdaterClientHeight};
}
