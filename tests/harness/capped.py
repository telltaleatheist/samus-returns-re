"""A process and everything it starts, under a memory cap and a time limit. macOS and Linux.

Adapted from run_capped.py of the MechCommander rebuild (MIT, the same author). macOS doesn't enforce `ulimit -v`, so the
family's resident memory is read with ps, four times a second. The family is the process's group, every descendant (one
that starts a session of its own too), and whatever was once seen in it and is still the same process."""
import os
import signal
import subprocess
import threading
import time


class Capped:
    def __init__(self, command, mem_gb, secs, **popen):
        """`secs` is how long it may go without a call to still_going()."""
        self.mem_gb, self.secs = mem_gb, secs
        self.why = None       # why it was killed
        self.peak_gb = 0
        self._seen = {}       # pid: start time
        self._last = time.monotonic()
        self.process = subprocess.Popen(command, start_new_session=True, **popen)
        self._watcher = threading.Thread(target=self._watch, daemon=True)
        self._watcher.start()

    def still_going(self):
        self._last = time.monotonic()

    def _family(self):
        """{pid: resident KB} of the family now."""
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
        return {pid: rows[pid][2] for pid in family}

    def _watch(self):
        while self.process.poll() is None:
            gb = sum(self._family().values()) / 1048576
            self.peak_gb = max(self.peak_gb, gb)
            if gb > self.mem_gb:
                self.why = f"killed: {gb:.2f} GB of memory, over the {self.mem_gb:g} GB cap"
            elif time.monotonic() - self._last > self.secs:
                self.why = f"killed: over the {self.secs:g} s limit"
            if self.why:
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
