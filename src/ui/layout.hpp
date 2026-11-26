#pragma once
#include <algorithm>
#include <cmath>

namespace onyx::ui::layout {

inline constexpr float menu_scale = 1.4f;








inline float raster_text(float size, float scale) {
    return std::max(1.0f, std::floor(size * std::clamp(scale, 1.0f, 4.0f) + 0.5f));
}

inline constexpr float hud_icon_width = 18;

inline constexpr float target_fade_seconds = .1f;


inline constexpr float outer_margin = 16;
inline constexpr float panel_width = 208;
inline constexpr float panel_gap = 8;
inline constexpr float panel_padding = 14;
inline constexpr float body_padding = 6;
inline constexpr float row_padding = 6;
inline constexpr float panel_radius = 12;






inline constexpr float panel_glass = 0.62f;
inline constexpr float panel_solid = 0.97f;




inline constexpr float shadow_blur = 24;
inline constexpr float shadow_spread = 1;
inline constexpr float shadow_drop = 0;
inline constexpr float shadow_opacity = 0.11f;
inline constexpr float shadow_reach = shadow_spread + shadow_blur;
inline constexpr float shadow_above = shadow_reach - shadow_drop;
inline constexpr float shadow_below = shadow_reach + shadow_drop;


inline constexpr float brand_text = 34;
inline constexpr float brand_top = 11;
inline constexpr float brand_logo_height = 30;
inline constexpr float brand_gap = 10;
inline constexpr float header_text_top = 8;
inline constexpr float header_height = 2 * header_text_top + 14;
inline constexpr float module_gap = 6;
inline constexpr float workspace_top = 60;
inline constexpr float module_height = 32;
inline constexpr float settings_padding = 6;
inline constexpr float boolean_height = 28;
inline constexpr float number_height = 44;
inline constexpr float choice_height = 48;

inline constexpr float button_height = 34;

inline constexpr float preview_height = 190;
inline constexpr float option_height = 24;


inline constexpr float tab_top = 18;
inline constexpr float tab_bottom = 44;
inline constexpr float tab_radius = 7;
inline constexpr float tab_inset = 2;


inline constexpr float bind_mode_height = 34;
inline constexpr float bind_mode_top = 4;
inline constexpr float bind_clear_width = 46;
inline constexpr float bind_clear_gap = 8;



inline constexpr float color_height = 28;
inline constexpr float color_swatch_width = 34;
inline constexpr float color_swatch_height = 18;
inline constexpr float color_field_height = 92;
inline constexpr float color_bar_height = 14;
inline constexpr float color_preset = 16;
inline constexpr float color_gap = 8;
inline constexpr float color_radius = 8;
inline constexpr float color_picker_height = color_gap + color_field_height + color_gap +
    color_bar_height + color_gap + color_preset + 4;


inline constexpr float color_accent_height = 26;


inline constexpr float block_search_height = 30;
inline constexpr int block_results = 6;
inline constexpr float block_entry_height = 26;
inline constexpr float block_entry_swatch = 16;
inline constexpr float toggle_width = 30;
inline constexpr float toggle_height = 18;


inline constexpr float home_tilt = 0.16f;
inline constexpr float home_wipe_feather = 28;
inline constexpr float home_button_height = 22;
inline constexpr float home_button_gap = 4;



inline constexpr float home_button_tight_height = 18;
inline constexpr float home_button_tight_gap = 3;
static_assert(home_button_tight_height < home_button_height &&
              home_button_tight_gap < home_button_gap,
              "the compact rows must be smaller than the ordinary ones");
inline constexpr float home_button_min_width = 110;
inline constexpr float home_button_max_width = 170;
inline constexpr float home_button_radius = 7;
inline constexpr float home_button_rise = 8;
inline constexpr float home_icon_box = 7;
inline constexpr float home_icon_gap = 4;
inline constexpr float home_text = 10;



inline constexpr float home_min_scale = 0.25f;
inline constexpr float home_mark_clearance = 26;
}
