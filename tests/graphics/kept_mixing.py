"""Commands for a program's own stages: the original keeps them as commands, ours as the settings themselves."""
from graphics.commands import MIXING, Commands

LIGHT_SETUP = 0x001FAF80           # which of the chip's light setups: not told yet
KEPT_STAGES = 0x001E5EC8, MIXING, 0x00764580, None


class MixingCommands(Commands):
    def attach(self, original):
        import unicorn
        from unicorn import arm_const as arm
        super().attach(original)

        def back(uc, *_):
            uc.reg_write(arm.UC_ARM_REG_R0, uc.reg_read(arm.UC_ARM_REG_R1))
            uc.reg_write(arm.UC_ARM_REG_PC, uc.reg_read(arm.UC_ARM_REG_LR))
        original.uc.hook_add(unicorn.UC_HOOK_CODE, back, begin=LIGHT_SETUP, end=LIGHT_SETUP)
