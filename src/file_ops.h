#pragma once

#include "args.h"
#include "ui.h"

#include <string>

std::wstring temp_download_path();
ElevationResult ensure_admin_or_relaunch(const UpdaterOptions& options);
ExitCode replace_target(const std::wstring& downloaded_path,
                        const std::wstring& target_path,
                        ProgressUi& ui);
ExitCode launch_target(const std::wstring& launch_path, const std::wstring& args);
