#pragma once

#include "ui.h"

#include <string>

bool download_file(const std::wstring& url,
                   const std::wstring& target_path,
                   const std::wstring& output_path,
                   int timeout_seconds,
                   ProgressUi& ui);
