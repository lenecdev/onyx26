
#include "weather/autumn.hpp"
#include "weather/fog_noise.hpp"
#include "weather/runtime.hpp"
#include "weather/wind_synth.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>

using namespace onyx;
using namespace onyx::weather;

static bool near(double a, double b, double within = 1e-4) { return std::abs(a - b) < within; }

static Camera camera_at(double x, double y, double z) {
    Camera camera;

    camera.view_projection = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, -1, 0, 0, 0.05f, 0};
    camera.x = camera.feet_x = x;
    camera.y = y; camera.feet_y = y - 1.62;
    camera.z = camera.feet_z = z;
    camera.world = 7;
    return camera;
}

int main() {

    {
        WeatherSnapshot weather;
        weather.kind = static_cast<int>(WeatherKind::Thunder);
        assert(weather.active() == WeatherKind::None && !weather.clearing());
        weather.enabled = true;
        assert(weather.active() == WeatherKind::Thunder && weather.raining() && weather.clearing());
        weather.force_clear = false;
        assert(!weather.clearing());
        weather.kind = 99;
        assert(weather.weather() == WeatherKind::None && !weather.raining());
    }


    {
        Heightfield field;
        auto request = field.advance(0.5, 0.5, 1);
        assert(field.placed() && request.x0 == -field_half && request.z0 == -field_half && request.row == 0);
        std::vector<int> rows(static_cast<size_t>(request.rows) * field_size, 70*2);
        field.store(request, rows.data());
        assert(field.at(-field_half, -field_half) == 70);
        assert(field.exposed(-field_half + 0.5, 70, -field_half + 0.5));
        assert(!field.exposed(-field_half + 0.5, 69, -field_half + 0.5));
        int covered = request.rows;
        while (covered < field_size) covered += field.advance(0.5, 0.5, 1).rows;
        assert(covered == field_size);

        field.advance(5.5, 0.5, 1);
        assert(field.origin_x() == -field_half);
        field.advance(field_slack + 20.5, 0.5, 1);
        assert(field.origin_x() == field_slack + 20 - field_half);
        assert(field.at(-field_half, -field_half) == field_unknown);

        field.advance(field_slack + 20.5, 0.5, 2);
        assert(field.at(field.origin_x() + 1, field.origin_z()) == field_unknown);

        assert(field.exposed(100000, -60, 100000));
    }

    {
        WeatherSnapshot weather;
        weather.rain_tilt = 0;
        auto motion = rain_motion(weather);
        assert(near(motion.x, 0) && near(motion.z, 0) && near(motion.y, -rain_fall_speed));
        weather.rain_tilt = 45; weather.rain_wind_dir = 0;
        motion = rain_motion(weather);
        assert(near(motion.z, rain_fall_speed, 1e-3) && near(motion.x, 0, 1e-3));
        weather.rain_wind_dir = 90;
        motion = rain_motion(weather);
        assert(near(motion.x, -rain_fall_speed, 1e-3));
        assert(rain_drop_count(1) == rain_drops_max && rain_drop_count(0) > 0);
        assert(rain_drop_count(0.3f) < rain_drop_count(0.6f));
    }

    {
        float wet = 0;
        for (int i = 0; i < 10; ++i) wet = advance_wetness(wet, true, 1, 1);
        assert(wet > 0.45f && wet < 0.55f);
        for (int i = 0; i < 20; ++i) wet = advance_wetness(wet, true, 1, 1);
        assert(near(wet, 1));
        wet = advance_wetness(wet, false, 1, 30);
        assert(near(wet, 0.5));
        assert(advance_wetness(0.3f, false, 1, -1) == 0.3f);
    }


    {
        WeatherSnapshot weather;
        weather.enabled = true;
        weather.kind = static_cast<int>(WeatherKind::Rain);
        Heightfield field;
        auto request = field.advance(0.5, 0.5, 1);
        while (true) {
            std::vector<int> rows(static_cast<size_t>(request.rows) * field_size, 64*2);
            field.store(request, rows.data());
            if (request.row + request.rows == field_size) break;
            request = field.advance(0.5, 0.5, 1);
        }
        RainVoice voice;
        Random random;
        int sounds = 0;
        for (int i = 0; i < 600; ++i)
            if (auto sound = voice.advance(weather, field, 0.5, 65.62, 0.5, 1.0f / 60, random)) {
                ++sounds;
                assert(!sound->above && near(sound->y, 64) && near(sound->pitch, 1));
                assert(std::abs(sound->x - 0.5) <= 11 && std::abs(sound->z - 0.5) <= 11);
            }
        assert(sounds >= 30 && sounds <= 110);

        int muffled = 0;
        for (int i = 0; i < 120; ++i)
            if (auto sound = voice.advance(weather, field, 0.5, 60, 0.5, 1.0f / 60, random))
                muffled += sound->above ? 1 : 0;
        assert(muffled > 0);
        weather.kind = static_cast<int>(WeatherKind::Fog);
        assert(!voice.advance(weather, field, 0.5, 65.62, 0.5, 1, random));
    }


    {
        Runtime runtime;
        WeatherSnapshot weather;
        weather.enabled = true;
        OnyxWeatherFrame frame{};
        const auto camera = camera_at(5000.25, 70, -3.75);
        assert(!runtime.advance(weather, camera, 1.0f / 60, 1920, 1080, 0.01f, 0.05f, frame));
        weather.kind = static_cast<int>(WeatherKind::Rain);
        runtime.place(camera);
        assert(runtime.advance(weather, camera, 1.0f / 60, 1920, 1080, 0.01f, 0.05f, frame));
        assert(near(frame.camera[0], 5000.25 - 4096) && near(frame.camera[2], 4096 - 3.75));
        assert(frame.depth[2] > 0 && Runtime::falling(frame));
        assert(frame.field[0] == runtime.field().origin_x() - 5000 && frame.field[2] == field_size);
        assert(frame.phase[0] >= 0 && frame.phase[0] < rain_box);

        float product = 0;
        for (int k = 0; k < 4; ++k) product += frame.view_projection[k * 4 + 1] * frame.inverse[1 * 4 + k];
        assert(near(product, 1, 1e-3));

        auto under = camera;
        under.submerged = true;
        assert(runtime.advance(weather, under, 1.0f / 60, 1920, 1080, 0.01f, 0.05f, frame));
        assert(!Runtime::falling(frame));

        weather.enabled = false;
        int frames = 0;
        while (runtime.advance(weather, camera, 0.25f, 1920, 1080, 0.01f, 0.05f, frame)) {
            assert(!Runtime::falling(frame));
            ++frames;
            assert(frames < 10000);
        }
        assert(runtime.wetness() == 0 && runtime.overcast() == 0);
    }

    {
        Runtime runtime;WeatherSnapshot w;w.enabled=true;w.instant_clear=true;
        auto camera=camera_at(0,70,0);runtime.place(camera);OnyxWeatherFrame frame{};
        for(auto kind:{WeatherKind::Rain,WeatherKind::Snow,WeatherKind::Fog}) {
            w.kind=static_cast<int>(kind);
            for(int i=0;i<120;i++)runtime.advance(w,camera,.25f,800,600,.01f,.05f,frame);
            w.kind=static_cast<int>(WeatherKind::None);
            assert(!runtime.advance(w,camera,0,800,600,.01f,.05f,frame));
            assert(runtime.wetness()==0 && runtime.cover()==0 && runtime.snowfall()==0 && runtime.overcast()==0);
            assert(runtime.field().placed());
        }
        Heightfield field;auto request=field.advance(0,0,1);
        std::vector<int> rows(request.rows*field_size,-20*2+1);
        field.store(request,rows.data());
        assert(field.at(request.x0,request.z0)==-20 && field.data()[0]==-19.75f);
    }

    {
        AmbienceLight light{1, 0.9f, 0.8f, 1, 0.1f, 0.1f, 0.1f, 0.5f, 0};
        assert(!apply_weather_light(0, 0, light));
        assert(apply_weather_light(1, 0, light));
        assert(near(light.sky_factor, 0.55f) && near(light.ambient_red, 0.1f));
        assert(light.sky_red < 1 && light.sky_blue > 0.8f);
    }

    {
        AmbienceLight light{0.2f, 0.2f, 0.3f, 0.1f, 0, 0, 0, 0.5f, 0};
        assert(apply_weather_light(0, 1, light));
        assert(near(light.sky_factor, 1) && near(light.sky_red, 0.85f) && near(light.ambient_red, 0.3f));
    }

    {
        Random random;
        const Strike strike = make_strike(random);
        assert(strike.stroke_count >= 2 && strike.stroke_count <= 4);
        assert(!strike.bolt.empty() && strike.bolt.size() <= static_cast<size_t>(bolt_segments_max));
        assert(strike.distance >= 90 && strike.distance <= 1200);
        assert(strike_brightness(strike, 0) > 0.9f);
        assert(strike_brightness(strike, 0.02f) < strike_brightness(strike, 0));
        assert(strike_brightness(strike, strike_life + 0.01f) == 0);

        float lowest = 1e9f, highest = -1e9f;
        for (const auto& s : strike.bolt) {
            lowest = std::min({lowest, s.ay, s.by});
            highest = std::max({highest, s.ay, s.by});
        }
        assert(lowest <= 0.01f && highest >= 150);
    }


    {
        WeatherSnapshot weather;
        weather.enabled = true;
        weather.kind = static_cast<int>(WeatherKind::Thunder);
        weather.bolt_rate = 12;
        Storm storm;
        Random random;
        int seen = 0, heard = 0;
        float bearing, distance;
        size_t strikes = 0;
        for (int i = 0; i < 60 * 300; ++i) {
            storm.advance(weather, 1.0f / 60, random, [&](const Thunder& thunder) {
                heard += thunder.impact ? 0 : 1;
                assert(thunder.distance >= 90);
            });
            if (storm.strikes().size() > strikes) ++seen;
            strikes = storm.strikes().size();
            if (!storm.strikes().empty()) assert(storm.flash(bearing, distance) >= 0);
        }
        assert(seen >= 30 && seen <= 90);
        assert(heard >= seen - 2 && heard <= seen);
        std::vector<float> items;
        const int segments = storm.segments(items);
        assert(items.size() == static_cast<size_t>(segments) * 12);

        weather.kind = static_cast<int>(WeatherKind::Rain);
        for (int i = 0; i < 60 * 10; ++i) storm.advance(weather, 1.0f / 60, random, [](const Thunder&) {});
        assert(storm.quiet());
    }


    {
        WeatherSnapshot weather;
        weather.enabled = true;
        weather.kind = static_cast<int>(WeatherKind::Snow);
        auto motion = snow_motion(weather, 1);
        assert(std::abs(motion.y) < 2 && std::hypot(motion.x, motion.z) < 1);
        float calm, calm_distance;
        snow_haze(weather, 1, calm, calm_distance);
        weather.blizzard = true; weather.wind = 1; weather.snow_wind_dir = 0;
        motion = snow_motion(weather, 1);
        assert(near(motion.z, blizzard_speed, 1e-3) && near(motion.x, 0, 1e-3));
        assert(std::abs(snow_motion(weather, 1.4f).z) > std::abs(snow_motion(weather, 0.5f).z));
        float storm, storm_distance;
        snow_haze(weather, 1, storm, storm_distance);
        assert(storm > calm && storm_distance < calm_distance);
        assert(snow_flake_count(weather) > 10000 && snow_flake_count(weather) <= snow_flakes_max);

        Gusts gusts;
        Random random;
        float low = 9, high = 0;
        for (int i = 0; i < 60 * 120; ++i) {
            const float g = gusts.advance(1.0f / 60, random);
            low = std::min(low, g); high = std::max(high, g);
        }
        assert(low >= 0.3f && low < 0.6f && high > 1.1f && high <= 1.56f);


        float cover = 0;
        for (int i = 0; i < 25; ++i) cover = advance_cover(cover, true, 1, 1);
        assert(near(cover, 0.5f));
        for (int i = 0; i < 100; ++i) cover = advance_cover(cover, true, 1, 1);
        assert(near(cover, 1));
        assert(advance_cover(0, true, 0, 10) < advance_cover(0, true, 1, 10));
        cover = advance_cover(cover, false, 1, 60);
        assert(near(cover, 0.5f));

        Runtime runtime;
        OnyxWeatherFrame frame{};
        const auto camera = camera_at(0.5, 70, 0.5);
        runtime.place(camera);
        assert(runtime.advance(weather, camera, 1.0f / 60, 800, 600, 0.01f, 0.05f, frame));
        assert(frame.counts[1] > 0 && frame.depth[2] == 0 && frame.haze[0] > 0.3f && Runtime::falling(frame));
    }

    {
        for (int layer = 0; layer < wind::layers; ++layer) {
            const auto pcm = wind::render(layer);
            assert(pcm.size() == static_cast<size_t>(wind::rate * wind::loop_seconds));
            int peak = 0;
            for (auto v : pcm) peak = std::max(peak, std::abs(static_cast<int>(v)));
            assert(peak > 20000);

            const int join = std::abs(pcm.back() - pcm.front());
            assert(join < 12000);
        }
        const auto calm = wind::mix(1, 0.4f, 1), gale = wind::mix(1, 1.4f, 1);
        assert(calm.gain[wind::Whistle] == 0 && gale.gain[wind::Whistle] > 0.3f);
        assert(gale.gain[wind::Body] > calm.gain[wind::Body] && gale.pitch[wind::Whistle] > calm.pitch[wind::Whistle]);
        const auto mute = wind::mix(1, 1.4f, 0);
        for (float gain : mute.gain) assert(gain == 0);
    }

    {
        WeatherSnapshot weather;
        weather.enabled = true;
        weather.kind = static_cast<int>(WeatherKind::Fog);
        weather.fog_density = 0.8f;
        Runtime runtime;
        OnyxWeatherFrame frame{};
        const auto camera = camera_at(0.5, 70, 0.5);
        runtime.place(camera);

        assert(runtime.advance(weather, camera, 1, 800, 600, 0.01f, 0.05f, frame));
        assert(near(frame.fog_color[3], 0.0625f) && near(frame.fog[0], 0.8f) && !Runtime::falling(frame));
        for (int i = 0; i < 16; ++i) runtime.advance(weather, camera, 0.25f, 800, 600, 0.01f, 0.05f, frame);
        assert(near(frame.fog_color[3], 1));
        weather.kind = static_cast<int>(WeatherKind::None);
        int frames = 0;
        while (runtime.advance(weather, camera, 0.25f, 800, 600, 0.01f, 0.05f, frame)) assert(++frames < 1000);
        assert(frames > 10);
    }

    {
        WeatherSnapshot weather;
        weather.enabled = true;
        weather.kind = static_cast<int>(WeatherKind::Fall);
        Runtime runtime;
        OnyxWeatherFrame frame{};
        const auto camera = camera_at(0.5, 70, 0.5);
        runtime.place(camera);
        for (int i = 0; i < 60; ++i) runtime.advance(weather, camera, 1.0f / 60, 800, 600, 0.01f, 0.05f, frame);
        assert(!Runtime::falling(frame) && runtime.overcast() == 0 && runtime.items().empty());
    }

    {
        for (int period : {4, 8, 16})
            for (float x : {0.3f, 1.7f, 3.9f})
                assert(near(fog_value(x, 2.2f, 0.9f, period, 3), fog_value(x + period, 2.2f, 0.9f - period, period, 3)));
        const auto texels = fog_noise();
        assert(texels.size() == static_cast<size_t>(fog_noise_size) * fog_noise_size * fog_noise_size * 4);
    }

    {
        float r = 0.02f, g = 0.03f, b = 0.08f;
        const float before = 0.2126f * r + 0.7152f * g + 0.0722f * b;
        assert(whiten_fog(1, r, g, b));
        assert(near(0.2126f * r + 0.7152f * g + 0.0722f * b, before, 2e-3));
        assert(std::abs(r - g) < 0.002f && b < 0.06f);
        float day_r = 0.5f, day_g = 0.7f, day_b = 1.0f;
        assert(!whiten_fog(0, day_r, day_g, day_b) && day_r == 0.5f);
    }


    {
        std::vector<unsigned> seen;
        for (int x = -60; x < 60; x += 5)
            for (int z = -60; z < 60; z += 5) {
                const unsigned rgb = static_cast<unsigned>(autumn_leaves(x, 70, z, 0x59AE30)) & 0xFFFFFF;
                assert(((rgb >> 16) & 0xFF) >= ((rgb >> 8) & 0xFF) || (rgb & 0xFF) < 0x60);
                bool known = false;
                for (unsigned c : seen) known = known || (c >> 20) == (rgb >> 20);
                if (!known) seen.push_back(rgb);
            }
        assert(seen.size() >= 4);

        int warm = 0;
        for (int x = 0; x < 200; x += 7) {
            const unsigned rgb = static_cast<unsigned>(autumn_leaves(x, 70, -x, 0)) & 0xFFFFFF;
            warm += ((rgb >> 8) & 0xFF) * 2 > ((rgb >> 16) & 0xFF) ? 1 : 0;
        }
        assert(warm >= 22);
        assert(autumn_leaves(-17, 64, -3, 0x59AE30) == autumn_leaves(-17, 64, -3, 0x59AE30));
        assert((static_cast<unsigned>(autumn_leaves(3, 64, 3, static_cast<int>(0xFF59AE30u))) >> 24) == 0xFF);
        const unsigned grass = static_cast<unsigned>(autumn_grass(10, -10, 0x79C05A)) & 0xFFFFFF;
        assert(((grass >> 16) & 0xFF) > ((grass >> 8) & 0xFF) && (grass & 0xFF) < 0x80);
        AmbienceRebuild rebuild;
        const std::uint32_t none[ambience_tint_kinds]{};
        assert(!rebuild.advance(none, 0.1f, 1));
        bool rebuilt = false;
        for (int i = 0; i < 10 && !rebuilt; ++i) rebuilt = rebuild.advance(none, 0.1f, 1);
        assert(rebuilt);
    }
    std::puts("PASS: weather policy");
    return 0;
}
