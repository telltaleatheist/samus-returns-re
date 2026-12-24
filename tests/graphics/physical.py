"""The 3DS's addresses for its graphics chip (0x1C999C), answered with the address as it is."""
from harness.additions import Addition


class AsTheyAre(Addition):
    def attach(self, original):
        import unicorn
        from unicorn import arm_const as arm
        original.uc.hook_add(unicorn.UC_HOOK_CODE, lambda uc, *_: uc.reg_write(arm.UC_ARM_REG_PC, uc.reg_read(arm.UC_ARM_REG_LR)), begin=0x001C999C, end=0x001C999C)
