#pragma once

#include <windows.h>

#include <string>

class ProgressUi {
public:
    explicit ProgressUi(const std::wstring& title);
    ~ProgressUi();

    bool create();
    void set_status(const std::wstring& text);
    void set_progress(int percent);
    void pump();
    bool cancelled() const;

private:
    static LRESULT CALLBACK window_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);

    std::wstring title_;
    HWND window_ = nullptr;
    HWND status_ = nullptr;
    HWND progress_ = nullptr;
    HWND cancel_ = nullptr;
    bool cancelled_ = false;
};
