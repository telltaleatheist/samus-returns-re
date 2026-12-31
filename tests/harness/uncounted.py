"""Unicorn without a count of instructions: to count them it stops at each, and the original takes many times as long.

So an original that never returns ends at the ledger's limit, and not after so many instructions. Unicorn also keeps what it made of the code it has
run, in which a hook that comes later isn't heard; so what it has where a new hook goes is dropped."""


def without_count(uc):
    begin, add = uc.emu_start, uc.hook_add

    def hook_and_drop(kind, heard, data=None, begin=1, end=0, *more):
        hook = add(kind, heard, data, begin, end, *more)
        uc.ctl_flush_tb() if begin > end else uc.ctl_remove_cache(begin & ~3, (end & ~3) + 4)
        return hook
    uc.emu_start, uc.hook_add = lambda first, last, **_: begin(first, last), hook_and_drop
    uc.ctl_flush_tb()
