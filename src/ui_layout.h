#pragma once

#include <windows.h>

constexpr int UpdaterClientWidth = 480;
constexpr int UpdaterClientHeight = 240;

RECT progress_rect();
RECT cancel_button_rect();
SIZE updater_window_size_for_client();
