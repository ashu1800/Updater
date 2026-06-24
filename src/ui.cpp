#include "ui.h"

#include <commctrl.h>

namespace {

constexpr wchar_t WindowClassName[] = L"LightweightUpdaterWindow";
constexpr int CancelButtonId = 1001;

}  // namespace

ProgressUi::ProgressUi(const std::wstring& title) : title_(title) {}

ProgressUi::~ProgressUi() {
    if (window_) {
        DestroyWindow(window_);
    }
}

bool ProgressUi::create() {
    INITCOMMONCONTROLSEX controls{sizeof(INITCOMMONCONTROLSEX), ICC_PROGRESS_CLASS};
    InitCommonControlsEx(&controls);

    WNDCLASSW window_class{};
    window_class.lpfnWndProc = ProgressUi::window_proc;
    window_class.hInstance = GetModuleHandleW(nullptr);
    window_class.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    window_class.lpszClassName = WindowClassName;
    RegisterClassW(&window_class);

    window_ = CreateWindowExW(0, WindowClassName, title_.c_str(),
                              WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
                              CW_USEDEFAULT, CW_USEDEFAULT, 420, 145,
                              nullptr, nullptr, GetModuleHandleW(nullptr), this);
    if (!window_) {
        return false;
    }

    status_ = CreateWindowW(L"STATIC", L"准备更新...", WS_CHILD | WS_VISIBLE,
                            20, 18, 360, 24, window_, nullptr, GetModuleHandleW(nullptr), nullptr);
    progress_ = CreateWindowExW(0, PROGRESS_CLASSW, nullptr, WS_CHILD | WS_VISIBLE,
                                20, 50, 360, 22, window_, nullptr, GetModuleHandleW(nullptr), nullptr);
    cancel_ = CreateWindowW(L"BUTTON", L"取消", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                            300, 82, 80, 26, window_,
                            reinterpret_cast<HMENU>(static_cast<INT_PTR>(CancelButtonId)),
                            GetModuleHandleW(nullptr), nullptr);

    SendMessageW(progress_, PBM_SETRANGE, 0, MAKELPARAM(0, 100));
    ShowWindow(window_, SW_SHOW);
    UpdateWindow(window_);
    return true;
}

void ProgressUi::set_status(const std::wstring& text) {
    if (status_) {
        SetWindowTextW(status_, text.c_str());
    }
    pump();
}

void ProgressUi::set_progress(int percent) {
    if (progress_) {
        SendMessageW(progress_, PBM_SETPOS, percent, 0);
    }
    pump();
}

void ProgressUi::pump() {
    MSG message{};
    while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
}

bool ProgressUi::cancelled() const {
    return cancelled_;
}

LRESULT CALLBACK ProgressUi::window_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    auto* self = reinterpret_cast<ProgressUi*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        auto* create = reinterpret_cast<CREATESTRUCTW*>(lparam);
        self = reinterpret_cast<ProgressUi*>(create->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }

    if (self && message == WM_COMMAND && LOWORD(wparam) == CancelButtonId) {
        self->cancelled_ = true;
        EnableWindow(self->cancel_, FALSE);
        return 0;
    }
    if (self && message == WM_CLOSE) {
        self->cancelled_ = true;
        EnableWindow(self->cancel_, FALSE);
        return 0;
    }

    return DefWindowProcW(hwnd, message, wparam, lparam);
}
