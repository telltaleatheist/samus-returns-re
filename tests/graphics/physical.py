"""Functions of the 3DS's that the tests answer at once."""
from harness.additions import Addition


class ReturnsAtOnce(Addition):
    address = 0

    def attach(self, original):
        import unicorn
        from unicorn import arm_const as arm
        original.uc.hook_add(unicorn.UC_HOOK_CODE, lambda uc, *_: uc.reg_write(arm.UC_ARM_REG_PC, uc.reg_read(arm.UC_ARM_REG_LR)), begin=self.address, end=self.address)


class AsTheyAre(ReturnsAtOnce):
    """The addresses for the graphics chip: each stays as it is."""
    address = 0x001C999C


class OnlyTheTextures(ReturnsAtOnce):
    """0x5FA448, but for the numbers that this file of the game's keeps for itself and a fourth unit's state; and what is to be done when the program ends isn't kept."""
    address = 0x00107CB0

    def attach(self, original):
        import unicorn
        from unicorn import arm_const as arm
        super().attach(original)
        for first, after in ((0x005FA458, 0x005FA468), (0x005FA46C, 0x005FA47C), (0x005FA480, 0x005FA528), (0x00425580, 0x00425590)):
            original.uc.hook_add(unicorn.UC_HOOK_CODE, lambda uc, *_, after=after: uc.reg_write(arm.UC_ARM_REG_PC, after), begin=first, end=first)
