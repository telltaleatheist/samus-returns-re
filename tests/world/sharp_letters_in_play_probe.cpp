// The sharp letters with the game's own fonts, without a window or a graphics card: what would be lent, for which texture, and when. The dump is MSR_DUMP's.
#include "game/text/fonts.h"
#include "upgrades/sharp_letters.h"
#include "used_in_play.h"

namespace {

struct Lent {
    const void* texels;
    int width, height, sizes;
    bool operator==(const Lent&) const = default;
};
std::vector<Lent> lent;
int times = 1;
bool has_room = true;

LettersWindow window() {
    return {[] { return times; }, [](const game::Texture& its) { return std::vector<uint8_t>(size_t(its.m_width) * its.m_height * 4, 255); },
            [](const void* texels, const uint8_t* rgba, int width, int height, int sizes) {
                if (!has_room) return false;
                lent.push_back({texels, width, height, sizes});
                return rgba || !width;
            }};
}

const std::vector<Part> kParts{
    {"the letters", 10, [](uint32_t) {
        const game::Texture& sheet = *text::g_fonts->loaded("digital_medium")->texture();
        const void* const texels = sheet.m_texels;
        const auto of = [&](int n, int sizes) { return Lent{texels, sheet.m_width * n, sheet.m_height * n, sizes}; };
        const Lent none{texels, 0, 0, 0};
        check(!text::g_fonts->loaded("no such font"), "a font that has no name isn't loaded");
        {
            SharpLetters letters(window(), true);
            letters.step();
            check(lent.empty(), "at the 3DS's own size nothing is lent");
            times = 2;
            letters.step(), letters.step();
            check(lent == std::vector{of(2, 2)}, "a finer one once, for the texture that the fonts share");
            times = 3;
            letters.step(), letters.step();
            check(lent == std::vector{of(2, 2), of(3, 2)}, "another for a larger window, in the place of the one before");
            script::call("GUIManager.LoadCurrentLanguageResources");
            letters.step();
            check(lent.size() == 2, "the same fonts named anew change nothing");
            times = 1;
            letters.step(), letters.step();
            check(lent.size() == 3 && lent.back() == none, "and the game's own again");
            has_room = false, times = 2;
            letters.step(), letters.step();
            has_room = true;
        }
        check(lent.size() == 3, "if the card has no room nothing is lent, and it isn't tried at each step");
        {
            SharpLetters letters(window(), false);
            letters.step();
            check(lent.size() == 3, "it isn't waited for");
            for (int i = 0; i < 500 && lent.size() == 3; ++i) SDL_Delay(10), letters.step();
            check(lent.size() == 4 && lent.back() == of(2, 2), "and is there once the thread is done");
            times = 9;
            letters.step();   // and goes while it draws
        }
        check(lent.size() == 5 && lent.back() == none, "as it goes the game has its own again");
        return true;
    }},
};
const std::vector<Part>& parts() { return kParts; }
void each_step() {}

}  // namespace

int main() { return play("sharp-letters-in-play", 230, 11); }
