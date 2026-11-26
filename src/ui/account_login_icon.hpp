#pragma once
#include "widgets.hpp"
#include <array>

namespace onyx::ui {
#include "account_login_mask.inc"



class AccountLoginIcon {
public:
    void reserve(ImFontAtlas& atlas) {
        ready = false;
        for (std::size_t i = 0; i < sizes.size(); ++i)
            rects[i] = atlas.AddCustomRectRegular(sizes[i]+2,sizes[i]+2);
    }
    bool fill(ImFontAtlas& atlas) {
        unsigned char* pixels = nullptr;
        int width = 0, height = 0;
        atlas.GetTexDataAsRGBA32(&pixels,&width,&height);
        if (!pixels) return false;
        for (std::size_t i = 0; i < sizes.size(); ++i) {
            const auto* rect = atlas.GetCustomRectByIndex(rects[i]);
            if (!rect->IsPacked()) return false;
            const int side = sizes[i];
            const double step = 128.0/side;
            for (int y = -1; y <= side; ++y) for (int x = -1; x <= side; ++x) {
                double coverage = 0;
                if (x >= 0 && y >= 0 && x < side && y < side) {
                    const double x0 = x*step, x1 = (x+1)*step;
                    const double y0 = y*step, y1 = (y+1)*step;
                    for (int sy = static_cast<int>(y0); sy < std::min(128,static_cast<int>(std::ceil(y1))); ++sy)
                        for (int sx = static_cast<int>(x0); sx < std::min(128,static_cast<int>(std::ceil(x1))); ++sx) {
                            const double area = (std::min(x1,sx+1.0)-std::max(x0,static_cast<double>(sx))) *
                                (std::min(y1,sy+1.0)-std::max(y0,static_cast<double>(sy)));
                            coverage += account_login_mask[sy*128+sx]*area;
                        }
                    coverage /= step*step;
                }
                auto* pixel = pixels+((rect->Y+y+1)*width+rect->X+x+1)*4;


                pixel[0] = pixel[1] = pixel[2] = 255;
                pixel[3] = static_cast<unsigned char>(std::clamp(coverage,0.0,255.0)+.5);
            }
            images[i] = {ImVec2(float(rect->X+1)/width,float(rect->Y+1)/height),
                ImVec2(float(rect->X+1+side)/width,float(rect->Y+1+side)/height)};
        }
        ready = true;
        return true;
    }
    Sprite get(ImTextureID texture, float pixels) const {
        if (!ready || !texture) return {};
        std::size_t nearest = 0;
        for (std::size_t i = 1; i < sizes.size(); ++i)
            if (std::abs(sizes[i]-pixels) < std::abs(sizes[nearest]-pixels)) nearest = i;
        return {texture,images[nearest].min,images[nearest].max,1,true};
    }
private:


    static constexpr std::array<int, 13> sizes{4,8,12,16,24,32,40,48,56,64,80,96,128};
    std::array<int, sizes.size()> rects{};
    std::array<Rect, sizes.size()> images{};
    bool ready{};
};
}
