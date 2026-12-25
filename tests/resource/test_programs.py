"""The resource manager."""
from harness.program import program

program("resources", target="resource_test")
program("resource_requests", target="device_requests_probe", script="tests/resource/resource_requests.py",
        files=["tests/harness/original.py", "tests/file/device_requests.py", "tools/packs.py"], needs=["MSR_CODE_BIN"])
program("graphics_resources", target="graphics_resource_test")
program("graphics_requests", target="device_requests_probe", script="tests/resource/graphics_requests.py",
        files=["tests/harness/original.py", "tests/file/device_requests.py", "tests/resource/resource_requests.py", "tools/packs.py"],
        needs=["MSR_CODE_BIN"])
program("model_files", target="model_files_probe", script="tests/resource/model_files.py", files=["tests/harness/original.py"], needs=["MSR_CODE_BIN"])
program("model_files_real", target="model_files_probe", script="tests/resource/model_files.py", arguments=["real"],
        files=["tests/harness/original.py", "tools/packs.py"], needs=["MSR_CODE_BIN", "MSR_DUMP"])
