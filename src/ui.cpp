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
constexpr int AntialiasScale = 2;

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

void draw_round_rect_outline(HDC dc, const RECT& rect, COLORREF border, int radius, int width) {
    HBRUSH brush = static_cast<HBRUSH>(GetStockObject(NULL_BRUSH));
    HPEN pen = CreatePen(PS_SOLID, width, border);
    HGDIOBJ old_brush = SelectObject(dc, brush);
    HGDIOBJ old_pen = SelectObject(dc, pen);
    RoundRect(dc, rect.left, rect.top, rect.right, rect.bottom, radius, radius);
    SelectObject(dc, old_pen);
    SelectObject(dc, old_brush);
    DeleteObject(pen);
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
        {486, 42}, {430, 74}, {455, 82}, {512, 114}, {590, 72},
        {598, 70}, {646, 138}, {430, 185}, {526, 156}, {622, 188}
    };
    for (const POINT& point : points) {
        draw_glow_circle(dc, point.x, point.y, 2, ColorCyan);
    }
    for (int x = 430; x <= 622; x += 32) {
        int top = 72 + (x % 5) * 18;
        int bottom = 168 + (x % 7) * 8;
        draw_line(dc, x, top, x, bottom, RGB(12, 62, 145));
        draw_glow_circle(dc, x, top, 3, ColorBlue);
    }
}

void draw_background(HDC dc) {
    RECT full{0, 0, UpdaterClientWidth, UpdaterClientHeight};
    fill_vertical_gradient(dc, full, RGB(2, 7, 24), RGB(3, 14, 44));
    RECT top_glow{0, 0, UpdaterClientWidth, 212};
    fill_horizontal_gradient(dc, top_glow, RGB(4, 12, 38), RGB(0, 19, 58));
    RECT lower_band{0, 210, UpdaterClientWidth, UpdaterClientHeight};
    fill_vertical_gradient(dc, lower_band, RGB(4, 13, 43), RGB(2, 7, 24));
    for (int offset = 0; offset < 3; ++offset) {
        draw_line(dc, 255, 71 + offset, 371, 132 + offset, RGB(20, 78, 185), 3);
        draw_line(dc, 300, 81 + offset, 417, 151 + offset, RGB(82, 47, 178), 2);
    }
    draw_glow_circle(dc, 360, 478, 132, ColorBlue);
    draw_particles(dc);
}

void draw_title_icon(HDC dc) {
    RECT shadow{80, 78, 122, 120};
    draw_round_rect(dc, shadow, RGB(4, 22, 66), RGB(9, 35, 110), 18);
    RECT box{78, 76, 120, 118};
    draw_round_rect(dc, box, RGB(14, 64, 160), RGB(49, 128, 255), 18);
    RECT inner{84, 82, 114, 112};
    draw_round_rect(dc, inner, RGB(8, 37, 106), RGB(27, 101, 230), 14);
    draw_glow_circle(dc, 99, 97, 14, ColorBlue);
    draw_arrow_icon(dc, 99, 88, 18, RGB(143, 245, 255), 4);
}

void draw_cube(HDC dc) {
    POINT front[]{{512, 122}, {588, 92}, {632, 134}, {620, 216}, {544, 238}, {494, 192}, {512, 122}};
    POINT back[]{{552, 106}, {617, 132}, {604, 202}, {544, 238}, {620, 216}, {632, 134}};
    draw_glow_circle(dc, 560, 202, 92, RGB(42, 212, 228));
    draw_glow_circle(dc, 560, 202, 58, ColorBlue);
    draw_polyline(dc, front, 7, RGB(94, 231, 255), 2);
    draw_polyline(dc, back, 6, RGB(31, 129, 255), 1);
    draw_line(dc, 512, 122, 552, 106, RGB(51, 183, 255));
    draw_line(dc, 588, 92, 617, 132, RGB(51, 183, 255));
    draw_line(dc, 494, 192, 604, 202, RGB(28, 118, 255));
    draw_arrow_icon(dc, 560, 136, 52, RGB(240, 253, 255), 9);
    HPEN orbit_pen = CreatePen(PS_SOLID, 2, RGB(24, 108, 245));
    HGDIOBJ old_pen = SelectObject(dc, orbit_pen);
    Arc(dc, 432, 146, 704, 252, 704, 182, 430, 206);
    Arc(dc, 420, 170, 680, 286, 420, 220, 670, 198);
    SelectObject(dc, old_pen);
    DeleteObject(orbit_pen);
    draw_glow_circle(dc, 458, 226, 6, ColorCyan);
    draw_glow_circle(dc, 660, 180, 5, ColorBlue);
}

void draw_file_icon(HDC dc) {
    RECT icon{90, 286, 130, 326};
    draw_round_rect(dc, icon, RGB(21, 82, 195), RGB(75, 155, 255), 9);
    RECT shine{92, 288, 128, 304};
    fill_vertical_gradient(dc, shine, RGB(42, 118, 230), RGB(21, 82, 195));
    POINT fold[]{{118, 286}, {130, 298}, {118, 298}};
    HBRUSH brush = CreateSolidBrush(RGB(93, 185, 255));
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(93, 185, 255));
    HGDIOBJ old_brush = SelectObject(dc, brush);
    HGDIOBJ old_pen = SelectObject(dc, pen);
    Polygon(dc, fold, 3);
    SelectObject(dc, old_pen);
    SelectObject(dc, old_brush);
    DeleteObject(pen);
    DeleteObject(brush);
    draw_arrow_icon(dc, 110, 299, 15, RGB(245, 253, 255), 3);
}

void draw_progress_bar(HDC dc, int percent, HFONT font) {
    RECT track = progress_rect();
    draw_round_rect(dc, track, RGB(38, 51, 92), RGB(28, 41, 78), 24);
    RECT fill = track;
    fill.right = fill.left + ((track.right - track.left) * std::clamp(percent, 0, 100)) / 100;
    if (fill.right > fill.left) {
        draw_round_rect(dc, fill, RGB(39, 165, 255), ColorCyan, 24);
        RECT hot{std::max(fill.left, fill.right - 34), fill.top, fill.right, fill.bottom};
        draw_round_rect(dc, hot, RGB(42, 204, 255), RGB(42, 204, 255), 24);
        int knob_x = std::clamp(fill.right, track.left + 12, track.right - 12);
        draw_glow_circle(dc, knob_x, (track.top + track.bottom) / 2, 18, ColorCyan);
        HBRUSH knob_brush = CreateSolidBrush(RGB(42, 203, 255));
        HPEN knob_pen = CreatePen(PS_SOLID, 1, RGB(42, 203, 255));
        HGDIOBJ old_brush = SelectObject(dc, knob_brush);
        HGDIOBJ old_pen = SelectObject(dc, knob_pen);
        Ellipse(dc, knob_x - 16, track.top - 3, knob_x + 16, track.bottom + 3);
        SelectObject(dc, old_pen);
        SelectObject(dc, old_brush);
        DeleteObject(knob_pen);
        DeleteObject(knob_brush);
    }
    draw_text(dc, std::to_wstring(percent) + L"%", track, font, RGB(255, 255, 255),
              DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

void draw_cancel_button(HDC dc, const RECT& button, bool hovered, bool pressed, bool disabled, HFONT font) {
    COLORREF border = disabled ? RGB(95, 67, 83) : (pressed ? RGB(255, 139, 122) : ColorDanger);
    COLORREF fill = hovered && !disabled ? RGB(33, 24, 52) : RGB(13, 24, 55);
    draw_round_rect(dc, button, fill, border, 26);
    RECT inner{button.left + 1, button.top + 1, button.right - 1, button.bottom - 1};
    draw_round_rect_outline(dc, inner, RGB(47, 58, 105), 24, 1);
    int center_y = (button.top + button.bottom) / 2;
    int icon_x = button.left + 26;
    draw_line(dc, icon_x - 6, center_y - 6, icon_x + 6, center_y + 6, border, 2);
    draw_line(dc, icon_x + 6, center_y - 6, icon_x - 6, center_y + 6, border, 2);
    RECT text_rect{button.left + 44, button.top - 1, button.right - 12, button.bottom};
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

    hero_font_ = create_ui_font(31, FW_HEAVY, true);
    title_font_ = create_ui_font(13, FW_BOLD);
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
    MemoryDc buffer(device_context, width * AntialiasScale, height * AntialiasScale);
    HDC dc = buffer.valid() ? buffer.dc : device_context;
    XFORM old_transform{};
    bool transformed = false;
    if (buffer.valid()) {
        SetGraphicsMode(dc, GM_ADVANCED);
        XFORM scale{};
        scale.eM11 = static_cast<FLOAT>(AntialiasScale);
        scale.eM22 = static_cast<FLOAT>(AntialiasScale);
        scale.eM12 = 0.0f;
        scale.eM21 = 0.0f;
        scale.eDx = 0.0f;
        scale.eDy = 0.0f;
        transformed = GetWorldTransform(dc, &old_transform) && SetWorldTransform(dc, &scale);
    }

    draw_background(dc);
    draw_title_icon(dc);
    draw_cube(dc);

    RECT title_rect{78, 142, 372, 188};
    draw_text(dc, L"自动更新器", title_rect, hero_font_, ColorText,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    RECT subtitle_rect{78, 198, 410, 224};
    draw_text(dc, status_text_, subtitle_rect, title_font_, ColorMuted,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    draw_line(dc, 78, 236, 102, 236, ColorBlue, 2);
    draw_line(dc, 106, 236, 124, 236, ColorCyan, 2);
    draw_line(dc, 128, 236, 148, 236, RGB(19, 56, 134), 2);

    RECT card = info_card_rect();
    RECT card_shadow{card.left + 2, card.top + 3, card.right + 2, card.bottom + 3};
    draw_round_rect(dc, card_shadow, RGB(3, 9, 28), RGB(3, 9, 28), 16);
    draw_round_rect(dc, card, RGB(9, 19, 54), RGB(74, 105, 172), 16);
    RECT card_glow{card.left + 1, card.bottom - 70, card.right - 1, card.bottom - 1};
    fill_vertical_gradient(dc, card_glow, RGB(8, 20, 54), RGB(5, 11, 31));
    draw_line(dc, card.left + 1, card.top + 1, card.right - 1, card.top + 1, RGB(99, 129, 210));

    draw_file_icon(dc);
    RECT file_rect{146, 283, 526, 312};
    draw_text(dc, file_name_, file_rect, title_font_, RGB(255, 255, 255),
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    RECT safe_rect{146, 315, 360, 337};
    draw_text(dc, L"安全校验  ·  稳定版", safe_rect, body_font_, ColorMuted,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    draw_progress_bar(dc, progress_percent_, title_font_);

    RECT speed_label{120, 386, 214, 404};
    RECT speed_value{120, 407, 254, 434};
    draw_glow_circle(dc, 96, 408, 14, ColorBlue);
    draw_round_rect_outline(dc, RECT{86, 398, 106, 418}, RGB(28, 110, 245), 16, 2);
    draw_text(dc, L"下载速度", speed_label, body_font_, ColorMuted, DT_LEFT | DT_SINGLELINE);
    draw_text(dc, speed_text_, speed_value, number_font_, RGB(202, 219, 255), DT_LEFT | DT_SINGLELINE);

    draw_line(dc, 304, 388, 304, 424, RGB(48, 75, 144));
    RECT size_label{362, 386, 470, 404};
    RECT size_value{362, 407, 540, 434};
    draw_round_rect(dc, RECT{324, 396, 348, 424}, RGB(8, 45, 124), ColorBlue, 5);
    draw_line(dc, 329, 415, 343, 415, ColorCyan, 2);
    draw_text(dc, L"文件大小", size_label, body_font_, ColorMuted, DT_LEFT | DT_SINGLELINE);
    draw_text(dc, file_size_, size_value, number_font_, RGB(202, 219, 255),
              DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);

    draw_cancel_button(dc, cancel_button_rect(), cancel_hovered_, cancel_pressed_, cancelled_, title_font_);

    RECT close = close_button_rect();
    COLORREF close_color = close_hovered_ ? RGB(255, 112, 104) : RGB(138, 166, 220);
    draw_line(dc, close.left + 9, close.top + 9, close.right - 9, close.bottom - 9, close_color, 2);
    draw_line(dc, close.right - 9, close.top + 9, close.left + 9, close.bottom - 9, close_color, 2);

    if (buffer.valid()) {
        if (transformed) {
            SetWorldTransform(dc, &old_transform);
        }
        SetStretchBltMode(device_context, HALFTONE);
        SetBrushOrgEx(device_context, 0, 0, nullptr);
        StretchBlt(device_context, 0, 0, width, height,
                   buffer.dc, 0, 0, width * AntialiasScale, height * AntialiasScale, SRCCOPY);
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
