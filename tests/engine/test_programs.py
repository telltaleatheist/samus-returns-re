"""The main loop's tests that are programs of their own."""
from harness.program import program

program("step_pacer", target="step_pacer_test")
program("saved_boards", target="saved_boards_test")
program("saves", target="saves_test")
program("gift_order", target="gift_order_test")
program("loop_order", target="loop_order_probe", script="tests/engine/loop_order.py", files=["tests/harness/original.py"], needs=["MSR_CODE_BIN"],
        x86_64="tests/engine/loop_order_both.py")
