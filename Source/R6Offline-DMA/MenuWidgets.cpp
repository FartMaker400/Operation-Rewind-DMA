// R6Offline-DMA/MenuWidgets.cpp
#include "MenuWidgets.h"
#include <imgui_internal.h>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace ui
{
namespace
{
struct GroupState
{
    ImRect frame;
    float row_y = 0.0f;
    bool has_row = false;
    bool scrollable = false;
};
GroupState g_group;

inline ImVec2 Floor(ImVec2 v) { return ImVec2(std::floor(v.x), std::floor(v.y)); }

void Fill(ImDrawList* dl, float x0, float y0, float x1, float y1, ImU32 c)
{
    dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), c);
}

void VGradient(ImDrawList* dl, float x0, float y0, float x1, float y1, ImU32 top, ImU32 bottom)
{
    dl->AddRectFilledMultiColor(ImVec2(x0, y0), ImVec2(x1, y1), top, top, bottom, bottom);
}

ImU32 Scale(ImU32 c, float k)
{
    ImVec4 v = ImGui::ColorConvertU32ToFloat4(c);
    return ImGui::ColorConvertFloat4ToU32(ImVec4(v.x * k, v.y * k, v.z * k, v.w));
}

ImU32 WithAlpha(ImU32 c, float a)
{
    return (c & ~IM_COL32_A_MASK) | (ImU32(std::lround(a * 255.0f)) << IM_COL32_A_SHIFT);
}

void AccentRow(ImDrawList* dl, float x0, float x1, float y, ImU32 center)
{
    const float mid = std::floor((x0 + x1) * 0.5f);
    const ImU32 clear = WithAlpha(center, 0.0f);
    dl->AddRectFilledMultiColor(ImVec2(x0, y), ImVec2(mid, y + 1), clear, center, center, clear);
    dl->AddRectFilledMultiColor(ImVec2(mid, y), ImVec2(x1, y + 1), center, clear, clear, center);
}

constexpr int kChevronW = 7, kChevronH = 6;
constexpr unsigned char kChevron[kChevronH][kChevronW] = {
    {0, 143, 0, 0, 0, 143, 0},
    {255, 255, 153, 0, 145, 255, 255},
    {82, 255, 250, 148, 255, 250, 74},
    {0, 77, 255, 255, 255, 77, 0},
    {0, 0, 74, 252, 74, 0, 0},
    {0, 0, 0, 69, 0, 0, 0},
};

constexpr int kPlusW = 6, kPlusH = 5;
constexpr unsigned char kPlus[kPlusH][kPlusW] = {
    {0, 0, 150, 71, 0, 0},
    {0, 0, 150, 64, 0, 0},
    {163, 227, 245, 237, 224, 89},
    {0, 0, 153, 66, 0, 0},
    {0, 0, 133, 59, 0, 0},
};
constexpr int kMinusW = 4, kMinusH = 1;
constexpr unsigned char kMinus[kMinusH][kMinusW] = {{51, 230, 237, 163}};

template <int W, int H>
void DrawBitmap(ImDrawList* dl, float x, float y, const unsigned char (&bmp)[H][W], ImU32 color)
{
    const float a = ((color >> IM_COL32_A_SHIFT) & 0xFF) / 255.0f;
    for (int r = 0; r < H; r++)
        for (int c = 0; c < W; c++)
            if (bmp[r][c])
                Fill(dl, x + c, y + r, x + c + 1, y + r + 1, WithAlpha(color, bmp[r][c] / 255.0f * a));
}

void DrawChevron(ImDrawList* dl, float x, float y, ImU32 color) { DrawBitmap(dl, x, y, kChevron, color); }

void DrawFrame(ImDrawList* dl, const ImRect& r, ImU32 top, ImU32 bottom)
{
    Fill(dl, r.Min.x, r.Min.y, r.Max.x, r.Max.y, col::frame_border);
    VGradient(dl, r.Min.x + 1, r.Min.y + 1, r.Max.x - 1, r.Max.y - 1, top, bottom);
}

bool ItemButton(const char* id, const ImRect& bb, bool* hovered = nullptr)
{
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    const ImGuiID iid = window->GetID(id);
    if (!ImGui::ItemAdd(bb, iid))
        return false;
    bool hov = false, held = false;
    bool pressed = ImGui::ButtonBehavior(bb, iid, &hov, &held);
    if (hovered)
        *hovered = hov;
    return pressed;
}

void Advance(float x, float y, float h)
{
    ImGui::SetCursorScreenPos(ImVec2(x, y));
    ImGui::Dummy(ImVec2(1.0f, h));
}

constexpr float kComboW = 139.0f, kComboH = 23.0f;
constexpr float kRowStep = 20.0f, kComboStep = 34.0f, kLabelStep = 14.0f, kSliderStep = 35.0f, kButtonStep = 30.0f;
constexpr float kItemH = 15.0f;

void PushPopupStyle()
{
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, 0.0f);
    ImGui::PushStyleColor(ImGuiCol_PopupBg, IM_COL32(0, 0, 0, 0));
}

void PopPopupStyle()
{
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(3);
}

bool DropdownList(const char* popup_id, const ImRect& frame, const char* const* items, int count, int* current)
{
    bool changed = false;
    const float w = frame.GetWidth(), h = 5.0f + count * kItemH;
    ImGui::SetNextWindowPos(ImVec2(frame.Min.x, frame.Max.y));
    ImGui::SetNextWindowSize(ImVec2(w, h));
    PushPopupStyle();
    if (ImGui::BeginPopup(popup_id, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings))
    {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImVec2 p = Floor(ImGui::GetWindowPos());
        Fill(dl, p.x, p.y, p.x + w, p.y + h, col::frame_border);
        VGradient(dl, p.x + 1, p.y, p.x + w - 1, p.y + h - 1, col::popup_top, col::popup_bottom);
        for (int i = 0; i < count; i++)
        {
            const float y = p.y + 3 + i * kItemH;
            ImRect bb(ImVec2(p.x + 1, y), ImVec2(p.x + w - 1, y + kItemH));
            ImGui::PushID(i);
            if (ItemButton("##item", bb))
            {
                *current = i;
                ImGui::CloseCurrentPopup();
                changed = true;
            }
            ImGui::PopID();
            const bool sel = (*current == i);
            TextAtBaseline(dl, p.x + 8, y + 11, sel ? col::text_accent : col::text, items[i]);
        }
        ImGui::EndPopup();
    }
    PopPopupStyle();
    return changed;
}

constexpr float kPickerW = 179.0f, kPickerH = 173.0f;
constexpr float kSvSize = 147.0f, kHueW = 14.0f, kPickerPad = 6.0f, kPickerGap = 7.0f, kAlphaH = 8.0f;

bool ColorPickerPopup(const char* popup_id, float rgba[4], const ImVec2& anchor)
{
    bool changed = false;
    ImGui::SetNextWindowPos(anchor);
    ImGui::SetNextWindowSize(ImVec2(kPickerW, kPickerH));
    PushPopupStyle();
    if (ImGui::BeginPopup(popup_id, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings))
    {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImVec2 p = ImGui::GetWindowPos();
        Fill(dl, p.x, p.y, p.x + kPickerW, p.y + kPickerH, col::picker_border);
        Fill(dl, p.x + 1, p.y + 1, p.x + kPickerW - 1, p.y + kPickerH - 1, col::picker_bg);

        float h, s, v;
        ImGui::ColorConvertRGBtoHSV(rgba[0], rgba[1], rgba[2], h, s, v);

        const ImRect sv(ImVec2(p.x + kPickerPad, p.y + kPickerPad), ImVec2(p.x + kPickerPad + kSvSize, p.y + kPickerPad + kSvSize));
        float hr, hg, hb;
        ImGui::ColorConvertHSVtoRGB(h, 1.0f, 1.0f, hr, hg, hb);
        const ImU32 hue_col = ImGui::ColorConvertFloat4ToU32(ImVec4(hr, hg, hb, 1.0f));
        dl->AddRectFilledMultiColor(sv.Min, sv.Max, IM_COL32_WHITE, hue_col, hue_col, IM_COL32_WHITE);
        dl->AddRectFilledMultiColor(sv.Min, sv.Max, IM_COL32(0, 0, 0, 0), IM_COL32(0, 0, 0, 0), IM_COL32_BLACK, IM_COL32_BLACK);
        if (ItemButton("##sv", sv) || (ImGui::IsItemActive() && ImGui::IsMouseDragging(0, 0.0f)))
        {
            const ImVec2 m = ImGui::GetIO().MousePos;
            s = ImClamp((m.x - sv.Min.x) / kSvSize, 0.0f, 1.0f);
            v = 1.0f - ImClamp((m.y - sv.Min.y) / kSvSize, 0.0f, 1.0f);
            changed = true;
        }
        const ImVec2 knob(std::floor(sv.Min.x + s * (kSvSize - 1)), std::floor(sv.Min.y + (1.0f - v) * (kSvSize - 1)));
        Fill(dl, knob.x - 2, knob.y - 2, knob.x + 2, knob.y + 2, IM_COL32(0, 0, 0, 255));
        Fill(dl, knob.x - 1, knob.y - 1, knob.x + 1, knob.y + 1, IM_COL32(200, 200, 200, 255));

        const ImRect hue(ImVec2(sv.Max.x + kPickerGap, sv.Min.y), ImVec2(sv.Max.x + kPickerGap + kHueW, sv.Max.y));
        static const ImU32 hues[7] = {
            IM_COL32(255, 0, 0, 255), IM_COL32(255, 255, 0, 255), IM_COL32(0, 255, 0, 255),
            IM_COL32(0, 255, 255, 255), IM_COL32(0, 0, 255, 255), IM_COL32(255, 0, 255, 255),
            IM_COL32(255, 0, 0, 255)
        };
        for (int i = 0; i < 6; i++)
        {
            const float y0 = hue.Min.y + hue.GetHeight() * i / 6.0f;
            const float y1 = hue.Min.y + hue.GetHeight() * (i + 1) / 6.0f;
            dl->AddRectFilledMultiColor(ImVec2(hue.Min.x, y0), ImVec2(hue.Max.x, y1), hues[i], hues[i], hues[i + 1], hues[i + 1]);
        }
        if (ItemButton("##hue", hue) || (ImGui::IsItemActive() && ImGui::IsMouseDragging(0, 0.0f)))
        {
            h = ImClamp((ImGui::GetIO().MousePos.y - hue.Min.y) / hue.GetHeight(), 0.0f, 0.999f);
            changed = true;
        }
        const float hy = std::floor(hue.Min.y + h * (hue.GetHeight() - 1));
        Fill(dl, hue.Min.x - 1, hy - 1, hue.Max.x + 1, hy + 2, IM_COL32(0, 0, 0, 255));
        Fill(dl, hue.Min.x, hy, hue.Max.x, hy + 1, IM_COL32(220, 220, 220, 255));

        const ImRect alpha(ImVec2(sv.Min.x, sv.Max.y + kPickerGap), ImVec2(sv.Max.x, sv.Max.y + kPickerGap + kAlphaH));
        const ImU32 solid = ImGui::ColorConvertFloat4ToU32(ImVec4(rgba[0], rgba[1], rgba[2], 1.0f));
        Fill(dl, alpha.Min.x, alpha.Min.y, alpha.Max.x, alpha.Max.y, solid);
        if (ItemButton("##alpha", alpha) || (ImGui::IsItemActive() && ImGui::IsMouseDragging(0, 0.0f)))
        {
            rgba[3] = ImClamp((ImGui::GetIO().MousePos.x - alpha.Min.x) / alpha.GetWidth(), 0.0f, 1.0f);
            changed = true;
        }
        const float ax = std::floor(alpha.Min.x + rgba[3] * (alpha.GetWidth() - 1));
        Fill(dl, ax - 1, alpha.Min.y - 1, ax + 2, alpha.Max.y + 1, IM_COL32(0, 0, 0, 255));
        Fill(dl, ax, alpha.Min.y, ax + 1, alpha.Max.y, IM_COL32(220, 220, 220, 255));
        Fill(dl, hue.Min.x, alpha.Min.y, hue.Max.x, alpha.Max.y, solid);

        if (changed)
            ImGui::ColorConvertHSVtoRGB(h, s, v, rgba[0], rgba[1], rgba[2]);
        ImGui::EndPopup();
    }
    PopPopupStyle();
    return changed;
}
} // namespace

float TextWidth(const char* text, const char* text_end)
{
    return ImGui::CalcTextSize(text, text_end).x;
}

void TextAtBaseline(ImDrawList* dl, float x, float baseline_row, ImU32 color, const char* text, const char* text_end)
{
    const float ascent = std::round(ImGui::GetFontBaked()->Ascent);
    dl->AddText(ImVec2(std::floor(x), baseline_row + 1.0f - ascent), color, text, text_end);
}

void DrawWindowFrame(const ImVec2& pos, const char* title)
{
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float x0 = pos.x, y0 = pos.y, x1 = pos.x + kWindowW;

    VGradient(dl, x0, y0, x1, y0 + 23, col::title_top, col::title_bottom);
    Fill(dl, x0, y0 + 23, x1, y0 + 398, col::window_bg);
    Fill(dl, x0, y0 + 398, x1, y0 + kWindowH, col::tabbar_bg);

    Fill(dl, x0, y0 + 23, x0 + 1, y0 + 397, col::border_dark);
    Fill(dl, x0 + 1, y0 + 23, x0 + 2, y0 + 397, col::border_light);
    Fill(dl, x1 - 2, y0 + 23, x1 - 1, y0 + 397, col::border_light);
    Fill(dl, x1 - 1, y0 + 23, x1, y0 + 397, col::border_dark);

    AccentRow(dl, x0, x1, y0 + 22, IM_COL32(17, 6, 18, 255));
    AccentRow(dl, x0, x1, y0 + 23, col::accent);
    AccentRow(dl, x0, x1, y0 + 24, IM_COL32(31, 1, 33, 255));
    AccentRow(dl, x0, x1, y0 + 25, IM_COL32(17, 6, 17, 255));
    AccentRow(dl, x0, x1, y0 + 396, IM_COL32(17, 6, 17, 255));
    AccentRow(dl, x0, x1, y0 + 397, col::accent);
    AccentRow(dl, x0, x1, y0 + 398, IM_COL32(38, 8, 40, 255));
    AccentRow(dl, x0, x1, y0 + 399, IM_COL32(22, 13, 23, 255));

    const float tw = TextWidth(title);
    TextAtBaseline(dl, std::floor(x0 + (kWindowW - tw) * 0.5f), y0 + 14, col::text_title, title);
}

bool BottomTabs(const ImVec2& wp, const char* const* names, int count, int* active)
{
    ImDrawList* dl = ImGui::GetWindowDrawList();
    bool changed = false;
    const float y0 = wp.y + 398, tab_w = kWindowW / count;
    for (int i = 0; i < count; i++)
    {
        const float x0 = wp.x + std::round(i * tab_w), x1 = wp.x + std::round((i + 1) * tab_w);
        ImGui::PushID(i);
        if (ItemButton("##tab", ImRect(ImVec2(x0, y0), ImVec2(x1, y0 + 22))) && *active != i)
        {
            *active = i;
            changed = true;
        }
        ImGui::PopID();
        if (i > 0)
            Fill(dl, x0, y0 + 5, x0 + 1, y0 + 17, col::separator);
        const float tw = TextWidth(names[i]);
        const float center = wp.x + (i + 0.5f) * tab_w;
        TextAtBaseline(dl, std::floor(center - tw * 0.5f), y0 + 14, i == *active ? col::text_title : col::text, names[i]);
    }
    return changed;
}

void BeginGroupBox(const char* title, const ImVec2& pos, const ImVec2& size, bool scrollable)
{
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 p = Floor(pos);
    const float x1 = p.x + size.x, y1 = p.y + size.y;
    Fill(dl, p.x, p.y, x1, y1, col::group_light);
    Fill(dl, p.x + 1, p.y + 1, x1 - 1, y1 - 1, col::group_dark);
    Fill(dl, p.x + 2, p.y + 2, x1 - 2, y1 - 2, col::window_bg);
    const float tw = TextWidth(title);
    TextAtBaseline(dl, std::floor(p.x + (size.x - tw) * 0.5f), p.y + 3, col::text, title);

    g_group.frame = ImRect(p, ImVec2(x1, y1));
    g_group.has_row = false;
    g_group.scrollable = scrollable;

    ImGui::SetCursorScreenPos(ImVec2(p.x + 2, p.y + 2));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
    ImGui::BeginChild(title, ImVec2(size.x - 4, size.y - 4), ImGuiChildFlags_None,
                      ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar | (scrollable ? 0 : ImGuiWindowFlags_NoScrollWithMouse));
    ImGui::Indent(10.0f);
    ImGui::SetCursorScreenPos(ImVec2(p.x + 12, p.y + 25 - ImGui::GetScrollY()));
}

void EndGroupBox()
{
    ImGui::Dummy(ImVec2(0, 0));
    ImGui::Unindent(10.0f);
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
    if (g_group.scrollable)
    {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImRect& f = g_group.frame;
        Fill(dl, f.Max.x - 7, f.Min.y + 6, f.Max.x - 3, f.Max.y - 2, IM_COL32(24, 24, 24, 255));
        DrawChevron(dl, f.Max.x - 20, f.Max.y - 13, col::text);
    }
    g_group.has_row = false;
}

bool Checkbox(const char* label, bool* v, ImU32 label_col)
{
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 cur = Floor(ImGui::GetCursorScreenPos());
    const char* label_end = ImGui::FindRenderedTextEnd(label);
    const float tw = TextWidth(label, label_end);

    bool pressed = ItemButton(label, ImRect(cur, ImVec2(cur.x + 19 + tw, cur.y + 9)));
    if (pressed)
        *v = !*v;

    Fill(dl, cur.x, cur.y, cur.x + 9, cur.y + 9, col::frame_border);
    if (*v)
        VGradient(dl, cur.x + 1, cur.y + 1, cur.x + 8, cur.y + 8, col::box_on_top, col::box_on_bottom);
    else
        VGradient(dl, cur.x + 1, cur.y + 1, cur.x + 8, cur.y + 8, col::box_off_top, col::box_off_bottom);
    TextAtBaseline(dl, cur.x + 19, cur.y + 8, label_col ? label_col : (*v ? col::text_active : col::text), label, label_end);

    g_group.row_y = cur.y;
    g_group.has_row = true;
    Advance(cur.x, cur.y, kRowStep);
    return pressed;
}

void Label(const char* text)
{
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 cur = Floor(ImGui::GetCursorScreenPos());
    TextAtBaseline(dl, cur.x + 19, cur.y + 7, col::text_active, text);
    Advance(cur.x, cur.y, kLabelStep);
}

bool Combo(const char* id, int* current, const char* const* items, int count)
{
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 cur = Floor(ImGui::GetCursorScreenPos());
    const ImRect frame(ImVec2(cur.x + 20, cur.y), ImVec2(cur.x + 20 + kComboW, cur.y + kComboH));
    ImGui::PushID(id);
    if (ItemButton("##frame", frame))
        ImGui::OpenPopup("##dropdown");
    DrawFrame(dl, frame, col::frame_top, col::frame_bottom);
    dl->PushClipRect(frame.Min, ImVec2(frame.Min.x + 115, frame.Max.y), true);
    TextAtBaseline(dl, frame.Min.x + 8, frame.Min.y + 15, col::text, items[*current]);
    dl->PopClipRect();
    DrawChevron(dl, frame.Min.x + 123, frame.Min.y + 9, col::text);
    bool changed = DropdownList("##dropdown", frame, items, count, current);
    ImGui::PopID();
    Advance(cur.x, cur.y, kComboStep);
    return changed;
}

bool Slider(const char* label, float* v, float v_min, float v_max, const char* format, float step)
{
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 cur = Floor(ImGui::GetCursorScreenPos());
    bool changed = false;
    ImGui::PushID(label);

    TextAtBaseline(dl, cur.x + 19, cur.y + 7, col::text, label);

    const ImRect frame(ImVec2(cur.x + 20, cur.y + 14), ImVec2(cur.x + 20 + kComboW, cur.y + 24));
    const ImGuiID id = ImGui::GetID("##slider");
    if (ImGui::ItemAdd(frame, id))
    {
        bool hov, held;
        ImGui::ButtonBehavior(frame, id, &hov, &held);
        if (held)
        {
            const float t = ImClamp((ImGui::GetIO().MousePos.x - frame.Min.x - 1) / (frame.GetWidth() - 2), 0.0f, 1.0f);
            *v = v_min + t * (v_max - v_min);
            changed = true;
        }
    }
    DrawFrame(dl, frame, col::slider_top, col::slider_bottom);
    const float t = (v_max > v_min) ? ImClamp((*v - v_min) / (v_max - v_min), 0.0f, 1.0f) : 0.0f;
    const float fill = std::floor((frame.GetWidth() - 2) * t);
    if (fill > 0)
        VGradient(dl, frame.Min.x + 1, frame.Min.y + 1, frame.Min.x + 1 + fill, frame.Max.y - 1, col::box_on_top, col::box_on_bottom);

    const ImRect minus(ImVec2(cur.x + 10, frame.Min.y), ImVec2(cur.x + 18, frame.Max.y));
    const ImRect plus(ImVec2(frame.Max.x + 4, frame.Min.y), ImVec2(frame.Max.x + 13, frame.Max.y));
    if (ItemButton("##minus", minus))
    {
        *v = ImMax(v_min, *v - step);
        changed = true;
    }
    if (ItemButton("##plus", plus))
    {
        *v = ImMin(v_max, *v + step);
        changed = true;
    }
    DrawBitmap(dl, frame.Min.x - 8, frame.Min.y + 5, kMinus, col::text);
    DrawBitmap(dl, frame.Max.x + 5, frame.Min.y + 3, kPlus, col::text);

    char buf[64];
    std::snprintf(buf, sizeof(buf), format, *v);
    TextAtBaseline(dl, frame.Min.x - 1, frame.Min.y + 14, col::text, buf);

    ImGui::PopID();
    Advance(cur.x, cur.y, kSliderStep);
    return changed;
}

bool ColorSwatch(const char* id, float rgba[4], int slot)
{
    if (!g_group.has_row)
        return false;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float x0 = g_group.frame.Max.x - 31 - 27.0f * slot, y0 = g_group.row_y;
    const ImRect bb(ImVec2(x0, y0), ImVec2(x0 + 17, y0 + 9));
    const ImU32 c = ImGui::ColorConvertFloat4ToU32(ImVec4(rgba[0], rgba[1], rgba[2], 1.0f));

    ImGui::PushID(id);
    ImGuiStorage* st = ImGui::GetStateStorage();
    const ImGuiID ax = ImGui::GetID("##anchor_x"), ay = ImGui::GetID("##anchor_y");
    if (ItemButton("##swatch", bb))
    {
        st->SetFloat(ax, std::floor(ImGui::GetIO().MousePos.x));
        st->SetFloat(ay, std::floor(ImGui::GetIO().MousePos.y));
        ImGui::OpenPopup("##picker");
    }

    Fill(dl, bb.Min.x - 1, bb.Min.y - 1, bb.Max.x + 1, bb.Max.y + 1, WithAlpha(c, 0.06f));
    Fill(dl, bb.Min.x, bb.Min.y, bb.Max.x, bb.Max.y, col::frame_border);
    Fill(dl, bb.Min.x + 1, bb.Min.y + 1, bb.Max.x - 1, bb.Min.y + 2, c);
    VGradient(dl, bb.Min.x + 1, bb.Min.y + 2, bb.Max.x - 1, bb.Max.y - 1, Scale(c, 0.90f), Scale(c, 0.68f));

    const bool changed = ColorPickerPopup("##picker", rgba, ImVec2(st->GetFloat(ax, bb.Max.x), st->GetFloat(ay, bb.Min.y)));
    ImGui::PopID();
    return changed;
}

void KeybindLabel(const char* id, const char* text)
{
    if (!g_group.has_row)
        return;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float tw = TextWidth(text);
    const float x = g_group.frame.Max.x - 13 - tw;
    ItemButton(id, ImRect(ImVec2(x, g_group.row_y - 1), ImVec2(x + tw, g_group.row_y + 9)));
    TextAtBaseline(dl, x, g_group.row_y + 6, col::text, text);
}

void RowLabel(const char* text, ImU32 color)
{
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 cur = Floor(ImGui::GetCursorScreenPos());
    TextAtBaseline(dl, cur.x + 19, cur.y + 8, color ? color : col::text, text);
    g_group.row_y = cur.y;
    g_group.has_row = true;
    Advance(cur.x, cur.y, kRowStep);
}

void InfoRow(const char* label, const char* value, ImU32 value_col)
{
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 cur = Floor(ImGui::GetCursorScreenPos());
    const float rightEdge = g_group.frame.Max.x - 13.0f;
    const float vw = TextWidth(value);
    const float vx = ImMax(cur.x + 70.0f, rightEdge - vw);

    TextAtBaseline(dl, cur.x + 12, cur.y + 8, col::text, label);
    dl->PushClipRect(ImVec2(cur.x + 68.0f, cur.y - 4.0f), ImVec2(rightEdge + 1.0f, cur.y + 14.0f), true);
    TextAtBaseline(dl, vx, cur.y + 8, value_col ? value_col : col::text_active, value);
    dl->PopClipRect();

    g_group.row_y = cur.y;
    g_group.has_row = true;
    Advance(cur.x, cur.y, kRowStep);
}

bool TextField(const char* id, char* buf, size_t buf_size, const char* hint)
{
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 cur = Floor(ImGui::GetCursorScreenPos());
    const ImRect frame(ImVec2(cur.x + 19, cur.y), ImVec2(cur.x + 19 + kComboW, cur.y + kComboH));
    Fill(dl, frame.Min.x, frame.Min.y, frame.Max.x, frame.Max.y, col::frame_border);
    Fill(dl, frame.Min.x + 1, frame.Min.y + 1, frame.Max.x - 1, frame.Max.y - 1, col::field_bg);

    const float ascent = std::round(ImGui::GetFontBaked()->Ascent);
    ImGui::SetCursorScreenPos(frame.Min);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8.0f, 16.0f - ascent));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, IM_COL32(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, IM_COL32(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, IM_COL32(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_Text, col::text_active);
    ImGui::PushStyleColor(ImGuiCol_TextSelectedBg, (col::text_accent & ~IM_COL32_A_MASK) | IM_COL32(0, 0, 0, 90));
    ImGui::PushClipRect(frame.Min, frame.Max, true);
    ImGui::SetNextItemWidth(frame.GetWidth());
    const bool changed = ImGui::InputText(id, buf, buf_size);
    const bool active = ImGui::IsItemActive();
    ImGui::PopClipRect();
    ImGui::PopStyleColor(5);
    ImGui::PopStyleVar(2);
    if (!active && buf[0] == 0)
        TextAtBaseline(dl, frame.Min.x + 8, frame.Min.y + 15, col::text, hint);

    Advance(cur.x, cur.y, kButtonStep);
    return changed;
}

bool Button(const char* label)
{
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 cur = Floor(ImGui::GetCursorScreenPos());
    const ImRect frame(ImVec2(cur.x + 19, cur.y), ImVec2(cur.x + 19 + kComboW, cur.y + kComboH));
    bool hovered = false;
    const bool pressed = ItemButton(label, frame, &hovered);
    DrawFrame(dl, frame, hovered ? IM_COL32(34, 30, 36, 255) : col::button_top, col::button_bottom);
    const char* end = ImGui::FindRenderedTextEnd(label);
    const float tw = TextWidth(label, end);
    TextAtBaseline(dl, std::floor(frame.Min.x + (frame.GetWidth() - tw) * 0.5f), frame.Min.y + 15,
                   hovered ? col::text_active : col::text, label, end);
    Advance(cur.x, cur.y, kButtonStep);
    return pressed;
}

void Spacing(float px)
{
    const ImVec2 cur = ImGui::GetCursorScreenPos();
    Advance(cur.x, cur.y, px);
}
} // namespace ui
