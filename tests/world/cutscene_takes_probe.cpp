// What a cutscene's file says and where its scene is heard from, for cutscene_takes.py: a command on each line, and what it leaves.
#include <bit>
#include <cstdio>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "game/world/cutscene.h"

using namespace msr;
using namespace msr::game;

int main() {
    Take take;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what;
        words >> what;
        const auto number = [&words] {
            std::string word;
            words >> word;
            return std::bit_cast<float>(uint32_t(std::stoul(word, nullptr, 16)));
        };
        const auto bits = [](float value) { return std::bit_cast<uint32_t>(value); };
        if (what == "read") {
            std::string hex;
            words >> hex;
            std::vector<uint8_t> data;
            for (size_t i = 0; i + 1 < hex.size(); i += 2) data.push_back(static_cast<uint8_t>(std::stoi(hex.substr(i, 2), nullptr, 16)));
            take = {};
            std::printf("good %d\n", take.read(data));
            for (const String* const each : {&take.m_next, &take.m_start_script, &take.m_end_script, &take.m_skip_script, &take.m_last_script}) std::printf("text %s\n", each->c_str());
            std::printf("camera %s\n", take.m_camera_file.c_str());
            std::printf("on");
            for (const StringId& each : take.m_turned_on) std::printf(" %s", each.c_str());
            std::puts("");
            std::printf("flags %d %d %d %d %d %d %d %d\n", take.m_shows_level, take.m_can_be_skipped, take.m_about_camera, take.m_effects_begin_off, take.m_has_file_colors, take.m_ends_music, take.m_comes_back, take.m_keeps_slanted_view);
            std::printf("numbers");
            for (const float each : {take.m_at.x, take.m_at.y, take.m_at.z, take.m_leave_time, take.m_enter_time, take.m_enter_factor, take.m_ear_before_target, take.m_ear_nearest, take.m_ear_farthest})
                std::printf(" %08x", bits(each));
            std::puts("");
        } else if (what == "ear") {
            Vector3 from, to;
            for (float* const each : {&from.x, &from.y, &from.z, &to.x, &to.y, &to.z}) *each = number();
            const Vector3 ear = take.ear_between(from, to);
            std::printf("ear %08x %08x %08x share %08x\n", bits(ear.x), bits(ear.y), bits(ear.z), bits(take.m_ear_share));
        }
    }
}
