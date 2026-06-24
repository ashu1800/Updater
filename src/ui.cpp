#include "ui.h"

#include "ui_format.h"
#include "ui_layout.h"

#include <algorithm>
#include <objidl.h>
#include <propidl.h>
#include <gdiplus.h>
#include <windowsx.h>

namespace {

using Gdiplus::Color;
using Gdiplus::Font;
using Gdiplus::FontFamily;
using Gdiplus::FontStyleBold;
using Gdiplus::FontStyleBoldItalic;
using Gdiplus::FontStyleRegular;
using Gdiplus::Graphics;
using Gdiplus::GraphicsPath;
using Gdiplus::LinearGradientBrush;
using Gdiplus::Pen;
using Gdiplus::PointF;
using Gdiplus::Rect;
using Gdiplus::RectF;
using Gdiplus::SmoothingModeAntiAlias;
using Gdiplus::SolidBrush;
using Gdiplus::StringAlignmentCenter;
using Gdiplus::StringAlignmentNear;
using Gdiplus::StringAlignment;
using Gdiplus::StringFormat;
using Gdiplus::TextRenderingHintClearTypeGridFit;
using Gdiplus::UnitPixel;

constexpr wchar_t WindowClassName[] = L"LightweightUpdaterWindow";
constexpr ULONGLONG RepaintIntervalMs = 100;

Color argb(BYTE alpha, BYTE red, BYTE green, BYTE blue) {
    return Color(alpha, red, green, blue);
}

Color text_color() {
    return argb(255, 236, 246, 255);
}

Color muted_color() {
    return argb(255, 151, 176, 230);
}

Color blue_color() {
    return argb(255, 27, 105, 255);
}

Color cyan_color() {
    return argb(255, 54, 226, 255);
}

Color danger_color() {
    return argb(255, 255, 97, 82);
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

RectF rectf(float left, float top, float right, float bottom) {
    return RectF(left, top, right - left, bottom - top);
}

RectF rectf(const RECT& rect) {
    return rectf(static_cast<float>(rect.left),
                 static_cast<float>(rect.top),
                 static_cast<float>(rect.right),
                 static_cast<float>(rect.bottom));
}

void add_rounded_rect(GraphicsPath& path, const RectF& rect, float radius) {
    float diameter = radius * 2.0f;
    path.AddArc(rect.X, rect.Y, diameter, diameter, 180.0f, 90.0f);
    path.AddArc(rect.X + rect.Width - diameter, rect.Y, diameter, diameter, 270.0f, 90.0f);
    path.AddArc(rect.X + rect.Width - diameter, rect.Y + rect.Height - diameter, diameter, diameter, 0.0f, 90.0f);
    path.AddArc(rect.X, rect.Y + rect.Height - diameter, diameter, diameter, 90.0f, 90.0f);
    path.CloseFigure();
}

void fill_round_rect(Graphics& graphics, const RectF& rect, float radius, const Color& fill, const Color& border) {
    GraphicsPath path;
    add_rounded_rect(path, rect, radius);
    SolidBrush brush(fill);
    Pen pen(border, 1.0f);
    graphics.FillPath(&brush, &path);
    graphics.DrawPath(&pen, &path);
}

void stroke_round_rect(Graphics& graphics, const RectF& rect, float radius, const Color& border, float width) {
    GraphicsPath path;
    add_rounded_rect(path, rect, radius);
    Pen pen(border, width);
    graphics.DrawPath(&pen, &path);
}

void draw_line(Graphics& graphics, float x1, float y1, float x2, float y2, const Color& color, float width = 1.0f) {
    Pen pen(color, width);
    graphics.DrawLine(&pen, x1, y1, x2, y2);
}

void draw_text(Graphics& graphics,
               const std::wstring& text,
               const RectF& rect,
               Font& font,
               const Color& color,
               StringAlignment horizontal,
               StringAlignment vertical = StringAlignmentNear,
               bool ellipsis = false) {
    StringFormat format;
    format.SetAlignment(horizontal);
    format.SetLineAlignment(vertical);
    format.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
    if (ellipsis) {
        format.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
    }
    SolidBrush brush(color);
    graphics.DrawString(text.c_str(), -1, &font, rect, &format, &brush);
}

void draw_text_shadow(Graphics& graphics,
                      const std::wstring& text,
                      const RectF& rect,
                      Font& font,
                      const Color& color,
                      StringAlignment horizontal,
                      StringAlignment vertical = StringAlignmentNear,
                      bool ellipsis = false) {
    RectF shadow = rect;
    shadow.X += 1.0f;
    shadow.Y += 2.0f;
    draw_text(graphics, text, shadow, font, argb(180, 0, 3, 18), horizontal, vertical, ellipsis);
    draw_text(graphics, text, rect, font, color, horizontal, vertical, ellipsis);
}

void draw_glow_circle(Graphics& graphics, float center_x, float center_y, float radius, const Color& color, BYTE alpha = 90) {
    for (int step = 4; step >= 1; --step) {
        float current = radius * static_cast<float>(step) / 4.0f;
        BYTE current_alpha = static_cast<BYTE>(alpha / (5 - step));
        SolidBrush brush(argb(current_alpha, color.GetR(), color.GetG(), color.GetB()));
        graphics.FillEllipse(&brush, center_x - current, center_y - current, current * 2.0f, current * 2.0f);
    }
}

void draw_arrow_icon(Graphics& graphics, float x, float y, float size, const Color& color, float width) {
    Pen pen(color, width);
    pen.SetStartCap(Gdiplus::LineCapRound);
    pen.SetEndCap(Gdiplus::LineCapRound);
    graphics.DrawLine(&pen, x, y + size, x, y + size * 0.25f);
    graphics.DrawLine(&pen, x, y + size * 0.25f, x - size * 0.34f, y + size * 0.52f);
    graphics.DrawLine(&pen, x, y + size * 0.25f, x + size * 0.34f, y + size * 0.52f);
}

void draw_background(Graphics& graphics) {
    Rect full(0, 0, UpdaterClientWidth, UpdaterClientHeight);
    LinearGradientBrush background(full, argb(255, 2, 7, 24), argb(255, 3, 14, 44), Gdiplus::LinearGradientModeVertical);
    graphics.FillRectangle(&background, full);

    Rect top(0, 0, UpdaterClientWidth, 212);
    LinearGradientBrush top_brush(top, argb(235, 4, 12, 38), argb(235, 0, 19, 58), Gdiplus::LinearGradientModeHorizontal);
    graphics.FillRectangle(&top_brush, top);

    Rect lower(0, 210, UpdaterClientWidth, UpdaterClientHeight - 210);
    LinearGradientBrush lower_brush(lower, argb(240, 4, 13, 43), argb(255, 2, 7, 24), Gdiplus::LinearGradientModeVertical);
    graphics.FillRectangle(&lower_brush, lower);

    draw_glow_circle(graphics, 360, 478, 132, blue_color(), 90);
    draw_glow_circle(graphics, 542, 203, 96, cyan_color(), 62);

    for (int offset = 0; offset < 3; ++offset) {
        draw_line(graphics, 260, 72 + offset, 370, 130 + offset, argb(145, 20, 78, 185), 2.5f);
        draw_line(graphics, 304, 84 + offset, 410, 150 + offset, argb(130, 82, 47, 178), 1.8f);
    }

    constexpr POINT particles[] = {
        {486, 42}, {430, 74}, {455, 82}, {512, 114}, {582, 72},
        {590, 70}, {618, 138}, {430, 185}, {526, 156}, {604, 188}
    };
    for (const POINT& particle : particles) {
        draw_glow_circle(graphics, static_cast<float>(particle.x), static_cast<float>(particle.y), 3.0f, cyan_color(), 120);
    }
    for (int x = 430; x <= 590; x += 32) {
        int top_y = 72 + (x % 5) * 18;
        int bottom_y = 168 + (x % 7) * 8;
        draw_line(graphics, static_cast<float>(x), static_cast<float>(top_y),
                  static_cast<float>(x), static_cast<float>(bottom_y), argb(90, 12, 62, 145));
        draw_glow_circle(graphics, static_cast<float>(x), static_cast<float>(top_y), 4.0f, blue_color(), 100);
    }
}

void draw_title_icon(Graphics& graphics) {
    fill_round_rect(graphics, rectf(80, 78, 122, 120), 14.0f, argb(160, 4, 22, 66), argb(120, 9, 35, 110));
    fill_round_rect(graphics, rectf(78, 76, 120, 118), 14.0f, argb(255, 14, 64, 160), argb(255, 49, 128, 255));
    fill_round_rect(graphics, rectf(84, 82, 114, 112), 11.0f, argb(255, 8, 37, 106), argb(255, 27, 101, 230));
    draw_glow_circle(graphics, 99, 97, 16.0f, blue_color(), 115);
    draw_arrow_icon(graphics, 99, 88, 18.0f, argb(255, 143, 245, 255), 4.0f);
}

void draw_cube(Graphics& graphics) {
    draw_glow_circle(graphics, 548, 202, 78.0f, argb(255, 42, 212, 228), 64);
    draw_glow_circle(graphics, 548, 202, 48.0f, blue_color(), 72);

    PointF front[] = {
        {506, 126}, {574, 100}, {612, 138}, {602, 212}, {536, 232}, {494, 190}, {506, 126}
    };
    PointF back[] = {
        {540, 112}, {596, 134}, {586, 198}, {536, 232}, {602, 212}, {612, 138}
    };
    Pen front_pen(argb(235, 94, 231, 255), 2.0f);
    Pen back_pen(argb(170, 31, 129, 255), 1.2f);
    graphics.DrawLines(&front_pen, front, 7);
    graphics.DrawLines(&back_pen, back, 6);
    draw_line(graphics, 506, 126, 540, 112, argb(210, 51, 183, 255), 1.5f);
    draw_line(graphics, 574, 100, 596, 134, argb(210, 51, 183, 255), 1.5f);
    draw_line(graphics, 494, 190, 586, 198, argb(190, 28, 118, 255), 1.5f);
    draw_arrow_icon(graphics, 552, 138, 48.0f, argb(255, 240, 253, 255), 8.0f);

    Pen orbit(argb(210, 24, 108, 245), 2.0f);
    graphics.DrawArc(&orbit, 424, 148, 224, 96, 190.0f, 300.0f);
    graphics.DrawArc(&orbit, 416, 170, 230, 108, 12.0f, 300.0f);
    draw_glow_circle(graphics, 456, 226, 7.0f, cyan_color(), 120);
    draw_glow_circle(graphics, 626, 180, 5.0f, blue_color(), 120);
}

void draw_file_icon(Graphics& graphics, float x, float y) {
    RectF icon = rectf(x, y, x + 40.0f, y + 40.0f);
    fill_round_rect(graphics, icon, 8.0f, argb(255, 21, 82, 195), argb(255, 75, 155, 255));
    LinearGradientBrush shine(rectf(x + 2.0f, y + 2.0f, x + 38.0f, y + 18.0f), argb(170, 68, 145, 255), argb(0, 21, 82, 195), Gdiplus::LinearGradientModeVertical);
    graphics.FillRectangle(&shine, rectf(x + 2.0f, y + 2.0f, x + 38.0f, y + 18.0f));
    PointF fold[] = {{x + 28.0f, y}, {x + 40.0f, y + 12.0f}, {x + 28.0f, y + 12.0f}};
    SolidBrush fold_brush(argb(255, 93, 185, 255));
    graphics.FillPolygon(&fold_brush, fold, 3);
    draw_arrow_icon(graphics, x + 20.0f, y + 13.0f, 15.0f, argb(255, 245, 253, 255), 3.0f);
}

void draw_small_speed_icon(Graphics& graphics, float x, float y) {
    draw_glow_circle(graphics, x + 10.0f, y + 10.0f, 14.0f, blue_color(), 95);
    stroke_round_rect(graphics, rectf(x, y, x + 20.0f, y + 20.0f), 8.0f, argb(210, 28, 110, 245), 2.0f);
    Pen dot_pen(argb(220, 54, 226, 255), 2.0f);
    graphics.DrawEllipse(&dot_pen, x + 6.0f, y + 6.0f, 8.0f, 8.0f);
}

void draw_small_file_size_icon(Graphics& graphics, float x, float y) {
    RectF icon = rectf(x, y, x + 24.0f, y + 28.0f);
    fill_round_rect(graphics, icon, 4.0f, argb(255, 8, 45, 124), blue_color());
    LinearGradientBrush top(rectf(x + 3.0f, y + 3.0f, x + 21.0f, y + 11.0f), argb(190, 21, 95, 210), argb(30, 35, 145, 255), Gdiplus::LinearGradientModeHorizontal);
    graphics.FillRectangle(&top, rectf(x + 3.0f, y + 3.0f, x + 21.0f, y + 11.0f));
    draw_line(graphics, x + 6.0f, y + 19.0f, x + 18.0f, y + 19.0f, cyan_color(), 2.0f);
}

void draw_progress_bar(Graphics& graphics, int percent, Font& font) {
    RECT raw = progress_rect();
    RectF track = rectf(raw);
    fill_round_rect(graphics, rectf(track.X + 1.0f, track.Y + 2.0f, track.X + track.Width + 1.0f, track.Y + track.Height + 2.0f),
                    12.0f, argb(140, 6, 11, 32), argb(0, 6, 11, 32));
    fill_round_rect(graphics, track, 12.0f, argb(255, 38, 51, 92), argb(255, 28, 41, 78));

    GraphicsPath clip_path;
    add_rounded_rect(clip_path, track, 12.0f);
    Gdiplus::Region old_clip;
    graphics.GetClip(&old_clip);
    graphics.SetClip(&clip_path);
    LinearGradientBrush track_highlight(rectf(track.X + 8.0f, track.Y + 3.0f, track.X + track.Width - 8.0f, track.Y + 9.0f),
                                        argb(100, 82, 100, 154), argb(12, 82, 100, 154),
                                        Gdiplus::LinearGradientModeVertical);
    graphics.FillRectangle(&track_highlight, rectf(track.X + 8.0f, track.Y + 3.0f, track.X + track.Width - 8.0f, track.Y + 9.0f));
    graphics.SetClip(&old_clip, Gdiplus::CombineModeReplace);

    float fill_width = track.Width * static_cast<float>(std::clamp(percent, 0, 100)) / 100.0f;
    if (fill_width > 0.0f) {
        RectF fill(track.X, track.Y, fill_width, track.Height);
        GraphicsPath fill_clip;
        add_rounded_rect(fill_clip, track, 12.0f);
        graphics.GetClip(&old_clip);
        graphics.SetClip(&fill_clip);
        LinearGradientBrush fill_brush(fill, argb(255, 32, 142, 255), argb(255, 54, 226, 255), Gdiplus::LinearGradientModeHorizontal);
        graphics.FillRectangle(&fill_brush, fill);
        LinearGradientBrush highlight(rectf(fill.X + 7.0f, fill.Y + 3.0f, fill.X + std::max(8.0f, fill.Width - 7.0f), fill.Y + 9.0f),
                                      argb(170, 138, 244, 255), argb(60, 68, 227, 255), Gdiplus::LinearGradientModeHorizontal);
        graphics.FillRectangle(&highlight, rectf(fill.X + 7.0f, fill.Y + 3.0f, fill.X + std::max(8.0f, fill.Width - 7.0f), fill.Y + 9.0f));
        graphics.SetClip(&old_clip, Gdiplus::CombineModeReplace);

        float glow_x = std::clamp(track.X + fill_width, track.X + 12.0f, track.X + track.Width - 12.0f);
        draw_glow_circle(graphics, glow_x, track.Y + track.Height / 2.0f, 14.0f, cyan_color(), 100);
    }

    RectF badge(track.X + track.Width + 12.0f, track.Y - 1.0f, 52.0f, track.Height + 2.0f);
    fill_round_rect(graphics, badge, 12.0f, argb(235, 9, 26, 72), cyan_color());
    draw_text_shadow(graphics, std::to_wstring(percent) + L"%", badge, font, argb(255, 255, 255, 255),
                     StringAlignmentCenter, StringAlignmentCenter);
}

void draw_cancel_button(Graphics& graphics, const RECT& button_rect, bool hovered, bool pressed, bool disabled, Font& font) {
    RectF button = rectf(button_rect);
    Color border = disabled ? argb(255, 95, 67, 83) : (pressed ? argb(255, 255, 139, 122) : danger_color());
    Color fill = hovered && !disabled ? argb(255, 33, 24, 52) : argb(255, 13, 24, 55);
    fill_round_rect(graphics, button, 18.0f, fill, border);
    stroke_round_rect(graphics, rectf(button.X + 1.0f, button.Y + 1.0f, button.X + button.Width - 1.0f, button.Y + button.Height - 1.0f),
                      17.0f, argb(110, 47, 58, 105), 1.0f);
    float center_y = button.Y + button.Height / 2.0f;
    float icon_x = button.X + 28.0f;
    draw_line(graphics, icon_x - 6.0f, center_y - 6.0f, icon_x + 6.0f, center_y + 6.0f, border, 2.0f);
    draw_line(graphics, icon_x + 6.0f, center_y - 6.0f, icon_x - 6.0f, center_y + 6.0f, border, 2.0f);
    draw_text(graphics, L"取消", rectf(button.X + 48.0f, button.Y - 1.0f, button.X + button.Width - 14.0f, button.Y + button.Height),
              font, border, StringAlignmentNear, StringAlignmentCenter);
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

ULONG_PTR gdiplus_token = 0;
int gdiplus_ref_count = 0;

bool start_gdiplus() {
    if (gdiplus_ref_count++ > 0) {
        return true;
    }
    Gdiplus::GdiplusStartupInput input;
    if (Gdiplus::GdiplusStartup(&gdiplus_token, &input, nullptr) != Gdiplus::Ok) {
        --gdiplus_ref_count;
        gdiplus_token = 0;
        return false;
    }
    return true;
}

void stop_gdiplus() {
    if (gdiplus_ref_count <= 0) {
        return;
    }
    --gdiplus_ref_count;
    if (gdiplus_ref_count == 0 && gdiplus_token != 0) {
        Gdiplus::GdiplusShutdown(gdiplus_token);
        gdiplus_token = 0;
    }
}

}  // namespace

ProgressUi::ProgressUi(const std::wstring& title) : title_(title) {}

ProgressUi::~ProgressUi() {
    if (window_) {
        DestroyWindow(window_);
    }
    stop_gdiplus();
}

bool ProgressUi::create() {
    if (!start_gdiplus()) {
        return false;
    }

    WNDCLASSW window_class{};
    window_class.lpfnWndProc = ProgressUi::window_proc;
    window_class.hInstance = GetModuleHandleW(nullptr);
    window_class.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    window_class.lpszClassName = WindowClassName;
    RegisterClassW(&window_class);

    SIZE window_size = updater_window_size_for_client();
    window_ = CreateWindowExW(WS_EX_APPWINDOW, WindowClassName, title_.c_str(), WS_POPUP,
                              CW_USEDEFAULT, CW_USEDEFAULT, window_size.cx, window_size.cy,
                              nullptr, nullptr, GetModuleHandleW(nullptr), this);
    if (!window_) {
        stop_gdiplus();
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
    HDC paint_dc = buffer.valid() ? buffer.dc : device_context;

    Graphics graphics(paint_dc);
    graphics.SetSmoothingMode(SmoothingModeAntiAlias);
    graphics.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);

    FontFamily font_family(L"Microsoft YaHei UI");
    Font hero_font(&font_family, 39.0f, FontStyleBoldItalic, UnitPixel);
    Font title_font(&font_family, 18.0f, FontStyleBold, UnitPixel);
    Font body_font(&font_family, 13.0f, FontStyleRegular, UnitPixel);
    Font number_font(&font_family, 19.0f, FontStyleBold, UnitPixel);

    draw_background(graphics);
    draw_title_icon(graphics);
    draw_cube(graphics);

    draw_text_shadow(graphics, L"自动更新器", rectf(78, 142, 372, 186), hero_font, text_color(),
                     StringAlignmentNear, StringAlignmentCenter);
    draw_text(graphics, status_text_, rectf(78, 198, 410, 224), title_font, muted_color(),
              StringAlignmentNear, StringAlignmentCenter, true);
    draw_line(graphics, 78, 236, 102, 236, blue_color(), 2.0f);
    draw_line(graphics, 106, 236, 124, 236, cyan_color(), 2.0f);
    draw_line(graphics, 128, 236, 148, 236, argb(255, 19, 56, 134), 2.0f);

    RECT raw_card = info_card_rect();
    RectF card = rectf(raw_card);
    fill_round_rect(graphics, rectf(card.X + 2.0f, card.Y + 3.0f, card.X + card.Width + 2.0f, card.Y + card.Height + 3.0f),
                    14.0f, argb(150, 3, 9, 28), argb(0, 3, 9, 28));
    fill_round_rect(graphics, card, 14.0f, argb(247, 9, 19, 54), argb(255, 74, 105, 172));
    LinearGradientBrush card_bottom(rectf(card.X + 1.0f, card.Y + card.Height - 74.0f, card.X + card.Width - 1.0f, card.Y + card.Height - 1.0f),
                                    argb(90, 8, 20, 54), argb(160, 5, 11, 31), Gdiplus::LinearGradientModeVertical);
    graphics.FillRectangle(&card_bottom, rectf(card.X + 1.0f, card.Y + card.Height - 74.0f, card.X + card.Width - 1.0f, card.Y + card.Height - 1.0f));
    draw_line(graphics, card.X + 1.0f, card.Y + 1.0f, card.X + card.Width - 1.0f, card.Y + 1.0f, argb(180, 99, 129, 210));

    draw_file_icon(graphics, 92, 286);
    draw_text(graphics, file_name_, rectf(148, 284, 520, 312), title_font, argb(255, 255, 255, 255),
              StringAlignmentNear, StringAlignmentCenter, true);
    draw_text(graphics, L"安全校验  ·  稳定版", rectf(148, 314, 360, 334), body_font, muted_color(),
              StringAlignmentNear, StringAlignmentCenter);

    draw_progress_bar(graphics, progress_percent_, title_font);

    draw_small_speed_icon(graphics, 88, 398);
    draw_text(graphics, L"下载速度", rectf(122, 386, 218, 404), body_font, muted_color(), StringAlignmentNear);
    draw_text(graphics, speed_text_, rectf(122, 410, 274, 434), number_font, argb(255, 202, 219, 255), StringAlignmentNear);

    draw_line(graphics, 286, 390, 286, 426, argb(255, 48, 75, 144));
    draw_small_file_size_icon(graphics, 306, 396);
    draw_text(graphics, L"文件大小", rectf(340, 386, 446, 404), body_font, muted_color(), StringAlignmentNear);
    draw_text(graphics, file_size_, rectf(340, 410, 500, 434), number_font, argb(255, 202, 219, 255),
              StringAlignmentNear, StringAlignmentNear, true);

    draw_cancel_button(graphics, cancel_button_rect(), cancel_hovered_, cancel_pressed_, cancelled_, title_font);

    RECT close = close_button_rect();
    Color close_color = close_hovered_ ? argb(255, 255, 112, 104) : argb(255, 138, 166, 220);
    draw_line(graphics, close.left + 9.0f, close.top + 9.0f, close.right - 9.0f, close.bottom - 9.0f, close_color, 2.0f);
    draw_line(graphics, close.right - 9.0f, close.top + 9.0f, close.left + 9.0f, close.bottom - 9.0f, close_color, 2.0f);
    graphics.Flush(Gdiplus::FlushIntentionFlush);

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
