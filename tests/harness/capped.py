"""A process and everything it starts, under a memory cap and a time limit. macOS and Linux.

    python3 tests/harness/capped.py [--mem-gb 2] [--secs 600] -- program arguments...

runs one by hand, a probe that saves pictures for example. It exits as the program does, with 125 when it was killed over
the cap and 124 over the time, and says on stderr how much memory it took at most.

Adapted from run_capped.py of the MechCommander and A Link Between Worlds rebuilds (MIT, the same author). macOS doesn't
enforce `ulimit -v`, so the family's memory is read four times a second: a process counts by its resident size (ps) or, on
macOS, by its footprint when that is more. What it holds on the graphics card, and what was compressed or swapped out, is in the footprint alone. The family is the process's group, every descendant (one
that starts a session of its own too), and whatever was once seen in it and is still the same process."""
import argparse
import ctypes
import os
from pathlib import Path
import signal
import subprocess
import sys
import threading
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from harness import crash_ends  # noqa: E402


class _Usage(ctypes.Structure):   # rusage_info_v0, <sys/resource.h>
    _fields_ = [("uuid", ctypes.c_uint8 * 16)] + [(name, ctypes.c_uint64) for name in (
        "user", "system", "idle_wakeups", "interrupt_wakeups", "pageins", "wired", "resident", "footprint", "start", "exit")]


def _footprint_reader():
    """macOS: a process's footprint in KB, by its pid; 0 when it can't be asked. Elsewhere always 0."""
    if sys.platform != "darwin":
        return lambda pid: 0
    ask = ctypes.CDLL("/usr/lib/libproc.dylib").proc_pid_rusage

    def read(pid):
        usage = _Usage()
        return usage.footprint // 1024 if ask(pid, 0, ctypes.byref(usage)) == 0 else 0
    return read


footprint_kb = _footprint_reader()


class Capped:
    def __init__(self, command, mem_gb, secs, env=None, **popen):
        """`secs` is how long it may go without a call to still_going()."""
        self.mem_gb, self.secs = mem_gb, secs
        self.why = None       # why it was killed
        self.peak_gb = 0
        self._seen = {}       # pid: start time
        self._last = time.monotonic()
        self.process = subprocess.Popen(command, start_new_session=True, env=crash_ends.environment(env), **popen)
        self._watcher = threading.Thread(target=self._watch, daemon=True)
        self._watcher.start()

    def still_going(self):
        self._last = time.monotonic()

    def _family(self):
        """{pid: KB} of the family now."""
        out = subprocess.run(["ps", "-axo", "pid=,ppid=,pgid=,rss=,lstart="], capture_output=True, text=True,
                             env=dict(os.environ, LC_ALL="C")).stdout
        rows = [line.split(None, 4) for line in out.splitlines()]
        rows = {int(r[0]): (int(r[1]), int(r[2]), int(r[3]), r[4]) for r in rows if len(r) == 5}
        family = {pid for pid, (_, group, _, start) in rows.items()
                  if pid == self.process.pid or group == self.process.pid or self._seen.get(pid) == start}
        grown = True
        while grown:
            children = {pid for pid, row in rows.items() if row[0] in family} - family
            family |= children
            grown = bool(children)
        self._seen.update({pid: rows[pid][3] for pid in family})
        return {pid: max(rows[pid][2], footprint_kb(pid)) for pid in family}

    def _at_work(self, family):
        """What the family is doing, for the reason why it is killed: whether it was building or a program stood still shows in whose processor time went by."""
        out = subprocess.run(["ps", "-axww", "-o", "pid=,state=,time=,command="], capture_output=True, text=True, errors="replace", env=dict(os.environ, LC_ALL="C")).stdout
        found = []
        for pid, state, spent, command in (line.split(None, 3) for line in out.splitlines() if len(line.split(None, 3)) == 4):
            if int(pid) in family:
                words = command.split()
                script = next((w for w in words[1:] if w.endswith(".py")), None)
                found.append((family[int(pid)], f"{os.path.basename(script or words[0])} ({state} {spent}, {family[int(pid)] / 1048576:.2f} GB)"))
        found.sort(reverse=True)
        return "; at work were " + ", ".join(text for _, text in found[:6]) if found else ""

    def _watch(self):
        while self.process.poll() is None:
            family = self._family()
            gb = sum(family.values()) / 1048576
            self.peak_gb = max(self.peak_gb, gb)
            if gb > self.mem_gb:
                self.why = f"killed: {gb:.2f} GB of memory, over the {self.mem_gb:g} GB cap"
            elif time.monotonic() - self._last > self.secs:
                self.why = f"killed: over the {self.secs:g} s limit"
            if self.why:
                self.why += self._at_work(family)
                self.kill()
                return
            time.sleep(0.25)

    def kill(self):
        """Ends the family, what it left behind included."""
        for _ in range(5):   # one may be starting another
            family = self._family()
            if not family:
                return
            for pid in family:
                try:
                    os.kill(pid, signal.SIGKILL)
                except (ProcessLookupError, PermissionError):
                    pass
            self.process.poll()
            time.sleep(0.05)

    def wait(self):
        code = self.process.wait()
        self._watcher.join()
        self.kill()
        return code


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--mem-gb", type=float, default=2)
    parser.add_argument("--secs", type=float, default=600)
    parser.add_argument("command", nargs="+")
    args = parser.parse_args()

    def stop(number, frame):
        raise KeyboardInterrupt
    for number in (signal.SIGTERM, signal.SIGHUP):
        signal.signal(number, stop)
    running = Capped(args.command, args.mem_gb, args.secs)
    try:
        code = running.wait()
    except KeyboardInterrupt:
        running.kill()
        return 130
    print(f"capped: {running.why or f'exit code {code}'}, {running.peak_gb:.2f} GB at most", file=sys.stderr)
    if running.why:
        return 125 if running.peak_gb > running.mem_gb else 124
    return code if code >= 0 else 128 - code


if __name__ == "__main__":
    sys.exit(main())
