// The height of a wall before a Gamma Metroid on the requests of tests/world/gamma_climb.py, which has the original's side. stdin: for each wall the edge, the height of who
// asks, whether the polygon is closed, and its corners; stdout: the height.
#include <bit>
#include <cstdio>
#include <iostream>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "game/world/gamma_climb.h"

int main() {
    msr::crt::set_game_float_mode();
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        words >> std::hex;
        const auto next = [&words] { uint32_t value = 0; return words >> value, value; };
        const auto real = [&next] { return std::bit_cast<float>(next()); };
        const uint32_t edge = next();
        const float foot = real();
        msr::game::Polygon wall;
        wall.m_closed = next();
        for (uint32_t left = next(); left; --left) {
            const float x = real(), y = real();
            wall.m_corners.append({{x, y}, 1});
        }
        std::printf("%x\n", std::bit_cast<uint32_t>(msr::game::wall_height(wall, edge, foot)));
        std::fflush(stdout);
    }
}
