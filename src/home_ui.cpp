#include "home_ui.hpp"
#include "ui/account_icons.hpp"
#include "ui/preferences.hpp"
#include <algorithm>
#include <cmath>

namespace onyx {
namespace layout = ui::layout;
namespace {



void wipe(ImDrawList* draw, ImVec2 size, float progress) {
    if (progress <= 0) return;
    const float feather = layout::home_wipe_feather;



    const float over = feather;
    const float top_y = -over, bottom_y = size.y + over;
    const float span = bottom_y - top_y;
    const float lean = span * layout::home_tilt * 0.5f;
    const float from = -feather - lean - 2, to = size.x + lean + feather + 2;
    const float middle = from + (to - from) * std::clamp(progress, 0.0f, 1.0f);
    const float behind = -(size.x + 2 * lean + feather + 8);
    const ImU32 solid = ImGui::GetColorU32(ImVec4(0.045f, 0.045f, 0.05f, 1));
    const ImU32 clear = ImGui::GetColorU32(ImVec4(0.045f, 0.045f, 0.05f, 0));

    const float top = middle + lean - feather, bottom = middle - lean - feather;
    draw->AddQuadFilled(ImVec2(behind, top_y), ImVec2(top, top_y), ImVec2(bottom, bottom_y),
                        ImVec2(behind, bottom_y), solid);

    draw->PrimReserve(6, 4);
    const ImVec2 uv = draw->_Data->TexUvWhitePixel;
    draw->PrimWriteVtx(ImVec2(top, top_y), uv, solid);
    draw->PrimWriteVtx(ImVec2(top + feather, top_y), uv, clear);
    draw->PrimWriteVtx(ImVec2(bottom + feather, bottom_y), uv, clear);
    draw->PrimWriteVtx(ImVec2(bottom, bottom_y), uv, solid);
    const auto base = static_cast<ImDrawIdx>(draw->_VtxCurrentIdx - 4);
    draw->PrimWriteIdx(base); draw->PrimWriteIdx(static_cast<ImDrawIdx>(base + 1));
    draw->PrimWriteIdx(static_cast<ImDrawIdx>(base + 2));
    draw->PrimWriteIdx(base); draw->PrimWriteIdx(static_cast<ImDrawIdx>(base + 2));
    draw->PrimWriteIdx(static_cast<ImDrawIdx>(base + 3));
}
}

HomeUi::Layout HomeUi::layout_for(ImVec2 display, const ui::MarkLayout& mark, ImFont* mark_font,
                                  float ui_scale) {
    Layout out{};


    const float k = std::clamp(ui_scale, layout::home_min_scale, 4.0f);


    if (display.x < 200 * k || display.y < 240 * k) return out;
    float mark_bottom = 0;
    if (mark_font && mark.title_size > 0) {
        const ImVec2 extent = mark_font->CalcTextSizeA(mark.title_size, 10000, 0, ui::mark_title);
        mark_bottom = ui::mark_block(mark, extent).title_at.y + extent.y;
    }



    const float under = display.y - layout::outer_margin -
                        (mark_bottom + layout::home_mark_clearance * k);
    const bool tight =
        under < (4 * layout::home_button_height + 3 * layout::home_button_gap) * k;
    const float height = (tight ? layout::home_button_tight_height : layout::home_button_height) * k;
    const float gap = (tight ? layout::home_button_tight_gap : layout::home_button_gap) * k;
    const float width = std::min(
        std::clamp(display.x * 0.34f, layout::home_button_min_width * k, layout::home_button_max_width * k),
        display.x - 2 * layout::outer_margin);
    const float left = std::round((display.x - width) * 0.5f);
    const float stack = 4 * height + 3 * gap;
    if (under < stack) return out;
    out.room = true;


    float top = std::max(mark_bottom + layout::home_mark_clearance * k, (display.y - stack) * 0.5f);
    top = std::min(top, display.y - layout::outer_margin - stack);
    top = std::max(top, layout::outer_margin);
    const float half = (width - gap) * 0.5f;
    out.rows[0] = {ImVec2(left, top), ImVec2(left + width, top + height)};
    out.rows[1] = {ImVec2(left, top + height + gap), ImVec2(left + width, top + 2 * height + gap)};
    const float account_top = top + 2 * (height + gap);
    out.rows[2] = {ImVec2(left, account_top), ImVec2(left + width, account_top + height)};
    const float split = top + 3 * (height + gap);
    out.rows[3] = {ImVec2(left, split), ImVec2(left + half, split + height)};
    out.rows[4] = {ImVec2(left + width - half, split), ImVec2(left + width, split + height)};
    return out;
}

int HomeUi::draw(ModuleManager& modules, const HomeFrame& frame, const ui::MarkLayout& mark,
                 ImFont* mark_font, bool interactive, float ui_scale, float delta, ImDrawList* list,
                 const ui::Sprite* icons, bool background_drawn, ui::Glass account_glass,
                 float account_scale) {
    const ImVec2 size = ImGui::GetIO().DisplaySize;
    if (!list || size.x < 120 || size.y < 100) return home_action_none;
    const auto prefs = ui::preferences(modules);
    const bool accounts_were_visible = accounts.visible();
    const float k = std::clamp(ui_scale, layout::home_min_scale, 4.0f);
    const int start_vertex = list->VtxBuffer.Size;
    if (!background_drawn) wipe(list, size, frame.wipe);
    int action = home_action_none;



    const Layout placed = layout_for(size, mark, mark_font, k);


    const float beneath = 1 - accounts.cover();
    if (frame.covered && placed.room && beneath > 0.001f) {
        static constexpr const char* names[home_buttons]{"Singleplayer", "Multiplayer", "Accounts", "Options", "Quit"};
        static constexpr int actions[home_buttons]{home_action_singleplayer, home_action_multiplayer,
            home_action_none, home_action_options, home_action_quit};
        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(size);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
        ImGui::Begin("##onyx-home", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground |
            ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse |
            ImGuiWindowFlags_NoBringToFrontOnFocus | (interactive ? 0 : ImGuiWindowFlags_NoInputs));
        ImGui::BeginDisabled(!interactive || accounts.visible());
        ImGui::PushID("onyx-home");
        const ui::Painter p{list, 1};
        for (int i = 0; i < home_buttons; ++i) {


            const float arrived = std::clamp(frame.button[i], 0.0f, 1.0f);
            const float entered = arrived * beneath;
            if (entered <= 0) continue;
            ui::Rect rect = placed.rows[i];
            const float rise = layout::home_button_rise * k * (1 - arrived);
            rect.min.y += rise; rect.max.y += rise;
            ImGui::PushID(i);


            ImGui::BeginDisabled(arrived < 0.98f);
            if (ui::hit("home", rect)) {
                if (i == 2) accounts.opened = true;
                else action = actions[i];
            }
            const bool hovered = ImGui::IsItemHovered();
            const float glow = hover[i].update(hovered ? 1.0f : 0.0f, delta, prefs.reduced ? 48.0f : 22.0f);
            p.draw->AddRectFilled(rect.min, rect.max,
                p.white((0.055f + 0.045f * glow) * entered), layout::home_button_radius * k);
            if (prefs.borders)
                p.draw->AddRect(rect.min, rect.max, p.white(0.085f * entered),
                                layout::home_button_radius * k);
            const float middle = (rect.min.y + rect.max.y) * 0.5f;


            const float text_size = layout::home_text * k;
            const float text_width = p.measure(names[i], text_size);
            const float block = (layout::home_icon_box + layout::home_icon_gap) * k + text_width;
            const float block_left = std::max(rect.min.x + layout::row_padding * k,
                                              rect.min.x + (rect.width() - block) * 0.5f);
            const float box = layout::home_icon_box * k;
            const ImVec2 icon(block_left + box * 0.5f, middle);
            const float ink = (0.72f + 0.28f * glow) * entered;
            if (i == 2) {
                ui::account_icon(p.draw, ui::AccountIcon::person,
                    ImVec2(icon.x - box * 0.5f, icon.y - box * 0.5f), box, p.white(ink));
            } else {


                const int sprite = i < 2 ? i : i - 1;
                if (icons && icons[sprite].valid)
                    p.pixel_image(icons[sprite].id, ImVec2(icon.x - box * 0.5f, icon.y - box * 0.5f),
                        ImVec2(icon.x + box * 0.5f, icon.y + box * 0.5f),
                        icons[sprite].uv_min, icons[sprite].uv_max, p.white(ink));
            }
            p.label(ImVec2(block_left + (layout::home_icon_box + layout::home_icon_gap) * k,
                           middle - text_size * 0.5f),
                rect.max.x - layout::row_padding * k, names[i], ink, text_size);
            p.focus(rect);
            ImGui::EndDisabled();
            ImGui::PopID();
        }
        ImGui::PopID();
        ImGui::EndDisabled();
        ImGui::End();
        ImGui::PopStyleVar(2);
    }



    if (accounts_were_visible)
        accounts.draw(interactive,account_scale,delta,prefs,account_glass);



    const auto scale = ImGui::GetIO().DisplayFramebufferScale;
    for (int i = start_vertex; i < list->VtxBuffer.Size; ++i) {
        auto& position = list->VtxBuffer[i].pos;
        position.x = (std::round(position.x * scale.x * 16) + 0.5f) / (scale.x * 16);
        position.y = (std::round(position.y * scale.y * 16) + 0.5f) / (scale.y * 16);
    }
    if (returning && !accounts.opened) {
        returning = false;
        action = home_action_back;
    }
    return action;
}
}
