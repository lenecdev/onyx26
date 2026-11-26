#include "menu_ui.hpp"
#include "ui/preferences.hpp"
#include "ui/hand_preview.hpp"
#include "modules/inventory_manager.hpp"
#include <cmath>
#include <cstdio>
#include <optional>
#include <string_view>
#include <type_traits>

namespace onyx {
namespace layout = ui::layout;
using ui::Preferences;
using ui::preferences;
namespace {
std::string key_for(const Module& m, const Setting& s) { return m.id + "/" + s.id; }


std::string bind_key(const Module& m) { return m.id + "/#bind"; }
}
bool MenuUi::needs_backdrop(ModuleManager& modules, bool visible, bool home_opaque) const {


    return !home_opaque && (visible || opening.value > 0) && preferences(modules).blur;
}
bool MenuUi::needs_glass(ModuleManager& modules, bool visible, bool home_opaque) const {


    return !home_opaque && (visible || opening.value > 0) && preferences(modules).glass;
}
float MenuUi::presence(const std::string& key) const {
    const auto it = items.find(key);
    return it == items.end() ? 1.0f : it->second.presence.value;
}
float MenuUi::setting_height(const Setting& setting, const std::string& key) const {
    float expansion = 0;
    if (const auto it = items.find(key); it != items.end()) expansion = it->second.expansion.value;


    const float shown = presence(key);
    if(const auto* list=std::get_if<MultiSelectSetting>(&setting.value);list && list->named())
        return shown*(layout::choice_height+expansion*12*layout::option_height);
    if (const auto* blocks = std::get_if<BlockColorListSetting>(&setting.value)) {
        const auto it = items.find(key);
        const size_t matches = it == items.end() ? 0 : it->second.matches;
        float body = layout::block_search_height + static_cast<float>(matches) * layout::option_height + 4;
        for (const auto& entry : blocks->entries()) {
            body += layout::block_entry_height;
            if (const auto open = items.find(entry_key(key, entry.id)); open != items.end())
                body += open->second.expansion.value * layout::color_picker_height;
        }
        return shown * (layout::choice_height + expansion * body);
    }
    return shown * std::visit([&](const auto& value) -> float {
        using T = std::decay_t<decltype(value)>;
        if constexpr (std::is_same_v<T, BooleanSetting>) return layout::boolean_height;
        else if constexpr (std::is_same_v<T, NumberSetting>) return layout::number_height;
        else if constexpr (std::is_same_v<T, ButtonSetting>) return layout::button_height;
        else if constexpr (std::is_same_v<T, PreviewSetting>) return layout::preview_height;
        else if constexpr (std::is_same_v<T, ColorSetting>) {
            const float accent_row = value.offers_accent() ? layout::color_accent_height : 0.0f;


            const float body = value.linked() ? accent_row + layout::color_gap
                                              : accent_row + layout::color_picker_height;
            return layout::color_height + expansion * body;
        }
        else if constexpr (std::is_same_v<T, SelectSetting>) {

            if (value.tabs()) return layout::choice_height;
            return layout::choice_height + expansion * static_cast<float>(value.options().size()) * layout::option_height;
        } else if constexpr (std::is_same_v<T, BlockColorListSetting>) {
            return layout::choice_height;
        } else {
            static_assert(std::is_same_v<T, MultiSelectSetting>, "Every setting kind must size explicitly");
            return layout::choice_height + expansion * static_cast<float>(value.options().size()) * layout::option_height;
        }
    }, setting.value);
}
float MenuUi::module_height(const Module& module) const {
    float content = 2 * layout::settings_padding + layout::boolean_height;
    if (const auto bind = items.find(bind_key(module)); bind != items.end())
        content += bind->second.expansion.value * layout::bind_mode_height;


    for (const auto& setting : module.settings)
        content += setting_height(setting, key_for(module, setting));
    const auto it = items.find(module.id);
    return layout::module_height + (it == items.end() ? 0 : it->second.expansion.value * content);
}
void MenuUi::draw_block_list(Setting& setting, MultiSelectSetting& value, const std::string& key, ui::Rect rect, const ui::Painter& p) {
    auto& state=items[key];ImGui::PushID(setting.id.c_str());
    p.label({rect.min.x,rect.min.y+2},rect.max.x,setting.name.c_str(),.55f);
    const ui::Rect field{{rect.min.x,rect.min.y+18},{rect.max.x,rect.min.y+44}};
    if(ui::hit("value",field))state.expanded=!state.expanded;
    p.draw->AddRectFilled(field.min,field.max,p.white(.055f),7);
    const auto label=std::to_string(value.count())+" selected";
    p.label({field.min.x+8,field.min.y+6},field.max.x-24,label.c_str(),.9f);
    p.chevron({field.max.x-12,field.min.y+13},state.expansion.value);p.focus(field);

    if(state.expansion.value<=0){ImGui::PopID();return;}
    float y=rect.min.y+layout::choice_height;
    ImGui::PushClipRect({rect.min.x,y},{rect.max.x,y+state.expansion.value*12*layout::option_height},true);
    ImGui::BeginDisabled(!state.expanded || state.expansion.value<.98f);
    ImGui::SetCursorScreenPos({rect.min.x,y});ImGui::SetNextItemWidth(rect.width());



    ImGui::PushStyleColor(ImGuiCol_FrameBg,p.white(.055f));ImGui::PushStyleColor(ImGuiCol_Text,p.white(.9f));
    ImGui::PushStyleColor(ImGuiCol_TextDisabled,p.white(.4f));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,{6,4});ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding,6);
    if(ImGui::InputTextWithHint("##filter","Filter block IDs",state.filter.data(),state.filter.size()))state.page=0;
    ImGui::PopStyleVar(2);ImGui::PopStyleColor(3);y+=layout::option_height;
    std::vector<size_t> matches;
    for(size_t i=0;i<value.options().size();++i)if(value.options()[i].find(state.filter.data())!=std::string::npos)matches.push_back(i);
    const size_t pages=std::max(size_t{1},(matches.size()+9)/10);state.page=std::min(state.page,pages-1);
    const ui::Rect prev{{rect.min.x,y},{rect.min.x+40,y+24}},next{{rect.max.x-40,y},{rect.max.x,y+24}};
    if(ui::hit("previous",prev) && state.page>0)--state.page;
    p.label({prev.min.x+4,y+5},prev.max.x,"<",.8f);p.focus(prev);
    if(ui::hit("next",next) && state.page+1<pages)++state.page;
    p.label({next.min.x+24,y+5},next.max.x,">",.8f);p.focus(next);
    const auto page=std::to_string(state.page+1)+" / "+std::to_string(pages);
    p.label({rect.min.x+45,y+5},rect.max.x-42,page.c_str(),.6f);y+=layout::option_height;
    for(size_t row=0;row<10 && state.page*10+row<matches.size();++row) {
        const size_t i=matches[state.page*10+row];ImGui::PushID(static_cast<int>(i));
        const ui::Rect option{{rect.min.x,y},{rect.max.x,y+layout::option_height}};
        if(ui::hit("option",option))value.toggle(i);
        p.check({rect.min.x+4,y+4},value.selected(i));
        p.label({rect.min.x+26,y+5},rect.max.x-4,value.options()[i].c_str(),value.selected(i)?.95f:.55f);p.focus(option);
        y+=layout::option_height;ImGui::PopID();
    }
    ImGui::EndDisabled();ImGui::PopClipRect();ImGui::PopID();
}



void MenuUi::draw_color(Setting& setting, ColorSetting& value, const std::string& key, ui::Rect rect, const ui::Painter& p, float delta) {
    auto& state = items[key];
    ImGui::PushID(setting.id.c_str());


    const unsigned shown = value.resolve(p.accent);
    const ui::Rect row{rect.min, ImVec2(rect.max.x, rect.min.y + layout::color_height)};
    if (ui::hit("value", row)) state.expanded = !state.expanded;
    char hex[10];
    std::snprintf(hex, sizeof(hex), "#%06X", shown & 0xFFFFFFu);
    const ui::Rect chip{ImVec2(rect.max.x - layout::color_swatch_width, rect.min.y + 5),
                        ImVec2(rect.max.x, rect.min.y + 5 + layout::color_swatch_height)};
    p.label(ImVec2(rect.min.x, rect.min.y + 7), chip.min.x - ImGui::CalcTextSize(hex).x - 14, setting.name.c_str(), 0.7f);
    p.right_text(ImVec2(chip.min.x - 8, rect.min.y + 7), hex, 0.45f);
    p.swatch(chip, shown);
    p.focus(row);


    if (state.expansion.value <= 0) { ImGui::PopID(); return; }
    const float top = rect.min.y + layout::color_height;
    const float accent_row = value.offers_accent() ? layout::color_accent_height : 0.0f;
    const float body = value.linked() ? accent_row + layout::color_gap
                                      : accent_row + layout::color_picker_height;
    ImGui::PushClipRect(ImVec2(rect.min.x, top),
        ImVec2(rect.max.x, top + state.expansion.value * body), true);


    ImGui::BeginDisabled(!state.expanded || state.expansion.value < 0.98f);
    float y = top;
    if (value.offers_accent()) {
        const ui::Rect follow{ImVec2(rect.min.x, y), ImVec2(rect.max.x, y + layout::color_accent_height)};
        if (ui::hit("accent", follow)) value.link(!value.linked());
        state.enabled.update(value.linked() ? 1.0f : 0.0f, delta);
        p.label(ImVec2(rect.min.x, y + 6), rect.max.x - layout::toggle_width - 8, "Use accent", 0.7f);
        p.toggle(ImVec2(rect.max.x - layout::toggle_width, y + 4), state.enabled.value);
        p.focus(follow);
        y += layout::color_accent_height;
    }
    if (!value.linked()) {
        unsigned rgb = value.rgb();
        draw_picker(state, rgb, rect.min.x, rect.max.x, y, p);
        if (rgb != value.rgb()) value.set(rgb);
    }
    ImGui::EndDisabled();
    ImGui::PopClipRect();
    ImGui::PopID();
}
void MenuUi::draw_picker(ItemState& state, unsigned& rgb, float left, float right, float top, const ui::Painter& p) {
    static constexpr unsigned presets[]{0xF5F5F7, 0xFF5C5C, 0xFF9F45, 0xFFD166,
                                        0x66D97F, 0x4DD8E0, 0x4DA3FF, 0xB07CFF};
    if (state.synced != rgb) {


        ImGui::ColorConvertRGBtoHSV(((rgb >> 16) & 0xFFu) / 255.0f, ((rgb >> 8) & 0xFFu) / 255.0f,
                                    (rgb & 0xFFu) / 255.0f, state.hue, state.saturation, state.brightness);
        state.synced = rgb;
    }
    const auto channel = [](float f) { return static_cast<unsigned>(std::clamp(f, 0.0f, 1.0f) * 255.0f + 0.5f); };
    const auto apply = [&](float hue, float saturation, float brightness) {
        state.hue = std::clamp(hue, 0.0f, 1.0f);
        state.saturation = std::clamp(saturation, 0.0f, 1.0f);
        state.brightness = std::clamp(brightness, 0.0f, 1.0f);
        float r = 0, g = 0, b = 0;
        ImGui::ColorConvertHSVtoRGB(state.hue, state.saturation, state.brightness, r, g, b);
        rgb = channel(r) << 16 | channel(g) << 8 | channel(b);
        state.synced = rgb;
    };
    const float step = 1.0f / 64, width = right - left;
    float y = top + layout::color_gap;
    const ui::Rect field{ImVec2(left, y), ImVec2(right, y + layout::color_field_height)};
    ui::hit("field", field);
    if (ImGui::IsItemActive() && ImGui::IsMouseDown(0)) {
        const ImVec2 mouse = ImGui::GetIO().MousePos;
        apply(state.hue, (mouse.x - field.min.x) / field.width(), 1 - (mouse.y - field.min.y) / field.height());
    }
    if (ImGui::IsItemFocused()) {


        for (auto arrow : {ImGuiKey_LeftArrow, ImGuiKey_RightArrow, ImGuiKey_UpArrow, ImGuiKey_DownArrow})
            ImGui::SetKeyOwner(arrow, ImGui::GetItemID());
        if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow)) apply(state.hue, state.saturation - step, state.brightness);
        if (ImGui::IsKeyPressed(ImGuiKey_RightArrow)) apply(state.hue, state.saturation + step, state.brightness);
        if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)) apply(state.hue, state.saturation, state.brightness + step);
        if (ImGui::IsKeyPressed(ImGuiKey_DownArrow)) apply(state.hue, state.saturation, state.brightness - step);
    }
    p.gradient(field, layout::color_radius, [&](float across, float down) { return p.hsv(state.hue, across, 1 - down); });
    p.draw->AddRect(field.min, field.max, p.white(0.10f), layout::color_radius);
    p.marker(ImVec2(field.min.x + state.saturation * field.width(),
                    field.min.y + (1 - state.brightness) * field.height()), 6, rgb);
    p.focus(field);
    y += layout::color_field_height + layout::color_gap;
    const ui::Rect bar{ImVec2(left, y), ImVec2(right, y + layout::color_bar_height)};
    ui::hit("hue", bar);
    if (ImGui::IsItemActive() && ImGui::IsMouseDown(0))
        apply((ImGui::GetIO().MousePos.x - bar.min.x) / bar.width(), state.saturation, state.brightness);
    if (ImGui::IsItemFocused()) {
        for (auto arrow : {ImGuiKey_LeftArrow, ImGuiKey_RightArrow})
            ImGui::SetKeyOwner(arrow, ImGui::GetItemID());
        if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow)) apply(state.hue - step, state.saturation, state.brightness);
        if (ImGui::IsKeyPressed(ImGuiKey_RightArrow)) apply(state.hue + step, state.saturation, state.brightness);
    }
    p.gradient(bar, layout::color_bar_height * 0.5f, [&](float across, float) { return p.hsv(across, 1, 1); });


    float hr = 0, hg = 0, hb = 0;
    ImGui::ColorConvertHSVtoRGB(state.hue, 1, 1, hr, hg, hb);
    p.marker(ImVec2(bar.min.x + state.hue * bar.width(), bar.min.y + layout::color_bar_height * 0.5f), 6,
             channel(hr) << 16 | channel(hg) << 8 | channel(hb));
    p.focus(bar);
    y += layout::color_bar_height + layout::color_gap;
    const auto count = static_cast<int>(std::size(presets));
    const float pitch = width / static_cast<float>(count);
    const float diameter = std::max(6.0f, std::min(layout::color_preset, pitch - 2));
    for (int i = 0; i < count; ++i) {
        ImGui::PushID(i);
        const float centre = left + pitch * (static_cast<float>(i) + 0.5f);
        const ui::Rect slot{ImVec2(centre - pitch * 0.5f, y), ImVec2(centre + pitch * 0.5f, y + layout::color_preset)};
        if (ui::hit("preset", slot)) rgb = presets[i];
        const ImVec2 middle(centre, y + layout::color_preset * 0.5f);
        if (rgb == presets[i]) p.draw->AddCircleFilled(middle, diameter * 0.5f + 2.5f, p.white(0.85f));
        p.draw->AddCircleFilled(middle, diameter * 0.5f, p.rgb(presets[i]));
        p.focus(slot);
        ImGui::PopID();
    }
}




void MenuUi::draw_block_colors(Setting& setting, BlockColorListSetting& value, const std::string& key, ui::Rect rect, const ui::Painter& p) {
    auto& state = items[key];
    ImGui::PushID(setting.id.c_str());
    p.label({rect.min.x, rect.min.y + 2}, rect.max.x, setting.name.c_str(), .55f);
    const ui::Rect field{{rect.min.x, rect.min.y + 18}, {rect.max.x, rect.min.y + 44}};
    if (ui::hit("value", field)) state.expanded = !state.expanded;
    p.draw->AddRectFilled(field.min, field.max, p.white(ImGui::IsItemHovered() ? .09f : .055f), 7);
    const auto summary = value.size() == 0 ? std::string("No blocks")
        : std::to_string(value.size()) + (value.size() == 1 ? " block" : " blocks");
    p.label({field.min.x + 8, field.min.y + 6}, field.max.x - 24, summary.c_str(), .9f);
    p.chevron({field.max.x - 12, field.min.y + 13}, state.expansion.value);
    p.focus(field);
    if (state.expansion.value <= 0) { ImGui::PopID(); return; }
    float y = rect.min.y + layout::choice_height;
    ImGui::PushClipRect({rect.min.x, y}, {rect.max.x, rect.max.y}, true);
    ImGui::BeginDisabled(!state.expanded || state.expansion.value < .98f);

    ImGui::SetCursorScreenPos({rect.min.x, y});
    ImGui::SetNextItemWidth(rect.width());
    ImGui::PushStyleColor(ImGuiCol_FrameBg, p.white(.055f));
    ImGui::PushStyleColor(ImGuiCol_Text, p.white(.9f));
    ImGui::PushStyleColor(ImGuiCol_TextDisabled, p.white(.4f));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {6, 4});
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 6);
    const bool entered = ImGui::InputTextWithHint("##search", value.full() ? "List is full" : "Search blocks",
        state.filter.data(), state.filter.size(), ImGuiInputTextFlags_EnterReturnsTrue);
    if (entered) ImGui::SetKeyboardFocusHere(-1);
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(3);
    y += layout::block_search_height;
    const auto matches = value.full() ? std::vector<std::string>{}
        : value.search(state.filter.data(), static_cast<size_t>(layout::block_results));
    if (entered && !value.full()) {
        const std::string chosen = matches.empty() ? value.typed_id(state.filter.data()) : matches.front();
        if (!chosen.empty() && value.add(chosen)) state.filter.fill('\0');
    }
    for (size_t i = 0; i < matches.size(); ++i) {
        ImGui::PushID(static_cast<int>(i));
        const ui::Rect option{{rect.min.x, y}, {rect.max.x, y + layout::option_height}};
        if (ui::hit("match", option)) value.add(matches[i]);
        if (ImGui::IsItemHovered()) p.draw->AddRectFilled(option.min, option.max, p.white(.05f), 6);
        p.label({rect.min.x + 6, y + 5}, rect.min.x + 18, "+", .6f);
        p.label({rect.min.x + 22, y + 5}, rect.max.x - 4, matches[i].c_str(), .75f);
        p.focus(option);
        y += layout::option_height;
        ImGui::PopID();
    }
    state.matches = matches.size();
    y += 4;
    std::optional<size_t> removed;
    for (size_t i = 0; i < value.entries().size(); ++i) {
        const auto& entry = value.entries()[i];
        ImGui::PushID(entry.id.c_str());
        auto& picker = items[entry_key(key, entry.id)];
        const ui::Rect row{{rect.min.x, y}, {rect.max.x - 24, y + layout::block_entry_height}};
        if (ui::hit("entry", row)) {

            const bool open = !picker.expanded;
            for (const auto& other : value.entries()) items[entry_key(key, other.id)].expanded = false;
            picker.expanded = open;
        }
        if (ImGui::IsItemHovered()) p.draw->AddRectFilled(row.min, {rect.max.x, row.max.y}, p.white(.04f), 6);
        const float middle = y + layout::block_entry_height * .5f;
        p.swatch({{rect.min.x + 4, middle - layout::block_entry_swatch * .5f},
                  {rect.min.x + 4 + layout::block_entry_swatch, middle + layout::block_entry_swatch * .5f}},
                 entry.rgb, 4);
        const bool vanilla = entry.id.rfind("minecraft:", 0) == 0;
        p.label({rect.min.x + 28, y + 6}, row.max.x - 4, vanilla ? entry.id.c_str() + 10 : entry.id.c_str(), .85f);
        p.focus(row);
        const ui::Rect cross{{rect.max.x - 22, y + 3}, {rect.max.x, y + layout::block_entry_height - 3}};
        if (ui::hit("remove", cross)) removed = i;
        const float ink = ImGui::IsItemHovered() ? .9f : .4f, c = 4;
        const ImVec2 centre{(cross.min.x + cross.max.x) * .5f, (cross.min.y + cross.max.y) * .5f};
        p.draw->AddLine({centre.x - c, centre.y - c}, {centre.x + c, centre.y + c}, p.white(ink), 1.5f);
        p.draw->AddLine({centre.x - c, centre.y + c}, {centre.x + c, centre.y - c}, p.white(ink), 1.5f);
        p.focus(cross);
        y += layout::block_entry_height;
        if (picker.expansion.value > 0) {
            const float height = picker.expansion.value * layout::color_picker_height;
            ImGui::PushClipRect({rect.min.x, y}, {rect.max.x, y + height}, true);
            ImGui::BeginDisabled(!picker.expanded || picker.expansion.value < .98f);
            unsigned rgb = entry.rgb;
            draw_picker(picker, rgb, rect.min.x, rect.max.x, y, p);
            if (rgb != entry.rgb) value.set_color(i, rgb);
            ImGui::EndDisabled();
            ImGui::PopClipRect();
            y += height;
        }
        ImGui::PopID();
    }
    if (removed) {
        items.erase(entry_key(key, value.entries()[*removed].id));
        value.remove(*removed);
    }
    ImGui::EndDisabled();
    ImGui::PopClipRect();
    ImGui::PopID();
}
void MenuUi::draw_setting(Module& module, Setting& setting, const std::string& key, ui::Rect rect, const ui::Painter& p, float delta) {
    if(auto* list=std::get_if<MultiSelectSetting>(&setting.value);list && list->named()) {draw_block_list(setting,*list,key,rect,p);return;}
    if(auto* colour=std::get_if<ColorSetting>(&setting.value)) {draw_color(setting,*colour,key,rect,p,delta);return;}
    if(auto* blocks=std::get_if<BlockColorListSetting>(&setting.value)) {draw_block_colors(setting,*blocks,key,rect,p);return;}
    auto& state = items[key];
    ImGui::PushID(setting.id.c_str());
    std::visit([&](auto& value) {
        using T = std::decay_t<decltype(value)>;
        if constexpr (std::is_same_v<T, BooleanSetting>) {
            const ui::Rect row{rect.min, ImVec2(rect.max.x, rect.min.y + layout::boolean_height)};
            if (ui::hit("value", row)) value.value = !value.value;
            state.enabled.update(value.value ? 1.0f : 0.0f, delta);
            p.label(ImVec2(rect.min.x, rect.min.y + 7), rect.max.x - layout::toggle_width - 8, setting.name.c_str(), 0.7f);
            p.toggle(ImVec2(rect.max.x - layout::toggle_width, rect.min.y + 5), state.enabled.value);
            p.focus(row);
        } else if constexpr (std::is_same_v<T, NumberSetting>) {


            char label[32];
            if(value.value()==value.low() && !value.minimum_label().empty())
                std::snprintf(label,sizeof(label),"%s",value.minimum_label().c_str());
            else std::snprintf(label, sizeof(label), value.increment() >= 1 ? "%.0f" : "%.2f",
                               value.value());
            p.label(ImVec2(rect.min.x, rect.min.y + 4), rect.max.x - ImGui::CalcTextSize(label).x - 8, setting.name.c_str(), 0.7f);
            p.right_text(ImVec2(rect.max.x, rect.min.y + 4), label, 0.9f);
            const ui::Rect track{ImVec2(rect.min.x, rect.min.y + 20), ImVec2(rect.max.x, rect.min.y + layout::number_height)};
            ui::hit("value", track);
            const float left = rect.min.x + 6, right = rect.max.x - 6;
            if (ImGui::IsItemActive() && ImGui::IsMouseDown(0))
                value.set(value.low() + std::clamp((ImGui::GetIO().MousePos.x - left) / (right - left), 0.0f, 1.0f) * (value.high() - value.low()));
            if (ImGui::IsItemFocused()) {


                for (auto key : {ImGuiKey_LeftArrow, ImGuiKey_RightArrow, ImGuiKey_Home, ImGuiKey_End})
                    ImGui::SetKeyOwner(key, ImGui::GetItemID());
                if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow)) value.set(value.value() - value.increment());
                if (ImGui::IsKeyPressed(ImGuiKey_RightArrow)) value.set(value.value() + value.increment());
                if (ImGui::IsKeyPressed(ImGuiKey_Home)) value.set(value.low());
                if (ImGui::IsKeyPressed(ImGuiKey_End)) value.set(value.high());
            }
            const float ratio = static_cast<float>((value.value() - value.low()) / (value.high() - value.low()));
            const float x = left + ratio * (right - left), y = rect.min.y + 30;


            const float origin = value.low() < 0 && value.high() > 0
                ? left + static_cast<float>(-value.low() / (value.high() - value.low())) * (right - left) : left;
            p.draw->AddRectFilled(ImVec2(left, y - 2), ImVec2(right, y + 2), p.white(0.12f), 2);
            p.draw->AddRectFilled(ImVec2(std::min(origin, x), y - 2), ImVec2(std::max(origin, x), y + 2), p.accent_color(0.95f), 2);
            p.draw->AddCircleFilled(ImVec2(x, y + 1), 6, p.color(0, 0, 0, 0.2f));
            p.draw->AddCircleFilled(ImVec2(x, y), ImGui::IsItemActive() ? 6.5f : 5.5f, p.white());
            p.focus(track);
        } else if constexpr (std::is_same_v<T, PreviewSetting>) {

            const ui::Rect picture{ImVec2(rect.min.x, rect.min.y + 4), ImVec2(rect.max.x, rect.max.y - 6)};
            if (auto* hand = dynamic_cast<HandModule*>(&module); hand && setting.id == "position_preview") {

                const bool main = hand->setting<SelectSetting>("side").value() == 0;
                const auto target = hand->target();
                const bool right = main == hand->drag().game.main_right;
                ui::draw_hand_preview(p, picture, hand->sprite(), main ? target.main : target.off,
                                      hand->animation(), ui::hand_preview::Showing::position, right ? 1.0f : -1.0f);
            } else if (hand) {
                const size_t tab = hand->setting<SelectSetting>("animation").value();
                const auto showing = tab == 0 ? ui::hand_preview::Showing::blocking
                    : tab == 1 ? ui::hand_preview::Showing::attack : ui::hand_preview::Showing::combo;
                ui::draw_hand_preview(p, picture, hand->sprite(), hand->target().main, hand->animation(), showing);
            }
        } else if constexpr (std::is_same_v<T, ButtonSetting>) {
            const ui::Rect button{ImVec2(rect.min.x, rect.min.y + 4),
                                  ImVec2(rect.max.x, rect.min.y + 4 + layout::tab_bottom - layout::tab_top)};
            if (ui::hit("value", button)) module.on_action(setting.id);
            p.draw->AddRectFilled(button.min, button.max,
                p.white(ImGui::IsItemActive() ? 0.16f : ImGui::IsItemHovered() ? 0.11f : 0.055f), layout::tab_radius);
            p.centered_label(button, setting.name.c_str(), 0.8f, 12);
            p.focus(button);
        } else if constexpr (std::is_same_v<T, ColorSetting> || std::is_same_v<T, BlockColorListSetting>) {


        } else {
            static_assert(std::is_same_v<T, SelectSetting> || std::is_same_v<T, MultiSelectSetting>,
                          "Every setting kind must draw explicitly");
            if constexpr (std::is_same_v<T, SelectSetting>) if (value.tabs()) {
                p.label(ImVec2(rect.min.x, rect.min.y + 2), rect.max.x, setting.name.c_str(), 0.55f);
                const ui::Rect strip{ImVec2(rect.min.x, rect.min.y + layout::tab_top),
                                     ImVec2(rect.max.x, rect.min.y + layout::tab_bottom)};
                const size_t count = value.options().size();
                const float span = strip.width() / static_cast<float>(count);


                size_t hovered = count, focused = count;
                for (size_t i = 0; i < count; ++i) {
                    ImGui::PushID(static_cast<int>(i));
                    const ui::Rect tab{ImVec2(strip.min.x + i * span, strip.min.y),
                                       ImVec2(strip.min.x + (i + 1) * span, strip.max.y)};
                    if (ui::hit("tab", tab)) value.set(i);
                    if (ImGui::IsItemHovered()) hovered = i;
                    if (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible) focused = i;
                    ImGui::PopID();
                }
                state.slide.update(static_cast<float>(value.value()) * span, delta);
                p.tab_track(strip, state.slide.value, span);
                for (size_t i = 0; i < count; ++i) {
                    const char* name = value.options()[i].c_str();
                    const float centre = strip.min.x + (i + 0.5f) * span;
                    const float opacity = value.value() == i ? 0.95f : hovered == i ? 0.75f : 0.5f;


                    const float natural = p.measure(name, 11);
                    const float size = natural > span - 10 ? std::max(7.0f, 11 * (span - 10) / natural) : 11.0f;
                    p.text(ImVec2(centre - p.measure(name, size) * 0.5f, strip.min.y + 7 + (11 - size) * 0.5f),
                           name, opacity, size);
                }
                if (focused < count)
                    p.focus({ImVec2(strip.min.x + focused * span, strip.min.y),
                             ImVec2(strip.min.x + (focused + 1) * span, strip.max.y)}, true);
                return;
            }
            p.label(ImVec2(rect.min.x, rect.min.y + 2), rect.max.x, setting.name.c_str(), 0.55f);
            const ui::Rect field{ImVec2(rect.min.x, rect.min.y + 18), ImVec2(rect.max.x, rect.min.y + 44)};
            if (ui::hit("value", field)) state.expanded = !state.expanded;
            p.draw->AddRectFilled(field.min, field.max, p.white(ImGui::IsItemHovered() ? 0.09f : 0.055f), 7);
            std::string label;
            if constexpr (std::is_same_v<T, SelectSetting>) label = value.options()[value.value()];
            else label = value.count() == 0 ? "None selected" : std::to_string(value.count()) + " selected";
            p.label(ImVec2(field.min.x + 8, field.min.y + 6), field.max.x - 24, label.c_str(), 0.9f);
            p.chevron(ImVec2(field.max.x - 12, field.min.y + 13), state.expansion.value);
            p.focus(field);
            const float top = rect.min.y + layout::choice_height - 2;
            ImGui::PushClipRect(ImVec2(rect.min.x, top), ImVec2(rect.max.x, top + state.expansion.value * value.options().size() * layout::option_height), true);

            ImGui::BeginDisabled(!state.expanded || state.expansion.value < 0.98f);
            for (size_t i = 0; i < value.options().size(); ++i) {
                ImGui::PushID(static_cast<int>(i));
                const float y = top + i * layout::option_height;
                const ui::Rect option{ImVec2(rect.min.x, y), ImVec2(rect.max.x, y + layout::option_height)};
                if (ui::hit("option", option)) {
                    if constexpr (std::is_same_v<T, SelectSetting>) { value.set(i); state.expanded = false; }
                    else value.toggle(i);
                }
                if (ImGui::IsItemHovered()) p.draw->AddRectFilled(option.min, option.max, p.white(0.05f), 6);
                bool selected;
                if constexpr (std::is_same_v<T, SelectSetting>) selected = value.value() == i;
                else selected = value.selected(i);
                p.check(ImVec2(rect.min.x + 4, y + 4), selected);
                p.label(ImVec2(rect.min.x + 26, y + 5), rect.max.x - 4, value.options()[i].c_str(), selected ? 0.95f : 0.55f);
                p.focus(option);
                ImGui::PopID();
            }
            ImGui::EndDisabled();
            ImGui::PopClipRect();
        }
    }, setting.value);
    ImGui::PopID();
}
void MenuUi::draw_module(ModuleManager& modules, Module& module, ui::Rect rect, const ui::Painter& p, float delta) {
    auto& state = items[module.id];
    ImGui::PushID(module.id.c_str());
    const ui::Rect row{rect.min, ImVec2(rect.max.x, rect.min.y + layout::module_height)};
    const bool pressed = ui::hit("toggle", row);
    if (pressed) modules.user_toggle(module);
    if (ImGui::IsItemFocused()) {
        ImGui::SetKeyOwner(ImGuiKey_LeftArrow, ImGui::GetItemID());
        ImGui::SetKeyOwner(ImGuiKey_RightArrow, ImGui::GetItemID());
    }
    if (ImGui::IsItemClicked(ImGuiMouseButton_Right) ||
        (ImGui::IsItemFocused() && ImGui::IsKeyPressed(ImGuiKey_RightArrow))) {
        if(auto* inventory=dynamic_cast<InventoryManagerModule*>(&module)) {
            inventory->editor_open=true;state.expanded=false;modules.cancel_binding();
        } else state.expanded = !state.expanded;
    }
    if (ImGui::IsItemFocused() && ImGui::IsKeyPressed(ImGuiKey_LeftArrow)) state.expanded = false;
    state.hover.update(ImGui::IsItemHovered() ? 1.0f : 0.0f, delta);
    state.enabled.update(module.enabled() ? 1.0f : 0.0f, delta);
    p.draw->AddRectFilled(row.min, row.max,
        p.white(state.hover.value * 0.045f + state.enabled.value * 0.025f), 6);
    p.label(ImVec2(row.min.x + layout::row_padding, row.min.y + 9),
        row.max.x - layout::row_padding - layout::toggle_width - 20,
        module.name.c_str(), 0.65f + state.enabled.value * 0.35f);
    p.chevron(ImVec2(row.max.x - layout::row_padding - layout::toggle_width - 10, row.min.y + 16), state.expansion.value);
    p.toggle(ImVec2(row.max.x - layout::row_padding - layout::toggle_width, row.min.y + 7), state.enabled.value);
    p.focus(row);
    if (state.expansion.value > 0) {
        const float top = rect.min.y + layout::module_height;
        ImGui::PushClipRect(ImVec2(rect.min.x, top), ImVec2(rect.max.x, rect.max.y), true);
        const ui::Painter settings{p.draw, p.alpha * state.expansion.value, p.heading, p.accent};
        settings.draw->AddRectFilled(ImVec2(rect.min.x, top), rect.max, settings.color(0, 0, 0, 0.15f), 6);
        ImGui::BeginDisabled(!state.expanded || state.expansion.value < 0.98f);
        float y = top + layout::settings_padding;
        auto& bind_state = items[bind_key(module)];
        const ui::Rect bind_row{ImVec2(rect.min.x + layout::row_padding, y),
                                ImVec2(rect.max.x - layout::row_padding, y + layout::boolean_height)};
        if (ui::hit("bind", bind_row)) {
            if (modules.binding() == module.id) modules.cancel_binding();
            else modules.begin_binding(module);
        }


        if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
            bind_state.expanded = !bind_state.expanded;
            modules.cancel_binding();
        }
        const bool listening = modules.binding() == module.id;
        const auto& clip = ImGui::GetCurrentWindow()->ClipRect;
        if (listening && !(GImGui->CurrentItemFlags & ImGuiItemFlags_Disabled) &&
            clip.Contains(ImRect(bind_row.min, bind_row.max))) binding_drawn = true;
        const auto label = listening ? std::string("Press a key...") : module.bind.label();
        const float button_width = std::min(bind_row.width() - 38,
            std::max(58.0f, settings.measure(label.c_str()) + 12));
        const ui::Rect button{ImVec2(bind_row.max.x - button_width, y + 4), ImVec2(bind_row.max.x, y + 24)};
        settings.label(ImVec2(bind_row.min.x, y + 7), button.min.x - 6,
                       module.bind.holds() ? "Bind (hold)" : "Bind", 0.7f);
        settings.draw->AddRectFilled(button.min, button.max, settings.white(listening ? 0.16f : 0.055f), 10);
        settings.centered_label(button, label.c_str(), 0.9f);
        settings.focus(bind_row);
        y += layout::boolean_height;
        bind_state.expansion.update(bind_state.expanded ? 1.0f : 0.0f, delta);
        if (bind_state.expansion.value > 0) {
            const float chooser_top = y;
            const float chooser_height = bind_state.expansion.value * layout::bind_mode_height;
            ImGui::PushClipRect(ImVec2(rect.min.x, chooser_top),
                                ImVec2(rect.max.x, chooser_top + chooser_height), true);
            ImGui::BeginDisabled(!bind_state.expanded || bind_state.expansion.value < 0.98f);
            ImGui::PushID("bindmode");
            const ui::Rect clear{ImVec2(bind_row.min.x, chooser_top + layout::bind_mode_top),
                                 ImVec2(bind_row.min.x + layout::bind_clear_width,
                                        chooser_top + layout::bind_mode_top + layout::tab_bottom - layout::tab_top)};
            if (ui::hit("clear", clear)) {
                module.bind.clear();
                modules.cancel_binding();
            }
            const bool bound = module.bind.key() != -1;
            settings.draw->AddRectFilled(clear.min, clear.max,
                settings.white(bound && ImGui::IsItemHovered() ? 0.11f : 0.055f), layout::tab_radius);
            settings.centered_label(clear, "Clear", bound ? 0.8f : 0.35f, 11);
            settings.focus(clear);
            const ui::Rect strip{ImVec2(clear.max.x + layout::bind_clear_gap, clear.min.y),
                                 ImVec2(bind_row.max.x, clear.max.y)};
            static const char* const mode_names[]{"Toggle", "Hold"};
            const float span = strip.width() / bind_mode_count;
            size_t hovered = bind_mode_count, focused = bind_mode_count;
            for (int i = 0; i < bind_mode_count; ++i) {
                ImGui::PushID(i);
                const ui::Rect tab{ImVec2(strip.min.x + i * span, strip.min.y),
                                   ImVec2(strip.min.x + (i + 1) * span, strip.max.y)};
                if (ui::hit("tab", tab)) module.bind.set_mode(i);
                if (ImGui::IsItemHovered()) hovered = static_cast<size_t>(i);
                if (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible) focused = static_cast<size_t>(i);
                ImGui::PopID();
            }
            const auto chosen = static_cast<size_t>(module.bind.mode());
            bind_state.slide.update(static_cast<float>(chosen) * span, delta);
            settings.tab_track(strip, bind_state.slide.value, span);
            for (int i = 0; i < bind_mode_count; ++i) {
                const ui::Rect tab{ImVec2(strip.min.x + i * span, strip.min.y),
                                   ImVec2(strip.min.x + (i + 1) * span, strip.max.y)};
                const auto index = static_cast<size_t>(i);
                settings.centered_label(tab, mode_names[i],
                    chosen == index ? 0.95f : hovered == index ? 0.75f : 0.5f, 11);
            }
            if (focused < static_cast<size_t>(bind_mode_count))
                settings.focus({ImVec2(strip.min.x + focused * span, strip.min.y),
                                ImVec2(strip.min.x + (focused + 1) * span, strip.max.y)}, true);
            ImGui::PopID();
            ImGui::EndDisabled();
            ImGui::PopClipRect();
            y += chooser_height;
        }
        for (auto& setting : module.settings) {
            const std::string key = key_for(module, setting);
            const float height = setting_height(setting, key);


            if (height <= 0.25f) { y += height; continue; }
            const float shown = presence(key);




            const float full = height / std::max(shown, 0.001f);
            const ui::Rect row{ImVec2(rect.min.x + layout::row_padding, y),
                               ImVec2(rect.max.x - layout::row_padding, y + full)};
            if (shown >= 0.999f) { draw_setting(module, setting, key, row, settings, delta); y += height; continue; }
            ImGui::PushClipRect(ImVec2(rect.min.x, y), ImVec2(rect.max.x, y + height), true);
            ImGui::BeginDisabled(true);
            const ui::Painter arriving{settings.draw, settings.alpha * shown, settings.heading,
                                       settings.accent, settings.glass, settings.surface_opacity};
            draw_setting(module, setting, key, row, arriving, delta);
            ImGui::EndDisabled();
            ImGui::PopClipRect();
            y += height;
        }
        ImGui::EndDisabled();
        ImGui::PopClipRect();
    }
    ImGui::PopID();
}
void MenuUi::draw(ModuleManager& modules, bool visible, bool interactive, float delta, ImTextureID backdrop, ImTextureID glass_backdrop, bool flip_y, ImFont* heading, ui::Sprite logo, bool home_opaque) {
    binding_drawn = false;
    if (!visible || !interactive) modules.cancel_binding();
    const Preferences prefs = preferences(modules);
    const float opacity = opening.update(visible ? 1.0f : 0.0f, delta, prefs.reduced ? 48 : 20);
    const auto size = ImGui::GetIO().DisplaySize;


    if (opacity <= 0 || size.x < 120 || size.y < 100) { modules.cancel_binding(); return; }
    ui::Painter background{ImGui::GetBackgroundDrawList(), opacity};


    if (backdrop && prefs.blur && !home_opaque) background.draw->AddImage(backdrop, ImVec2(0, 0), size,
        ImVec2(0, flip_y ? 1 : 0), ImVec2(1, flip_y ? 0 : 1), background.color(1, 1, 1));
    background.draw->AddRectFilled(ImVec2(0, 0), size, background.color(0, 0, 0, prefs.dim));
    const float speed = prefs.reduced ? 48.0f : 24.0f;





    for (const auto& module : modules.all())
        for (const auto& setting : module->settings) {
            const auto [it, fresh] = items.try_emplace(key_for(*module, setting));
            it->second.present = module->setting_visible(setting.id);
            if (fresh) it->second.presence.value = it->second.present ? 1.0f : 0.0f;
            if (!it->second.present) it->second.expanded = false;
        }

    for (auto& [key, item] : items) {
        item.expansion.update(item.expanded ? 1.0f : 0.0f, delta, speed);
        item.presence.update(item.present ? 1.0f : 0.0f, delta, speed);
    }




    const float band = size.y - layout::workspace_top;
    const float panel_cap = std::max(layout::header_height + 2 * layout::body_padding +
                                     layout::module_height, band - layout::panel_gap);
    std::array<float, categories.size()> heights{}, overflow{};
    for (size_t i = 0; i < categories.size(); ++i) {
        float content = 2 * layout::body_padding;
        bool empty = true;
        for (const auto& module : modules.all()) if (module->category == categories[i]) {
            if (!empty) content += layout::module_gap;
            content += module_height(*module); empty = false;
        }
        const float full = layout::header_height +
            category_motion[i].update(collapsed[i] ? 0.0f : 1.0f, delta, speed) * content;
        heights[i] = std::min(full, panel_cap);


        overflow[i] = std::max(0.0f, full - panel_cap);
    }
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(size);
    ImGui::SetNextWindowScroll(ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
    ImGui::Begin("##onyx-workspace", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground |
        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse |
        ImGuiWindowFlags_NoBringToFrontOnFocus | ((!visible || !interactive) ? ImGuiWindowFlags_NoInputs : 0));
    const auto* inventory_module=dynamic_cast<const InventoryManagerModule*>(modules.find("inventorymanager"));
    ImGui::BeginDisabled(!visible || !interactive || (inventory_module && inventory_module->editor_open));





    const ui::Glass glass{prefs.glass && !home_opaque ? glass_backdrop : ImTextureID{}, size, flip_y};
    ui::Painter p{ImGui::GetWindowDrawList(), opacity, heading, prefs.accent, glass,
                  prefs.panel_opacity};
    const int start_vertex = p.draw->VtxBuffer.Size;
    const float margin = std::min(layout::outer_margin, size.x * 0.05f);
    const float width = std::min(layout::panel_width, size.x - 2 * margin);
    const int columns = std::clamp(static_cast<int>((size.x - 2 * margin + layout::panel_gap) / (width + layout::panel_gap)), 1, 5);
    const float left = (size.x - columns * width - (columns - 1) * layout::panel_gap) * 0.5f;


    float brand_x = left;
    if (logo.valid) {
        const float logo_height = layout::brand_logo_height, logo_width = logo_height * logo.aspect;
        const float y = layout::brand_top + (layout::brand_text - logo_height) * 0.5f;
        p.pixel_image(logo.id, ImVec2(brand_x, y), ImVec2(brand_x + logo_width, y + logo_height),
            logo.uv_min, logo.uv_max, p.white());
        brand_x += logo_width + layout::brand_gap;
    }
    p.text(ImVec2(brand_x, layout::brand_top), "Onyx", 1, layout::brand_text);
    const float top = layout::workspace_top;

    const float bottom = size.y;
    float total = 0;



    float row_heights[5]{};
    int rows = 0;
    for (int row = 0; row * columns < 5; ++row) {
        float height = 0;
        for (int col = 0; col < columns && row * columns + col < 5; ++col) height = std::max(height, heights[row * columns + col]);
        row_heights[row] = height;
        rows = row + 1;
        total += height + layout::panel_gap;
    }
    const float max_scroll = std::max(0.0f, total - layout::panel_gap - (bottom - top));





    int wheel_panel = -1;
    if (visible && interactive && !(inventory_module && inventory_module->editor_open)) {
        const ImVec2 mouse = ImGui::GetIO().MousePos;
        if (ImGui::IsWindowHovered() && mouse.y >= top && mouse.y <= bottom) {
            float probe_y = top - scrolling.value;
            for (int row = 0; row * columns < 5 && wheel_panel < 0; ++row) {
                for (int col = 0; col < columns && row * columns + col < 5; ++col) {
                    const int i = row * columns + col;
                    const float x = left + col * (width + layout::panel_gap);
                    if (overflow[i] > 0 && mouse.x >= x && mouse.x <= x + width &&
                        mouse.y >= probe_y && mouse.y <= probe_y + heights[i]) { wheel_panel = i; break; }
                }
                probe_y += row_heights[row] + layout::panel_gap;
            }
            const float wheel = ImGui::GetIO().MouseWheel * layout::module_height;
            if (wheel_panel >= 0) category_scroll_target[wheel_panel] -= wheel;
            else scroll_target -= wheel;
        }
        if (ImGui::IsKeyPressed(ImGuiKey_PageDown)) scroll_target += (bottom - top) * 0.8f;
        if (ImGui::IsKeyPressed(ImGuiKey_PageUp)) scroll_target -= (bottom - top) * 0.8f;
    }



    std::array<float, categories.size()> inner{};
    for (size_t i = 0; i < categories.size(); ++i) {
        category_scroll_target[i] = std::clamp(category_scroll_target[i], 0.0f, overflow[i]);
        category_scroll[i].value = std::clamp(category_scroll[i].value, 0.0f, overflow[i]);
        inner[i] = std::clamp(category_scroll[i].update(category_scroll_target[i], delta, speed),
                              0.0f, overflow[i]);
    }
    scroll_target = std::clamp(scroll_target, 0.0f, max_scroll);
    scrolling.value = std::clamp(scrolling.value, 0.0f, max_scroll);
    const float scroll = std::clamp(scrolling.update(scroll_target, delta, speed), 0.0f, max_scroll);
    const float first_row = top - scroll + (prefs.reduced ? 0 : 12 * (1 - opacity));
    const auto panel_rect = [&](int row, int col, float row_y) {
        const float x = left + col * (width + layout::panel_gap);
        const int i = row * columns + col;
        return ui::Rect{ImVec2(x, row_y), ImVec2(x + width, row_y + heights[i])};
    };



    if (prefs.shadows) {
        constexpr float reach = layout::shadow_spread + layout::shadow_blur;
        constexpr float above = reach - layout::shadow_drop > 1 ? reach - layout::shadow_drop : 1;
        constexpr float below = reach + layout::shadow_drop;
        ui::Painter::ShadowCaster casters[5];
        int count = 0;
        float row_y = first_row;
        for (int row = 0; row * columns < 5; ++row) {
            for (int col = 0; col < columns && row * columns + col < 5; ++col) {
                const ui::Rect panel = panel_rect(row, col, row_y);
                if (panel.max.y < top || panel.min.y > bottom) continue;




                casters[count].panel = panel;
                casters[count++].fade = std::clamp(std::min((panel.min.y - top) / above,
                                                            (bottom - panel.max.y) / below) + 1, 0.0f, 1.0f);
            }
            row_y += row_heights[row] + layout::panel_gap;
        }

        ImGui::PushClipRect(ImVec2(-reach - 1, top - above - 1),
            ImVec2(size.x + reach + 1, bottom + below + 1), false);
        p.shadows(casters, count, shadow_cache);
        ImGui::PopClipRect();
    }
    ImGui::PushClipRect(ImVec2(0, top - 6), ImVec2(size.x, bottom), true);
    float y = first_row;
    for (int row = 0; row * columns < 5; ++row) {
        float row_height = 0;
        for (int col = 0; col < columns && row * columns + col < 5; ++col) {
            const int i = row * columns + col;
            const float x = left + col * (width + layout::panel_gap);
            const ui::Rect panel = panel_rect(row, col, y);
            row_height = std::max(row_height, heights[i]);
            if (panel.max.y < top || panel.min.y > bottom) continue;
            p.surface(panel);
            if (prefs.borders) p.draw->AddRect(panel.min, panel.max, p.white(0.085f), layout::panel_radius);
            ImGui::PushID(i);
            const float body_top = y + layout::header_height;
            const ui::Rect header{panel.min, ImVec2(panel.max.x, body_top)};
            if (ui::hit("category", header)) collapsed[i] = !collapsed[i];
            p.label(ImVec2(x + layout::panel_padding, y + layout::header_text_top),
                x + width - layout::panel_padding - 16, category_names[i], 0.95f, 14);
            p.chevron(ImVec2(x + width - layout::panel_padding - 4, y + layout::header_text_top + 7), category_motion[i].value);
            p.focus(header);
            const ui::Rect body{ImVec2(x + layout::body_padding, body_top + layout::body_padding),
                ImVec2(x + width - layout::body_padding,
                    std::max(body_top + layout::body_padding, panel.max.y - layout::body_padding))};
            ImGui::PushClipRect(body.min, body.max, true);
            ImGui::BeginDisabled(collapsed[i] || category_motion[i].value < 0.98f);
            bool empty = true;
            float module_y = body.min.y - inner[i];
            for (auto& module : modules.all()) if (module->category == categories[i]) {
                if (!empty) module_y += layout::module_gap;
                const float height = module_height(*module);
                draw_module(modules, *module, {ImVec2(body.min.x, module_y), ImVec2(body.max.x, module_y + height)}, p, delta);
                module_y += height; empty = false;
            }
            ImGui::EndDisabled();
            ImGui::PopClipRect();
            ImGui::PopID();
        }
        y += row_height + layout::panel_gap;
    }
    ImGui::PopClipRect();





    const auto scale = ImGui::GetIO().DisplayFramebufferScale;
    for (int i = start_vertex; i < p.draw->VtxBuffer.Size; ++i) {
        auto& position = p.draw->VtxBuffer[i].pos;
        position.x = (std::round(position.x * scale.x * 16) + 0.5f) / (scale.x * 16);
        position.y = (std::round(position.y * scale.y * 16) + 0.5f) / (scale.y * 16);
    }
    ImGui::EndDisabled();
    ImGui::End();
    ImGui::PopStyleVar(2);
    draw_inventory(modules,visible,interactive,delta,p);
    if (!binding_drawn) modules.cancel_binding();
}
}
