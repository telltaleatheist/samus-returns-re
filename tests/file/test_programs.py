"""The file devices and the storage under them."""
from harness.program import program

program("file_devices", target="file_devices_test")
program("device_requests", target="device_requests_probe", script="tests/file/device_requests.py",
        files=["tests/harness/original.py", "tools/packs.py"], needs=["MSR_CODE_BIN"])
