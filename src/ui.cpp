#include "ui.h"

#include "ui_format.h"

#include <algorithm>

namespace {

constexpr wchar_t WindowClassName[] = L"LightweightUpdaterWindow";
constexpr int CancelButtonId = 1001;
constexpr int WindowWidth = 460;
constexpr int WindowHeight = 220;

constexpr COLORREF ColorBackground = RGB(255, 255, 255);
constexpr COLORREF ColorInfoBackground = RGB(246, 248, 251);
constexpr COLORREF ColorTrack = RGB(229, 234, 242);
constexpr COLORREF ColorPrimary = RGB(37, 99, 235);
constexpr COLORREF ColorText = RGB(17, 24, 39);
constexpr COLORREF ColorMuted = RGB(107, 114, 128);
constexpr COLORREF ColorBorder = RGB(226, 232, 240);

RECT progress_rect() {
    return RECT{24, 132, 356, 150};
}

int percentage_from_bytes(std::uint64_t downloaded, std::uint64_t total_size) {
    if (total_size == 0) {
        return 0;
    }
    if (downloaded >= total_size) {
        return 100;
    }
    int percent = static_cast<int>((static_cast<long double>(downloaded) * 100.0L) /
                                   static_cast<long double>(total_size));
    return std::clamp(percent, 0, 100);
}

HFONT create_ui_font(int point_size, int weight) {
    HDC screen = GetDC(nullptr);
    int height = -MulDiv(point_size, GetDeviceCaps(screen, LOGPIXELSY), 72);
    ReleaseDC(nullptr, screen);
    return CreateFontW(height, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                       DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
}

void fill_rect(HDC device_context, const RECT& rect, COLORREF color) {
    HBRUSH brush = CreateSolidBrush(color);
    FillRect(device_context, &rect, brush);
    DeleteObject(brush);
}

void draw_round_rect(HDC device_context, const RECT& rect, COLORREF color, int radius) {
    HBRUSH brush = CreateSolidBrush(color);
    HPEN pen = CreatePen(PS_SOLID, 1, color);
    HGDIOBJ old_brush = SelectObject(device_context, brush);
    HGDIOBJ old_pen = SelectObject(device_context, pen);
    RoundRect(device_context, rect.left, rect.top, rect.right, rect.bottom, radius, radius);
    SelectObject(device_context, old_pen);
    SelectObject(device_context, old_brush);
    DeleteObject(pen);
    DeleteObject(brush);
}

void draw_text(HDC device_context,
               const std::wstring& text,
               RECT rect,
               HFONT font,
               COLORREF color,
               UINT format) {
    HGDIOBJ old_font = font ? SelectObject(device_context, font) : nullptr;
    SetBkMode(device_context, TRANSPARENT);
    SetTextColor(device_context, color);
    DrawTextW(device_context, text.c_str(), -1, &rect, format);
    if (old_font) {
        SelectObject(device_context, old_font);
    }
}

void draw_label_value(HDC device_context,
                      const wchar_t* label,
                      const std::wstring& value,
                      int top,
                      HFONT font) {
    RECT label_rect{36, top, 112, top + 22};
    RECT value_rect{116, top, 420, top + 22};
    draw_text(device_context, label, label_rect, font, ColorMuted,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    draw_text(device_context, value, value_rect, font, ColorText,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

}  // namespace

ProgressUi::ProgressUi(const std::wstring& title) : title_(title) {}

ProgressUi::~ProgressUi() {
    if (window_) {
        DestroyWindow(window_);
    }
    if (title_font_) {
        DeleteObject(title_font_);
    }
    if (body_font_) {
        DeleteObject(body_font_);
    }
}

bool ProgressUi::create() {
    WNDCLASSW window_class{};
    window_class.lpfnWndProc = ProgressUi::window_proc;
    window_class.hInstance = GetModuleHandleW(nullptr);
    window_class.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    window_class.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    window_class.lpszClassName = WindowClassName;
    RegisterClassW(&window_class);

    title_font_ = create_ui_font(10, FW_SEMIBOLD);
    body_font_ = create_ui_font(9, FW_NORMAL);

    window_ = CreateWindowExW(0, WindowClassName, title_.c_str(),
                              WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
                              CW_USEDEFAULT, CW_USEDEFAULT, WindowWidth, WindowHeight,
                              nullptr, nullptr, GetModuleHandleW(nullptr), this);
    if (!window_) {
        return false;
    }

    cancel_ = CreateWindowW(L"BUTTON", L"取消", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                            352, 162, 72, 28, window_,
                            reinterpret_cast<HMENU>(static_cast<INT_PTR>(CancelButtonId)),
                            GetModuleHandleW(nullptr), nullptr);
    if (body_font_) {
        SendMessageW(cancel_, WM_SETFONT, reinterpret_cast<WPARAM>(body_font_), TRUE);
    }

    ShowWindow(window_, SW_SHOW);
    UpdateWindow(window_);
    return true;
}

void ProgressUi::set_status(const std::wstring& text) {
    status_text_ = text;
    if (text.find(L"正在下载") == std::wstring::npos) {
        speed_text_ = L"--";
    }
    invalidate_window();
    pump();
}

void ProgressUi::set_progress(int percent) {
    progress_percent_ = std::clamp(percent, 0, 100);
    invalidate_progress();
    pump();
}

void ProgressUi::set_file_info(const std::wstring& name, std::uint64_t total_size) {
    if (!name.empty()) {
        file_name_ = name;
    }
    file_size_ = total_size > 0 ? format_file_size(total_size) : L"未知";
    invalidate_window();
    pump();
}

void ProgressUi::set_download_stats(std::uint64_t downloaded, std::uint64_t total_size) {
    if (download_started_at_ == 0 && downloaded > 0) {
        download_started_at_ = GetTickCount();
    }
    if (total_size > 0) {
        set_progress(percentage_from_bytes(downloaded, total_size));
        file_size_ = format_file_size(total_size);
    }
    if (download_started_at_ > 0) {
        ULONGLONG elapsed = GetTickCount() - download_started_at_;
        if (elapsed > 0) {
            speed_text_ = format_download_speed(static_cast<double>(downloaded) * 1000.0 /
                                                static_cast<double>(elapsed));
        }
    }
    invalidate_window();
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

void ProgressUi::paint(HDC device_context) {
    RECT client{};
    GetClientRect(window_, &client);
    fill_rect(device_context, client, ColorBackground);

    RECT status_rect{24, 18, 420, 44};
    draw_text(device_context, status_text_, status_rect, title_font_, ColorText,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    RECT info_rect{24, 52, 424, 118};
    draw_round_rect(device_context, info_rect, ColorInfoBackground, 12);

    HPEN border_pen = CreatePen(PS_SOLID, 1, ColorBorder);
    HGDIOBJ old_pen = SelectObject(device_context, border_pen);
    HGDIOBJ hollow = SelectObject(device_context, GetStockObject(HOLLOW_BRUSH));
    RoundRect(device_context, info_rect.left, info_rect.top, info_rect.right, info_rect.bottom, 12, 12);
    SelectObject(device_context, hollow);
    SelectObject(device_context, old_pen);
    DeleteObject(border_pen);

    draw_label_value(device_context, L"文件名称", file_name_, 62, body_font_);
    draw_label_value(device_context, L"文件大小", file_size_, 84, body_font_);
    draw_label_value(device_context, L"下载速度", speed_text_, 106, body_font_);

    RECT track = progress_rect();
    draw_round_rect(device_context, track, ColorTrack, 10);
    RECT fill = track;
    fill.right = fill.left + ((track.right - track.left) * progress_percent_) / 100;
    if (fill.right > fill.left) {
        draw_round_rect(device_context, fill, ColorPrimary, 10);
    }

    RECT percent_rect{366, 128, 424, 154};
    draw_text(device_context, std::to_wstring(progress_percent_) + L"%", percent_rect,
              title_font_, ColorPrimary, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
}

void ProgressUi::invalidate_progress() {
    if (!window_) {
        return;
    }
    RECT rect = progress_rect();
    rect.right = 424;
    InvalidateRect(window_, &rect, FALSE);
}

void ProgressUi::invalidate_window() {
    if (window_) {
        InvalidateRect(window_, nullptr, FALSE);
    }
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
    if (self && message == WM_PAINT) {
        PAINTSTRUCT paint{};
        HDC device_context = BeginPaint(hwnd, &paint);
        self->paint(device_context);
        EndPaint(hwnd, &paint);
        return 0;
    }
    if (message == WM_ERASEBKGND) {
        return 1;
    }

    return DefWindowProcW(hwnd, message, wparam, lparam);
}
