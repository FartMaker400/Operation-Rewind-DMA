// R6Offline-DMA/MenuWidgets.h
#pragma once
#include <imgui.h>
#include <cstddef>

namespace ui
{
namespace col
{
constexpr ImU32 window_bg      = IM_COL32(9, 9, 9, 255);
constexpr ImU32 border_dark    = IM_COL32(7, 7, 7, 255);
constexpr ImU32 border_light   = IM_COL32(24, 24, 24, 255);
constexpr ImU32 title_top      = IM_COL32(24, 24, 24, 255);
constexpr ImU32 title_bottom   = IM_COL32(10, 10, 10, 255);
constexpr ImU32 tabbar_bg      = IM_COL32(16, 16, 16, 255);
constexpr ImU32 group_light    = IM_COL32(23, 23, 23, 255);
constexpr ImU32 group_dark     = IM_COL32(0, 0, 0, 255);
constexpr ImU32 frame_border   = IM_COL32(0, 0, 0, 255);
constexpr ImU32 frame_top      = IM_COL32(24, 24, 24, 255);
constexpr ImU32 frame_bottom   = IM_COL32(16, 16, 16, 255);
constexpr ImU32 slider_top     = IM_COL32(24, 24, 24, 255);
constexpr ImU32 slider_bottom  = IM_COL32(14, 14, 14, 255);
constexpr ImU32 box_off_top    = IM_COL32(24, 24, 24, 255);
constexpr ImU32 box_off_bottom = IM_COL32(13, 13, 13, 255);
constexpr ImU32 box_on_top     = IM_COL32(236, 184, 239, 255);
constexpr ImU32 box_on_bottom  = IM_COL32(146, 108, 148, 255);
constexpr ImU32 button_top     = IM_COL32(24, 24, 24, 255);
constexpr ImU32 button_bottom  = IM_COL32(15, 15, 15, 255);
constexpr ImU32 field_bg       = IM_COL32(16, 16, 16, 255);
constexpr ImU32 popup_top      = IM_COL32(24, 24, 24, 255);
constexpr ImU32 popup_bottom   = IM_COL32(15, 15, 15, 255);
constexpr ImU32 picker_border  = IM_COL32(24, 24, 24, 255);
constexpr ImU32 picker_bg      = IM_COL32(17, 17, 17, 255);
constexpr ImU32 text           = IM_COL32(148, 148, 148, 255);
constexpr ImU32 text_active    = IM_COL32(245, 245, 245, 255);
constexpr ImU32 text_title     = IM_COL32(255, 255, 255, 255);
constexpr ImU32 text_accent    = IM_COL32(204, 156, 212, 255);
constexpr ImU32 text_warning   = IM_COL32(196, 160, 128, 255);
constexpr ImU32 text_ok        = IM_COL32(142, 214, 158, 255);
constexpr ImU32 separator      = IM_COL32(67, 67, 67, 255);
constexpr ImU32 accent         = IM_COL32(220, 190, 222, 255);
} // namespace col

constexpr float kWindowW = 460.0f;
constexpr float kWindowH = 420.0f;

void DrawWindowFrame(const ImVec2& pos, const char* title);
bool BottomTabs(const ImVec2& window_pos, const char* const* names, int count, int* active);

void BeginGroupBox(const char* title, const ImVec2& pos, const ImVec2& size, bool scrollable = false);
void EndGroupBox();

bool Checkbox(const char* label, bool* v, ImU32 label_col = 0);
void Label(const char* text);
bool Combo(const char* id, int* current, const char* const* items, int count);
bool Slider(const char* label, float* v, float v_min, float v_max, const char* format, float step);
bool ColorSwatch(const char* id, float rgba[4], int slot = 0);
void KeybindLabel(const char* id, const char* text);
void RowLabel(const char* text, ImU32 color = 0);
void InfoRow(const char* label, const char* value, ImU32 value_col = 0);
bool TextField(const char* id, char* buf, size_t buf_size, const char* hint);
bool Button(const char* label);
void Spacing(float px);

void TextAtBaseline(ImDrawList* dl, float x, float baseline_row, ImU32 color, const char* text, const char* text_end = nullptr);
float TextWidth(const char* text, const char* text_end = nullptr);
} // namespace ui
