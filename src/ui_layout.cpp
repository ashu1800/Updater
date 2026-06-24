#include "ui_layout.h"

RECT progress_rect() {
    return RECT{88, 334, 632, 360};
}

RECT cancel_button_rect() {
    return RECT{552, 388, 648, 424};
}

RECT close_button_rect() {
    return RECT{676, 16, 704, 44};
}

RECT info_card_rect() {
    return RECT{72, 264, 648, 444};
}

SIZE updater_window_size_for_client() {
    return SIZE{UpdaterClientWidth, UpdaterClientHeight};
}
