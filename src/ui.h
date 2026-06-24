#pragma once

#include <windows.h>

#include <cstdint>
#include <string>

class ProgressUi {
public:
    explicit ProgressUi(const std::wstring& title);
    ~ProgressUi();

    bool create();
    void set_status(const std::wstring& text);
    void set_progress(int percent);
    void set_file_info(const std::wstring& name, std::uint64_t total_size);
    void set_download_stats(std::uint64_t downloaded, std::uint64_t total_size);
    void pump();
    bool cancelled() const;
    void request_cancel();

private:
    static LRESULT CALLBACK window_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
    void paint(HDC device_context);
    void request_repaint(bool immediate);
    bool is_cancel_button_point(POINT point) const;
    bool is_close_button_point(POINT point) const;

    std::wstring title_;
    std::wstring status_text_ = L"准备更新...";
    std::wstring file_name_ = L"--";
    std::wstring file_size_ = L"未知";
    std::wstring speed_text_ = L"--";
    HWND window_ = nullptr;
    HFONT title_font_ = nullptr;
    HFONT body_font_ = nullptr;
    HFONT hero_font_ = nullptr;
    HFONT number_font_ = nullptr;
    ULONGLONG download_started_at_ = 0;
    ULONGLONG last_repaint_at_ = 0;
    std::uint64_t downloaded_bytes_ = 0;
    std::uint64_t total_size_ = 0;
    int progress_percent_ = 0;
    bool cancelled_ = false;
    bool cancel_hovered_ = false;
    bool close_hovered_ = false;
    bool cancel_pressed_ = false;
};
