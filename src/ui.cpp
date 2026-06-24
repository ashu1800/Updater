#include "ui.h"

#include "ui_format.h"
#include "ui_layout.h"

#include <algorithm>
#include <windowsx.h>

namespace {

constexpr wchar_t WindowClassName[] = L"LightweightUpdaterWindow";
constexpr ULONGLONG RepaintIntervalMs = 100;

constexpr COLORREF ColorText = RGB(236, 246, 255);
constexpr COLORREF ColorMuted = RGB(151, 176, 230);
constexpr COLORREF ColorBlue = RGB(27, 105, 255);
constexpr COLORREF ColorCyan = RGB(54, 226, 255);
constexpr COLORREF ColorViolet = RGB(113, 91, 255);
constexpr COLORREF ColorDanger = RGB(255, 97, 82);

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

COLORREF blend(COLORREF from, COLORREF to, int amount, int total) {
    int red = GetRValue(from) + (GetRValue(to) - GetRValue(from)) * amount / total;
    int green = GetGValue(from) + (GetGValue(to) - GetGValue(from)) * amount / total;
    int blue = GetBValue(from) + (GetBValue(to) - GetBValue(from)) * amount / total;
    return RGB(red, green, blue);
}

HFONT create_ui_font(int point_size, int weight, bool italic = false) {
    HDC screen = GetDC(nullptr);
    int height = -MulDiv(point_size, GetDeviceCaps(screen, LOGPIXELSY), 72);
    ReleaseDC(nullptr, screen);
    return CreateFontW(height, 0, 0, 0, weight, italic, FALSE, FALSE, DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                       DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
}

void fill_rect(HDC dc, const RECT& rect, COLORREF color) {
    HBRUSH brush = CreateSolidBrush(color);
    FillRect(dc, &rect, brush);
    DeleteObject(brush);
}

void fill_vertical_gradient(HDC dc, const RECT& rect, COLORREF top, COLORREF bottom) {
    int height = std::max(1, static_cast<int>(rect.bottom - rect.top));
    for (int y = 0; y < height; ++y) {
        RECT line{rect.left, rect.top + y, rect.right, rect.top + y + 1};
        fill_rect(dc, line, blend(top, bottom, y, height));
    }
}

void fill_horizontal_gradient(HDC dc, const RECT& rect, COLORREF left, COLORREF right) {
    int width = std::max(1, static_cast<int>(rect.right - rect.left));
    for (int x = 0; x < width; ++x) {
        RECT line{rect.left + x, rect.top, rect.left + x + 1, rect.bottom};
        fill_rect(dc, line, blend(left, right, x, width));
    }
}

void draw_round_rect(HDC dc, const RECT& rect, COLORREF fill, COLORREF border, int radius) {
    HBRUSH brush = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ old_brush = SelectObject(dc, brush);
    HGDIOBJ old_pen = SelectObject(dc, pen);
    RoundRect(dc, rect.left, rect.top, rect.right, rect.bottom, radius, radius);
    SelectObject(dc, old_pen);
    SelectObject(dc, old_brush);
    DeleteObject(pen);
    DeleteObject(brush);
}

void draw_line(HDC dc, int x1, int y1, int x2, int y2, COLORREF color, int width = 1) {
    HPEN pen = CreatePen(PS_SOLID, width, color);
    HGDIOBJ old_pen = SelectObject(dc, pen);
    MoveToEx(dc, x1, y1, nullptr);
    LineTo(dc, x2, y2);
    SelectObject(dc, old_pen);
    DeleteObject(pen);
}

void draw_text(HDC dc,
               const std::wstring& text,
               RECT rect,
               HFONT font,
               COLORREF color,
               UINT format) {
    HGDIOBJ old_font = font ? SelectObject(dc, font) : nullptr;
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    DrawTextW(dc, text.c_str(), -1, &rect, format);
    if (old_font) {
        SelectObject(dc, old_font);
    }
}

void draw_glow_circle(HDC dc, int center_x, int center_y, int radius, COLORREF color) {
    for (int step = 4; step >= 1; --step) {
        int current = radius * step / 4;
        COLORREF glow = blend(RGB(2, 7, 24), color, step, 8);
        HBRUSH brush = CreateSolidBrush(glow);
        HPEN pen = CreatePen(PS_SOLID, 1, glow);
        HGDIOBJ old_brush = SelectObject(dc, brush);
        HGDIOBJ old_pen = SelectObject(dc, pen);
        Ellipse(dc, center_x - current, center_y - current, center_x + current, center_y + current);
        SelectObject(dc, old_pen);
        SelectObject(dc, old_brush);
        DeleteObject(pen);
        DeleteObject(brush);
    }
}

void draw_polyline(HDC dc, const POINT* points, int count, COLORREF color, int width = 1) {
    HPEN pen = CreatePen(PS_SOLID, width, color);
    HGDIOBJ old_pen = SelectObject(dc, pen);
    Polyline(dc, points, count);
    SelectObject(dc, old_pen);
    DeleteObject(pen);
}

void draw_arrow_icon(HDC dc, int x, int y, int size, COLORREF color, int width) {
    draw_line(dc, x, y + size, x, y + size / 4, color, width);
    draw_line(dc, x, y + size / 4, x - size / 3, y + size / 2, color, width);
    draw_line(dc, x, y + size / 4, x + size / 3, y + size / 2, color, width);
}

void draw_particles(HDC dc) {
    constexpr POINT points[] = {
        {455, 82}, {512, 114}, {598, 70}, {646, 138}, {430, 185},
        {530, 224}, {668, 246}, {360, 118}, {622, 188}, {486, 42}
    };
    for (const POINT& point : points) {
        draw_glow_circle(dc, point.x, point.y, 3, ColorCyan);
    }
    for (int x = 430; x <= 640; x += 32) {
        draw_line(dc, x, 70 + (x % 5) * 18, x, 160 + (x % 7) * 8, RGB(13, 73, 160));
        draw_glow_circle(dc, x, 74 + (x % 5) * 18, 4, ColorBlue);
    }
}

void draw_background(HDC dc) {
    RECT full{0, 0, UpdaterClientWidth, UpdaterClientHeight};
    fill_vertical_gradient(dc, full, RGB(2, 7, 24), RGB(3, 14, 44));
    RECT top_glow{0, 0, UpdaterClientWidth, 210};
    fill_horizontal_gradient(dc, top_glow, RGB(5, 14, 42), RGB(0, 18, 55));
    for (int offset = 0; offset < 4; ++offset) {
        draw_line(dc, 255, 70 + offset, 370, 130 + offset, RGB(14, 54, 154), 2);
        draw_line(dc, 300, 80 + offset, 416, 151 + offset, RGB(75, 45, 160), 1);
    }
    draw_glow_circle(dc, 360, 478, 140, ColorBlue);
    draw_particles(dc);
}

void draw_title_icon(HDC dc) {
    RECT box{78, 76, 122, 120};
    draw_round_rect(dc, box, RGB(9, 44, 124), RGB(48, 117, 255), 20);
    draw_glow_circle(dc, 100, 98, 22, ColorBlue);
    draw_arrow_icon(dc, 100, 86, 22, RGB(128, 238, 255), 4);
}

void draw_cube(HDC dc) {
    POINT front[]{{510, 120}, {586, 92}, {632, 136}, {620, 216}, {545, 238}, {492, 192}, {510, 120}};
    POINT back[]{{552, 106}, {617, 132}, {604, 202}, {545, 238}, {620, 216}, {632, 136}};
    draw_glow_circle(dc, 560, 206, 86, ColorCyan);
    draw_polyline(dc, front, 7, RGB(82, 220, 255), 2);
    draw_polyline(dc, back, 6, RGB(28, 124, 255), 1);
    draw_line(dc, 510, 120, 552, 106, RGB(51, 183, 255));
    draw_line(dc, 586, 92, 617, 132, RGB(51, 183, 255));
    draw_line(dc, 492, 192, 604, 202, RGB(27, 111, 255));
    draw_arrow_icon(dc, 560, 135, 54, RGB(236, 252, 255), 9);
    HPEN orbit_pen = CreatePen(PS_SOLID, 2, RGB(24, 108, 245));
    HGDIOBJ old_pen = SelectObject(dc, orbit_pen);
    Arc(dc, 432, 146, 704, 252, 704, 182, 430, 206);
    Arc(dc, 420, 170, 680, 286, 420, 220, 670, 198);
    SelectObject(dc, old_pen);
    DeleteObject(orbit_pen);
    draw_glow_circle(dc, 458, 226, 7, ColorCyan);
    draw_glow_circle(dc, 660, 180, 5, ColorBlue);
    RECT base{468, 284, 642, 322};
    draw_round_rect(dc, base, RGB(4, 27, 80), RGB(28, 96, 219), 28);
    draw_glow_circle(dc, 555, 294, 52, ColorCyan);
}

void draw_file_icon(HDC dc) {
    RECT icon{90, 286, 130, 326};
    draw_round_rect(dc, icon, RGB(22, 74, 180), RGB(59, 136, 255), 10);
    POINT fold[]{{118, 286}, {130, 298}, {118, 298}};
    HBRUSH brush = CreateSolidBrush(RGB(83, 169, 255));
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(83, 169, 255));
    HGDIOBJ old_brush = SelectObject(dc, brush);
    HGDIOBJ old_pen = SelectObject(dc, pen);
    Polygon(dc, fold, 3);
    SelectObject(dc, old_pen);
    SelectObject(dc, old_brush);
    DeleteObject(pen);
    DeleteObject(brush);
    draw_arrow_icon(dc, 110, 299, 15, RGB(238, 252, 255), 3);
}

void draw_progress_bar(HDC dc, int percent, HFONT font) {
    RECT track = progress_rect();
    draw_round_rect(dc, track, RGB(34, 45, 82), RGB(12, 25, 55), 24);
    RECT fill = track;
    fill.right = fill.left + ((track.right - track.left) * std::clamp(percent, 0, 100)) / 100;
    if (fill.right > fill.left) {
        fill_horizontal_gradient(dc, fill, RGB(111, 86, 255), ColorCyan);
        draw_round_rect(dc, fill, RGB(49, 154, 255), ColorCyan, 24);
        RECT glow{std::max(fill.left, fill.right - 18), fill.top - 4, fill.right + 16, fill.bottom + 4};
        draw_round_rect(dc, glow, RGB(42, 194, 255), RGB(42, 194, 255), 22);
    }
    draw_text(dc, std::to_wstring(percent) + L"%", track, font, RGB(255, 255, 255),
              DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

void draw_cancel_button(HDC dc, const RECT& button, bool hovered, bool pressed, bool disabled, HFONT font) {
    COLORREF border = disabled ? RGB(95, 67, 83) : (pressed ? RGB(255, 128, 112) : ColorDanger);
    COLORREF fill = hovered && !disabled ? RGB(38, 31, 62) : RGB(14, 25, 58);
    draw_round_rect(dc, button, fill, border, 28);
    int center_y = (button.top + button.bottom) / 2;
    int icon_x = button.left + 27;
    draw_line(dc, icon_x - 6, center_y - 6, icon_x + 6, center_y + 6, border, 2);
    draw_line(dc, icon_x + 6, center_y - 6, icon_x - 6, center_y + 6, border, 2);
    RECT text_rect{button.left + 44, button.top, button.right - 12, button.bottom};
    draw_text(dc, L"取消", text_rect, font, border, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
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
    if (hero_font_) {
        DeleteObject(hero_font_);
    }
    if (number_font_) {
        DeleteObject(number_font_);
    }
}

bool ProgressUi::create() {
    WNDCLASSW window_class{};
    window_class.lpfnWndProc = ProgressUi::window_proc;
    window_class.hInstance = GetModuleHandleW(nullptr);
    window_class.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    window_class.lpszClassName = WindowClassName;
    RegisterClassW(&window_class);

    hero_font_ = create_ui_font(30, FW_HEAVY, true);
    title_font_ = create_ui_font(13, FW_SEMIBOLD);
    body_font_ = create_ui_font(10, FW_NORMAL);
    number_font_ = create_ui_font(16, FW_SEMIBOLD);

    SIZE window_size = updater_window_size_for_client();
    window_ = CreateWindowExW(WS_EX_APPWINDOW, WindowClassName, title_.c_str(), WS_POPUP,
                              CW_USEDEFAULT, CW_USEDEFAULT, window_size.cx, window_size.cy,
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
    total_size_ = total_size;
    file_size_ = format_download_size_progress(downloaded_bytes_, total_size_);
    request_repaint(true);
    pump();
}

void ProgressUi::set_download_stats(std::uint64_t downloaded, std::uint64_t total_size) {
    downloaded_bytes_ = downloaded;
    if (download_started_at_ == 0 && downloaded > 0) {
        download_started_at_ = GetTickCount();
    }
    if (total_size > 0) {
        total_size_ = total_size;
        set_progress(percentage_from_bytes(downloaded, total_size));
    }
    file_size_ = format_download_size_progress(downloaded_bytes_, total_size_);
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

void ProgressUi::request_cancel() {
    cancelled_ = true;
    cancel_pressed_ = false;
    cancel_hovered_ = false;
    request_repaint(true);
    pump();
}

void ProgressUi::paint(HDC device_context) {
    RECT client{};
    GetClientRect(window_, &client);
    int width = client.right - client.left;
    int height = client.bottom - client.top;
    MemoryDc buffer(device_context, width, height);
    HDC dc = buffer.valid() ? buffer.dc : device_context;

    draw_background(dc);
    draw_title_icon(dc);
    draw_cube(dc);

    RECT title_rect{78, 142, 360, 190};
    draw_text(dc, L"自动更新器", title_rect, hero_font_, ColorText,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    RECT subtitle_rect{78, 198, 410, 226};
    draw_text(dc, status_text_, subtitle_rect, title_font_, ColorMuted,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    draw_line(dc, 78, 236, 102, 236, ColorBlue, 2);
    draw_line(dc, 106, 236, 124, 236, ColorCyan, 2);
    draw_line(dc, 128, 236, 148, 236, RGB(19, 56, 134), 2);

    RECT card = info_card_rect();
    draw_round_rect(dc, card, RGB(9, 20, 55), RGB(67, 94, 158), 18);
    RECT card_glow{card.left, card.bottom - 72, card.right, card.bottom};
    fill_vertical_gradient(dc, card_glow, RGB(7, 20, 54), RGB(5, 11, 31));

    draw_file_icon(dc);
    RECT file_rect{146, 282, 410, 312};
    draw_text(dc, file_name_, file_rect, title_font_, RGB(255, 255, 255),
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    RECT safe_rect{146, 316, 360, 338};
    draw_text(dc, L"安全校验  ·  稳定版", safe_rect, body_font_, ColorMuted,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    draw_progress_bar(dc, progress_percent_, title_font_);

    RECT speed_label{120, 384, 214, 404};
    RECT speed_value{120, 408, 254, 434};
    draw_glow_circle(dc, 96, 408, 14, ColorBlue);
    draw_text(dc, L"下载速度", speed_label, body_font_, ColorMuted, DT_LEFT | DT_SINGLELINE);
    draw_text(dc, speed_text_, speed_value, number_font_, RGB(189, 207, 255), DT_LEFT | DT_SINGLELINE);

    draw_line(dc, 304, 388, 304, 424, RGB(48, 75, 144));
    RECT size_label{362, 384, 470, 404};
    RECT size_value{362, 408, 540, 434};
    draw_round_rect(dc, RECT{324, 396, 348, 424}, RGB(8, 45, 124), ColorBlue, 5);
    draw_line(dc, 329, 415, 343, 415, ColorCyan, 2);
    draw_text(dc, L"文件大小", size_label, body_font_, ColorMuted, DT_LEFT | DT_SINGLELINE);
    draw_text(dc, file_size_, size_value, number_font_, RGB(189, 207, 255),
              DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);

    draw_cancel_button(dc, cancel_button_rect(), cancel_hovered_, cancel_pressed_, cancelled_, title_font_);

    RECT close = close_button_rect();
    COLORREF close_color = close_hovered_ ? RGB(255, 112, 104) : RGB(138, 166, 220);
    draw_line(dc, close.left + 9, close.top + 9, close.right - 9, close.bottom - 9, close_color, 2);
    draw_line(dc, close.right - 9, close.top + 9, close.left + 9, close.bottom - 9, close_color, 2);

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

bool ProgressUi::is_close_button_point(POINT point) const {
    RECT button = close_button_rect();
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
        self->request_cancel();
        return 0;
    }
    if (self && message == WM_MOUSEMOVE) {
        POINT point{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
        bool hovered = self->is_cancel_button_point(point) && !self->cancelled_;
        bool close_hovered = self->is_close_button_point(point);
        if (hovered != self->cancel_hovered_ || close_hovered != self->close_hovered_) {
            self->cancel_hovered_ = hovered;
            self->close_hovered_ = close_hovered;
            TRACKMOUSEEVENT track{sizeof(TRACKMOUSEEVENT), TME_LEAVE, hwnd, 0};
            TrackMouseEvent(&track);
            self->request_repaint(true);
        }
        return 0;
    }
    if (self && message == WM_MOUSELEAVE) {
        self->cancel_hovered_ = false;
        self->close_hovered_ = false;
        self->cancel_pressed_ = false;
        self->request_repaint(true);
        return 0;
    }
    if (self && message == WM_LBUTTONDOWN) {
        POINT point{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
        if (self->is_close_button_point(point)) {
            self->request_cancel();
            return 0;
        }
        if (!self->cancelled_ && self->is_cancel_button_point(point)) {
            self->cancel_pressed_ = true;
            SetCapture(hwnd);
            self->request_repaint(true);
            return 0;
        }
        ReleaseCapture();
        SendMessageW(hwnd, WM_NCLBUTTONDOWN, HTCAPTION, 0);
        return 0;
    }
    if (self && message == WM_LBUTTONUP) {
        POINT point{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
        bool clicked = self->cancel_pressed_ && self->is_cancel_button_point(point);
        self->cancel_pressed_ = false;
        ReleaseCapture();
        if (clicked && !self->cancelled_) {
            self->request_cancel();
            return 0;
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
