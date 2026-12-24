"""The 3DS's tick counter (svc 0x28), answered from a list the case gives: Case(..., ticks=[100, 300]).

Both sides read the same list: the original at its svc, ours in system_tick (platform/clock/system_tick.h), which this file
stands in for. Past the list's end each read is a second later than the one before, so nothing waits for ever. How often
each side read it is compared."""
import ctypes

from harness.additions import Addition

SECOND = 268111856
MASK = (1 << 64) - 1


class SystemClock(Addition):
    glue = """
#include <vector>
#include "platform/clock/system_tick.h"
static std::vector<uint64_t> harness_ticks;
static uint32_t harness_ticks_read;
uint64_t msr::system_tick() {
    const uint32_t at = harness_ticks_read++, count = static_cast<uint32_t>(harness_ticks.size());
    return at < count ? harness_ticks[at] : harness_ticks.back() + (at - count + 1) * msr::kTicksPerSecond;
}
extern "C" void harness_set_ticks(const uint64_t* ticks, uint32_t count) {
    harness_ticks.assign(ticks, ticks + count);
    harness_ticks_read = 0;
}
extern "C" uint32_t harness_read_ticks() { return harness_ticks_read; }
"""

    def attach(self, original):
        import unicorn
        from unicorn import arm_const as arm

        def svc(uc, _number, _data):
            thumb = uc.reg_read(arm.UC_ARM_REG_CPSR) >> 5 & 1
            asked = int.from_bytes(uc.mem_read(uc.reg_read(arm.UC_ARM_REG_PC) - (2 if thumb else 4), 1), "little")
            if asked != 0x28:
                raise RuntimeError(f"the original called svc 0x{asked:02X}, which the test's clock doesn't answer")
            at, self.read = self.read, self.read + 1
            tick = self.ticks[at] if at < len(self.ticks) else self.ticks[-1] + (at - len(self.ticks) + 1) * SECOND
            uc.reg_write(arm.UC_ARM_REG_R0, tick & 0xFFFFFFFF)
            uc.reg_write(arm.UC_ARM_REG_R1, tick >> 32 & 0xFFFFFFFF)
        original.uc.hook_add(unicorn.UC_HOOK_INTR, svc)

    def _given(self, case):
        self.ticks, self.read = [t & MASK for t in case.given["ticks"]], 0

    def before_original(self, original, case):
        self._given(case)

    def after_original(self, original, case):
        return self.read

    def before_ours(self, library, case):
        self._given(case)
        library.harness_set_ticks((ctypes.c_uint64 * len(self.ticks))(*self.ticks), ctypes.c_uint32(len(self.ticks)))

    def after_ours(self, library, case):
        return library.harness_read_ticks()
