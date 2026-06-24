#include "ui.h"

#include "ui_format.h"

#include <algorithm>
#include <windowsx.h>

namespace {

constexpr wchar_t WindowClassName[] = L"LightweightUpdaterWindow";
constexpr int WindowWidth = 480;
constexpr int WindowHeight = 240;
constexpr ULONGLONG RepaintIntervalMs = 100;

constexpr COLORREF ColorBackground = RGB(255, 255, 255);
constexpr COLORREF ColorInfoBackground = RGB(246, 248, 251);
constexpr COLORREF ColorTrack = RGB(229, 234, 242);
constexpr COLORREF ColorPrimary = RGB(37, 99, 235);
constexpr COLORREF ColorText = RGB(17, 24, 39);
constexpr COLORREF ColorMuted = RGB(107, 114, 128);
constexpr COLORREF ColorBorder = RGB(226, 232, 240);
constexpr COLORREF ColorPrimaryHover = RGB(29, 78, 216);
constexpr COLORREF ColorPrimaryPressed = RGB(30, 64, 175);
constexpr COLORREF ColorDisabled = RGB(203, 213, 225);

RECT progress_rect() {
    return RECT{24, 150, 360, 168};
}

RECT cancel_button_rect() {
    return RECT{372, 184, 436, 214};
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
    RECT label_rect{40, top, 116, top + 22};
    RECT value_rect{124, top, 428, top + 22};
    draw_text(device_context, label, label_rect, font, ColorMuted,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    draw_text(device_context, value, value_rect, font, ColorText,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

struct MemoryDc {
    HDC dc = nullptr;
    HBITMAP bitmap = nullptr;
    HGDIOBJ old_bitmap = nullptr;

    MemoryDc(HDC target, int width, int height) {
        dc = CreateCompatibleDC(target);
        if (dc) {
            bitmap = CreateCompatibleBitmap(target, width, height);
        }
        if (dc && bitmap) {
            old_bitmap = SelectObject(dc, bitmap);
        }
    }

    bool valid() const {
        return dc && bitmap && old_bitmap;
    }

    ~MemoryDc() {
        if (old_bitmap) {
            SelectObject(dc, old_bitmap);
        }
        if (bitmap) {
            DeleteObject(bitmap);
        }
        if (dc) {
            DeleteDC(dc);
        }
    }
};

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

    ShowWindow(window_, SW_SHOW);
    UpdateWindow(window_);
    return true;
}

void ProgressUi::set_status(const std::wstring& text) {
    status_text_ = text;
    if (text.find(L"正在下载") == std::wstring::npos) {
        speed_text_ = L"--";
    }
    request_repaint(true);
    pump();
}

void ProgressUi::set_progress(int percent) {
    progress_percent_ = std::clamp(percent, 0, 100);
    request_repaint(progress_percent_ >= 100);
    pump();
}

void ProgressUi::set_file_info(const std::wstring& name, std::uint64_t total_size) {
    if (!name.empty()) {
        file_name_ = name;
    }
    file_size_ = total_size > 0 ? format_file_size(total_size) : L"未知";
    request_repaint(true);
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
    request_repaint(false);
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
    int width = client.right - client.left;
    int height = client.bottom - client.top;
    MemoryDc buffer(device_context, width, height);
    HDC paint_dc = buffer.valid() ? buffer.dc : device_context;
    fill_rect(paint_dc, client, ColorBackground);

    RECT status_rect{24, 18, 436, 46};
    draw_text(paint_dc, status_text_, status_rect, title_font_, ColorText,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    RECT info_rect{24, 58, 436, 132};
    draw_round_rect(paint_dc, info_rect, ColorInfoBackground, 12);

    HPEN border_pen = CreatePen(PS_SOLID, 1, ColorBorder);
    HGDIOBJ old_pen = SelectObject(paint_dc, border_pen);
    HGDIOBJ hollow = SelectObject(paint_dc, GetStockObject(HOLLOW_BRUSH));
    RoundRect(paint_dc, info_rect.left, info_rect.top, info_rect.right, info_rect.bottom, 12, 12);
    SelectObject(paint_dc, hollow);
    SelectObject(paint_dc, old_pen);
    DeleteObject(border_pen);

    draw_label_value(paint_dc, L"文件名称", file_name_, 68, body_font_);
    draw_label_value(paint_dc, L"文件大小", file_size_, 90, body_font_);
    draw_label_value(paint_dc, L"下载速度", speed_text_, 112, body_font_);

    RECT track = progress_rect();
    draw_round_rect(paint_dc, track, ColorTrack, 10);
    RECT fill = track;
    fill.right = fill.left + ((track.right - track.left) * progress_percent_) / 100;
    if (fill.right > fill.left) {
        draw_round_rect(paint_dc, fill, ColorPrimary, 10);
    }

    RECT percent_rect{372, 146, 436, 172};
    draw_text(paint_dc, std::to_wstring(progress_percent_) + L"%", percent_rect,
              title_font_, ColorPrimary, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

    RECT button = cancel_button_rect();
    COLORREF button_color = cancelled_ ? ColorDisabled :
        (cancel_pressed_ ? ColorPrimaryPressed : (cancel_hovered_ ? ColorPrimaryHover : ColorPrimary));
    draw_round_rect(paint_dc, button, button_color, 10);
    draw_text(paint_dc, L"取消", button, body_font_, RGB(255, 255, 255),
              DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    if (buffer.valid()) {
        BitBlt(device_context, 0, 0, width, height, buffer.dc, 0, 0, SRCCOPY);
    }
}

void ProgressUi::request_repaint(bool immediate) {
    if (!window_) {
        return;
    }
    ULONGLONG now = GetTickCount();
    if (immediate || now - last_repaint_at_ >= RepaintIntervalMs) {
        last_repaint_at_ = now;
        InvalidateRect(window_, nullptr, FALSE);
    }
}

bool ProgressUi::is_cancel_button_point(POINT point) const {
    RECT button = cancel_button_rect();
    return PtInRect(&button, point) != 0;
}

LRESULT CALLBACK ProgressUi::window_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    auto* self = reinterpret_cast<ProgressUi*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        auto* create = reinterpret_cast<CREATESTRUCTW*>(lparam);
        self = reinterpret_cast<ProgressUi*>(create->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }

    if (self && message == WM_CLOSE) {
        self->cancelled_ = true;
        self->cancel_pressed_ = false;
        self->request_repaint(true);
        return 0;
    }
    if (self && message == WM_MOUSEMOVE) {
        POINT point{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
        bool hovered = self->is_cancel_button_point(point) && !self->cancelled_;
        if (hovered != self->cancel_hovered_) {
            self->cancel_hovered_ = hovered;
            TRACKMOUSEEVENT track{sizeof(TRACKMOUSEEVENT), TME_LEAVE, hwnd, 0};
            TrackMouseEvent(&track);
            self->request_repaint(true);
        }
        return 0;
    }
    if (self && message == WM_MOUSELEAVE) {
        self->cancel_hovered_ = false;
        self->cancel_pressed_ = false;
        self->request_repaint(true);
        return 0;
    }
    if (self && message == WM_LBUTTONDOWN) {
        POINT point{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
        if (!self->cancelled_ && self->is_cancel_button_point(point)) {
            self->cancel_pressed_ = true;
            SetCapture(hwnd);
            self->request_repaint(true);
        }
        return 0;
    }
    if (self && message == WM_LBUTTONUP) {
        POINT point{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
        bool clicked = self->cancel_pressed_ && self->is_cancel_button_point(point);
        self->cancel_pressed_ = false;
        ReleaseCapture();
        if (clicked && !self->cancelled_) {
            self->cancelled_ = true;
            self->cancel_hovered_ = false;
        }
        self->request_repaint(true);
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
