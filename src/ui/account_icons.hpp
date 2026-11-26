#pragma once
#include "widgets.hpp"

namespace onyx::ui {


enum class AccountIcon { none, person, add, close, back, login, refresh, copy, trash,
                         network, check, key, browser, grid, details, store };
#include "account_icon_paths.inc"

inline void account_icon(ImDrawList* draw, AccountIcon icon, ImVec2 at, float size, ImU32 ink) {
    if (!draw || icon == AccountIcon::none || !std::isfinite(size) || size <= 0 ||
        (ink & IM_COL32_A_MASK) == 0) return;
    const auto framebuffer = ImGui::GetIO().DisplayFramebufferScale;
    const float raster = std::max(framebuffer.x,framebuffer.y);
    if (!std::isfinite(raster) || raster <= 0) return;





    const float coverage = std::min(1.0f,size*raster/12.0f);
    const auto alpha = static_cast<ImU32>(std::lround(
        static_cast<float>((ink & IM_COL32_A_MASK) >> IM_COL32_A_SHIFT)*coverage));
    ink = (ink & ~IM_COL32_A_MASK) | (alpha << IM_COL32_A_SHIFT);
    if (alpha == 0) return;



    struct QualityScope {
        ImDrawList* draw;
        ImDrawListFlags flags;
        float fringe, tolerance;
        ~QualityScope() {
            draw->Flags = flags;
            draw->_FringeScale = fringe;
            draw->_Data->CurveTessellationTol = tolerance;
        }
    } quality{draw,draw->Flags,draw->_FringeScale,draw->_Data->CurveTessellationTol};
    draw->Flags = (draw->Flags | ImDrawListFlags_AntiAliasedLines | ImDrawListFlags_AntiAliasedFill)
        & ~ImDrawListFlags_AntiAliasedLinesUseTex;
    draw->_FringeScale = 1.0f;


    draw->_Data->CurveTessellationTol = .1f*.1f;
    const int first = draw->VtxBuffer.Size;
    account_icon_paths(draw,icon,size*raster,ink);
    for (int i = first; i < draw->VtxBuffer.Size; ++i) {
        auto& point = draw->VtxBuffer[i].pos;
        point.x = at.x+point.x/raster;
        point.y = at.y+point.y/raster;
    }
}
}
