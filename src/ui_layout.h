#pragma once

#include <windows.h>

constexpr int UpdaterClientWidth = 720;
constexpr int UpdaterClientHeight = 480;

RECT progress_rect();
RECT cancel_button_rect();
RECT close_button_rect();
RECT info_card_rect();
SIZE updater_window_size_for_client();
