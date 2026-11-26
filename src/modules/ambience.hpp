#pragma once
#include "module_manager.hpp"
#include "../ambience_policy.hpp"
#include "../weather/weather_policy.hpp"

namespace onyx {






class AmbienceModule final : public Module {
    std::uint32_t epoch_{};
    void on_enable() override { ++epoch_; }
    void on_disable() override { ++epoch_; }
    AmbienceBright mode() const {
        const auto chosen = setting<SelectSetting>("bright").value();
        return chosen < static_cast<size_t>(ambience_bright_count)
            ? static_cast<AmbienceBright>(chosen) : AmbienceBright::Off;
    }
public:
    AmbienceModule() : Module("ambience", "Ambience", Category::Visual) {
        settings = {
            {"force_time", "Force time", BooleanSetting{false}},



            {"time", "Time", NumberSetting{6000, 0, 24000, 10}},
            {"light", "Light colour", ColorSetting{0xFFF2D2}},



            {"tint", "Tint", NumberSetting{0, 0, 1, 0.05}},
            {"bright", "Brightness", SelectSetting{{"Off", "Fullbright", "Night"}, 1, true}},

            {"gamma", "Gamma", NumberSetting{1, 0.05, 1, 0.05}},


            {"moonlight", "Gamma", NumberSetting{0.14, 0.02, 0.5, 0.01}},
            {"moon", "Moonlight", ColorSetting{0x8CA6E0}},




            {"moon_tint", "Moonlight tint", NumberSetting{1, 0, 1, 0.05}},






            {"grass", "Grass", ColorSetting{0x79C05A}},
            {"grass_tint", "Grass tint", NumberSetting{0, 0, 1, 0.05}},
            {"leaves", "Leaves", ColorSetting{0x59AE30}},
            {"leaves_tint", "Leaves tint", NumberSetting{0, 0, 1, 0.05}},
            {"water", "Water", ColorSetting{0x3F76E4}},
            {"water_tint", "Water tint", NumberSetting{0, 0, 1, 0.05}},



            {"force_clear", "Force clear", BooleanSetting{true}},


            {"weather", "Weather", SelectSetting{{"None", "Rain", "Snow", "Fog", "Fall"}, 0}},
            {"instant_weather_clear", "Instantly clear effects after switch", BooleanSetting{false}},

            {"rain_strength", "Strength", NumberSetting{0.7, 0.05, 1, 0.05}},
            {"rain_tilt", "Tilt", NumberSetting{12, -45, 45, 1}},
            {"rain_wind_dir", "Wind direction", NumberSetting{45, 0, 360, 5}},
            {"puddles", "Puddles", BooleanSetting{true}},
            {"puddle_amount", "Puddle amount", NumberSetting{0.5, 0, 1, 0.05}},
            {"reflections", "Reflections", NumberSetting{0.7, 0, 1, 0.05}},
            {"rain_volume", "Rain volume", NumberSetting{1, 0, 1, 0.05}},

            {"thunder", "Thunder", BooleanSetting{false}},
            {"bolt_rate", "Strikes a minute", NumberSetting{6, 1, 30, 1}},
            {"thunder_volume", "Thunder volume", NumberSetting{1, 0, 1, 0.05}},

            {"snow_strength", "Strength", NumberSetting{0.6, 0.05, 1, 0.05}},
            {"blizzard", "Blizzard", BooleanSetting{false}},
            {"wind", "Wind", NumberSetting{0.6, 0.05, 1, 0.05}},
            {"snow_wind_dir", "Wind direction", NumberSetting{90, 0, 360, 5}},
            {"wind_volume", "Wind volume", NumberSetting{0.8, 0, 1, 0.05}},

            {"vfog_density", "Density", NumberSetting{0.5, 0.05, 1, 0.05}},
            {"vfog_height", "Height", NumberSetting{8, 1, 48, 1}},
            {"vfog_speed", "Speed", NumberSetting{0.6, 0, 1, 0.05}},
            {"vfog_scale", "Billow size", NumberSetting{1, 0.25, 4, 0.05}},
            {"vfog_color", "Fog colour", ColorSetting{0xD2D9E6}}
        };
    }



    WeatherKind weather() const {
        static constexpr WeatherKind listed[]{WeatherKind::None, WeatherKind::Rain, WeatherKind::Snow,
                                              WeatherKind::Fog, WeatherKind::Fall};
        const auto chosen = setting<SelectSetting>("weather").value();
        if (chosen >= std::size(listed)) return WeatherKind::None;
        const WeatherKind kind = listed[chosen];
        return kind == WeatherKind::Rain && setting<BooleanSetting>("thunder").value ? WeatherKind::Thunder : kind;
    }
    bool setting_visible(std::string_view id) const override {
        if (id == "light") return setting<NumberSetting>("tint").value() > 0;
        if (id == "grass") return setting<NumberSetting>("grass_tint").value() > 0;
        if (id == "leaves") return setting<NumberSetting>("leaves_tint").value() > 0;
        if (id == "water") return setting<NumberSetting>("water_tint").value() > 0;
        const WeatherKind kind = weather();
        const bool rain = kind == WeatherKind::Rain || kind == WeatherKind::Thunder;
        const bool blizzard = kind == WeatherKind::Snow && setting<BooleanSetting>("blizzard").value;
        if (id == "rain_strength" || id == "rain_tilt" || id == "rain_wind_dir" || id == "puddles"
            || id == "reflections" || id == "rain_volume" || id == "thunder") return rain;
        if (id == "puddle_amount") return rain && setting<BooleanSetting>("puddles").value;
        if (id == "bolt_rate" || id == "thunder_volume") return kind == WeatherKind::Thunder;
        if (id == "snow_strength" || id == "blizzard") return kind == WeatherKind::Snow;
        if (id == "wind" || id == "snow_wind_dir") return blizzard;
        if (id == "wind_volume") return kind == WeatherKind::Snow;
        if (id.starts_with("vfog_")) return kind == WeatherKind::Fog;
        if (id == "time") return setting<BooleanSetting>("force_time").value;
        if (id == "gamma") return mode() == AmbienceBright::Fullbright;
        if (id == "moonlight" || id == "moon_tint") return mode() == AmbienceBright::Night;


        if (id == "moon") return mode() == AmbienceBright::Night
                              && setting<NumberSetting>("moon_tint").value() > 0;
        return true;
    }
    static float channel(unsigned packed, int shift) {
        return static_cast<float>((packed >> shift) & 0xFFu) / 255.0f;
    }



    AmbienceSnapshot snapshot(unsigned accent) const {
        const unsigned light = setting<ColorSetting>("light").resolve(accent);
        const unsigned moon = setting<ColorSetting>("moon").resolve(accent);
        AmbienceSnapshot ambience{};
        ambience.enabled = enabled();
        ambience.epoch = epoch_;
        ambience.force_time = setting<BooleanSetting>("force_time").value;
        ambience.time = static_cast<float>(setting<NumberSetting>("time").value());
        ambience.red = channel(light, 16); ambience.green = channel(light, 8);
        ambience.blue = channel(light, 0);
        ambience.tint = static_cast<float>(setting<NumberSetting>("tint").value());
        ambience.bright = static_cast<int>(mode());
        ambience.gamma = static_cast<float>(setting<NumberSetting>("gamma").value());
        ambience.moonlight = static_cast<float>(setting<NumberSetting>("moonlight").value());
        ambience.moon_red = channel(moon, 16); ambience.moon_green = channel(moon, 8);
        ambience.moon_blue = channel(moon, 0);
        ambience.moon_tint = static_cast<float>(setting<NumberSetting>("moon_tint").value());
        ambience.grass_rgb = setting<ColorSetting>("grass").resolve(accent);
        ambience.grass_tint = static_cast<float>(setting<NumberSetting>("grass_tint").value());
        ambience.leaves_rgb = setting<ColorSetting>("leaves").resolve(accent);
        ambience.leaves_tint = static_cast<float>(setting<NumberSetting>("leaves_tint").value());
        ambience.water_rgb = setting<ColorSetting>("water").resolve(accent);
        ambience.water_tint = static_cast<float>(setting<NumberSetting>("water_tint").value());
        return ambience;
    }
    WeatherSnapshot weather_snapshot(unsigned accent) const {
        const auto number = [this](const char* id) {
            return static_cast<float>(setting<NumberSetting>(id).value());
        };
        WeatherSnapshot weather{};
        weather.enabled = enabled();
        weather.epoch = epoch_;
        weather.force_clear = setting<BooleanSetting>("force_clear").value;
        weather.instant_clear = setting<BooleanSetting>("instant_weather_clear").value;
        weather.kind = static_cast<int>(this->weather());
        weather.rain_strength = number("rain_strength");
        weather.rain_tilt = number("rain_tilt");
        weather.rain_wind_dir = number("rain_wind_dir");
        weather.puddles = setting<BooleanSetting>("puddles").value;
        weather.puddle_amount = number("puddle_amount");
        weather.reflections = number("reflections");
        weather.rain_volume = number("rain_volume");
        weather.bolt_rate = number("bolt_rate");
        weather.thunder_volume = number("thunder_volume");
        weather.snow_strength = number("snow_strength");
        weather.blizzard = setting<BooleanSetting>("blizzard").value;
        weather.wind = number("wind");
        weather.snow_wind_dir = number("snow_wind_dir");
        weather.wind_volume = number("wind_volume");
        weather.fog_density = number("vfog_density");
        weather.fog_height = number("vfog_height");
        weather.fog_speed = number("vfog_speed");
        weather.fog_scale = number("vfog_scale");
        const unsigned fog = setting<ColorSetting>("vfog_color").resolve(accent);
        weather.fog_red = channel(fog, 16); weather.fog_green = channel(fog, 8);
        weather.fog_blue = channel(fog, 0);
        return weather;
    }
};
}
