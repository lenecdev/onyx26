#pragma once
#include "arrows_ui.hpp"
#include "imgui.h"
#include "pointer_chevron_bytes.hpp"
#include "pointer_outline_bytes.hpp"
#include "pointer_solid_bytes.hpp"
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>

namespace onyx {






class ArrowSprites {
    struct Image {
        int size{};
        std::vector<uint8_t> rgba;
    };
    struct Claim {
        size_t design{};
        Image image;
        int rect = -1;
    };
    std::vector<Claim> claims_;
    static constexpr int smallest = 8;

    static Image decode(const unsigned char* bytes, size_t length, int size) {
        Image image{size, std::vector<uint8_t>(static_cast<size_t>(size) * size * 4)};
        if (length != static_cast<size_t>(size) * size * 2) return {};
        for (size_t i = 0; i < static_cast<size_t>(size) * size; ++i) {
            const uint8_t grey = bytes[i * 2], alpha = bytes[i * 2 + 1];
            image.rgba[i * 4] = image.rgba[i * 4 + 1] = image.rgba[i * 4 + 2] = grey;
            image.rgba[i * 4 + 3] = alpha;
        }
        return image;
    }


    static Image halve(const Image& from) {
        Image to{(from.size + 1) / 2, {}};
        to.rgba.resize(static_cast<size_t>(to.size) * to.size * 4);
        for (int y = 0; y < to.size; ++y) for (int x = 0; x < to.size; ++x) {
            float colour = 0, alpha = 0;
            for (int dy = 0; dy < 2; ++dy) for (int dx = 0; dx < 2; ++dx) {
                const int sx = std::min(from.size - 1, x * 2 + dx), sy = std::min(from.size - 1, y * 2 + dy);
                const uint8_t* texel = &from.rgba[(static_cast<size_t>(sy) * from.size + sx) * 4];
                const float a = texel[3] / 255.0f;
                colour += texel[0] / 255.0f * a;
                alpha += a;
            }
            uint8_t* out = &to.rgba[(static_cast<size_t>(y) * to.size + x) * 4];
            const auto grey = static_cast<uint8_t>(std::clamp(alpha > 0 ? colour / alpha : 1.0f, 0.0f, 1.0f) * 255 + 0.5f);
            out[0] = out[1] = out[2] = grey;
            out[3] = static_cast<uint8_t>(std::clamp(alpha / 4, 0.0f, 1.0f) * 255 + 0.5f);
        }
        return to;
    }
    void chain(size_t design, Image image) {
        if (image.rgba.empty()) return;
        while (true) {
            Image next = image.size > smallest ? halve(image) : Image{};
            claims_.push_back({design, std::move(image), -1});
            if (next.rgba.empty()) break;
            image = std::move(next);
        }
    }
public:
    void reserve(ImFontAtlas& atlas) {
        claims_.clear();
        chain(static_cast<size_t>(ArrowDesign::Outline),
              decode(pointer_outline_bytes, sizeof(pointer_outline_bytes), 256));
        chain(static_cast<size_t>(ArrowDesign::Solid),
              decode(pointer_solid_bytes, sizeof(pointer_solid_bytes), 256));
        chain(static_cast<size_t>(ArrowDesign::Chevron),
              decode(pointer_chevron_bytes, sizeof(pointer_chevron_bytes), 120));
        for (auto& claim : claims_) claim.rect = atlas.AddCustomRectRegular(claim.image.size + 2, claim.image.size + 2);
    }



    bool fill(ImFontAtlas& atlas, ArrowArt& art) {
        art = {};
        unsigned char* pixels = nullptr;
        int width = 0, height = 0;
        atlas.GetTexDataAsRGBA32(&pixels, &width, &height);
        if (!pixels) return false;
        for (auto& claim : claims_) {
            const auto* rect = atlas.GetCustomRectByIndex(claim.rect);
            if (!rect || !rect->IsPacked()) return false;
            const int size = claim.image.size;


            for (int y = 0; y < size + 2; ++y)
                std::memset(pixels + (static_cast<size_t>(rect->Y + y) * width + rect->X) * 4, 0,
                            static_cast<size_t>(size + 2) * 4);
            for (int y = 0; y < size; ++y)
                std::memcpy(pixels + (static_cast<size_t>(rect->Y + 1 + y) * width + rect->X + 1) * 4,
                            claim.image.rgba.data() + static_cast<size_t>(y) * size * 4,
                            static_cast<size_t>(size) * 4);
            ArrowLevel level{};
            level.size = size;
            level.uv_min = ImVec2(static_cast<float>(rect->X + 1) / width, static_cast<float>(rect->Y + 1) / height);
            level.uv_max = ImVec2(static_cast<float>(rect->X + 1 + size) / width,
                                  static_cast<float>(rect->Y + 1 + size) / height);
            art.designs[claim.design].push_back(level);
        }
        claims_.clear();
        return true;
    }
};
}
