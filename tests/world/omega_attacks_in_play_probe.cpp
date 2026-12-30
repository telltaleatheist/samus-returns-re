// The game itself, without a window: how the Omega Metroid of Area 7 attacks Samus from near by. She stands before it, and it chooses. While its shell is whole it slaps her, strikes her with its tail and
// goes after her with its claws, up to three strokes. Once its chest is open it bites as well, warning her in one of three ways that is never the last one again. When she is farther off it leaps at her,
// in one of three widths. Its attacks with plasma from far off
// are kept from it here, so that these come sooner; omega_plasma_in_play_probe.cpp has those. The argument is what the random numbers begin with, and moves when she comes and where she stands.
#include "omega_attacks_in_play.h"

namespace {

const Part kParts[] = {
    {"the first seal", 1500, opens_first_seal},
    {"through the door", 700, comes_in},
    {"it comes", 900, [](uint32_t) { return !g_cutscenes.plays() && omega().ai->m_fights; }},
    {"from near by", 5000, [](uint32_t since) {
        const Omega it = omega();
        if (since == 0) begins(), without_plasma(it);
        look(since);
        // In the end of its arena only its plasma and its leap are left to it, so without those it would stand there for good.
        static uint32_t stood = 0;
        stood = stands(it) ? stood + 1 : 0;
        if (stands(it) && (std::fabs(here().x - it.at().x) > 500 || stood > 180)) puts_before(it, 380 + 5 * float(first_number));
        if (since < 1200 || !stands(it) || did["attackclaw3"] + did["attackclaw3fast"] == 0 || did["attacktail2"] == 0 || came["SLAP"].hit == 0) return false;
        tell();
        check(came["CLAW"].hit > 0 && came["TAIL"].hit > 0 && came["SLAP"].hit > 0, "its claws, its tail and its slap each hit her");
        check(!after_tail.empty() && after_tail[0] != "attacktail2", "the first time it doesn't strike twice with its tail, but later");
        check(!came.contains("BITE"), "with its shell whole it doesn't bite");
        return true;
    }},
    {"it bites", 5000, [](uint32_t since) {
        const Omega it = omega();
        if (since == 0) begins(), hits(it, kMissile, "chest", 5000);
        look(since);
        if (it.ai->m_has_shell) return false;
        it.ai->m_shell_recovered = 1;                // it stays open
        if (stands(it) && std::fabs(std::fabs(here().x - it.at().x) - 360) > 20) puts_before(it, 360);
        if (!stands(it) || bites.size() < 6) return false;
        tell();
        check(came["BITE"].hit > 2, "its chest is open, and it bites her");
        bool twice = false;
        for (size_t i = 1; i < bites.size(); ++i) twice |= bites[i] == bites[i - 1];
        check(!twice && std::set(bites.begin(), bites.end()).size() > 1 && bites.back() == it.ai->m_last_bite.c_str(), "it warns her in several ways, never twice in the same");
        return true;
    }},
    {"it leaps", 6000, [](uint32_t since) {
        const Omega it = omega();
        if (since == 0) begins();
        look(since);
        if (did["attackcrushingjump"] && did["attackcrushingjumpshorter"] && did["attackcrushingjumpshortest"] && stands(it)) {
            tell();
            check(came["CRUSHINGJUMP"].hit > 0, "it leaps at her from farther off, in three widths for how far she is, and comes down on her");
            return true;
        }
        // It walks to her until it leaps, so from so far off it comes to do each.
        if (since % 80 == 0) puts_before(it, !did["attackcrushingjump"] ? 1650 : !did["attackcrushingjumpshorter"] ? 1300 : 900);
        return false;
    }},
};
const std::span<const Part> parts = kParts;

}  // namespace

int main(int count, char** words) {
    if (count > 1) first_number = uint32_t(std::strtoul(words[1], nullptr, 10));
    void(&alpha), void(&fight_is_on);
    return play(20000, 9);
}
