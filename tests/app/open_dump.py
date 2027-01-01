#!/usr/bin/env python3
"""The program run on made-up dumps and settings files: what it refuses, what it says, what it remembers.

Run by the test ledger (docs/testing.md), which sets MSR_PROGRAM. RealDump reads your own dump, named by MSR_DUMP."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

import made_up_dump

PROGRAM = os.path.abspath(os.environ["MSR_PROGRAM"])
TITLE, PRODUCT, CODE_SIZE = 0x00040000001BB200, b"CTR-P-A9AE", 6754304


class Program(unittest.TestCase):
    def setUp(self):
        scratch = tempfile.TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        self.scratch = Path(scratch.name)
        self.folder = self.scratch / "player é"   # a user name outside ASCII
        self.settings = self.folder / "settings.toml"

    def run_program(self, *args, write_dir=True):
        env = dict(os.environ, MSR_NO_USER_FOLDERS="1", SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy")
        env.pop("MSR_WRITE_DIR", None)
        where = ["--write-dir", str(self.folder)] if write_dir else []
        done = subprocess.run([PROGRAM, *where, *map(str, args)], env=env, capture_output=True, timeout=60)
        return done.returncode, done.stdout.decode("utf-8"), done.stderr.decode("utf-8")

    def made_up(self, *args, **kwargs):
        path = self.scratch / "made up ü.3ds"
        path.write_bytes(made_up_dump.make(*args, **kwargs))
        return path

    def refused(self, dump, *words):
        code, out, err = self.run_program("--dump", dump)
        self.assertEqual((code, out), (1, ""), err)
        for word in (str(dump), *words):
            self.assertIn(word, err)
        self.assertIn("dump = ''", self.settings.read_text("utf-8"))   # a refused dump is not remembered

    def write_settings(self, text):
        self.folder.mkdir()
        self.settings.write_bytes(text.encode("utf-8"))


class MadeUpDumps(Program):
    def test_another_game(self):
        self.refused(self.made_up(b"not a game", 0x0004000000FF1200, b"CTR-P-TESP"),
                     "different game", "CTR-P-TESP", "Europe", "0004000000FF1200", "00040000001BB200")

    def test_a_product_code_is_never_printed_raw(self):
        self.refused(self.made_up(b"not a game", 0x0004000000FF1200, b"CTR\x1b[2JX"), "CTR?[2JX")

    def test_right_title_wrong_size(self):
        self.refused(self.made_up(b"not the code", TITLE, PRODUCT), "isn't the original version 0")

    def test_right_title_and_size_wrong_bytes(self):
        self.refused(self.made_up(bytes(CODE_SIZE), TITLE, PRODUCT), "isn't the original version 0")

    def test_no_code(self):
        self.refused(self.made_up(None, TITLE, PRODUCT), "game's code can't be read")

    def test_encrypted(self):
        self.refused(self.made_up(b"not a game", TITLE, PRODUCT, encrypted=True), "This dump is still encrypted, or damaged: ")

    def test_not_a_dump(self):
        path = self.scratch / "notes.txt"
        path.write_text("hello " * 200)
        self.refused(path, "isn't a 3DS game", "The reader says: ")

    def test_missing_file(self):
        self.refused(self.scratch / "gone.3ds", "can't be read")

    def test_no_dump_chosen(self):
        code, _, err = self.run_program("--check")
        self.assertEqual(code, 1)
        self.assertIn("I need your own copy", err)
        self.assertNotIn("graphics card", err)

    def test_without_an_option_it_wants_a_window(self):
        """Which SDL's driver without a screen can't give, so it ends there."""
        for args in ((), ("--window",), ("--window", "--dump", self.scratch / "gone.3ds")):
            code, _, err = self.run_program(*args)
            self.assertEqual(code, 1)
            self.assertIn("gone.3ds" if "--dump" in args else "I need your own copy", err)
            self.assertIn("I can't draw on this computer's graphics card", err)
        code, _, err = self.run_program("--window", "--frames", "5")   # a run that ends by itself doesn't wait for a player
        self.assertEqual(code, 1)
        self.assertNotIn("graphics card", err)

    def test_arguments(self):
        for args, word in ((["--dunp", "x"], '"--dunp"'), (["--dump"], "--dump needs"), (["--frames", "0"], '"0"'), (["--frames", "9x"], '"9x"'),
                           (["--picture", "a.png"], "--picture needs --frames"), (["--press", "8:a"], "--press needs --frames"),
                           (["--press", "8:a", "--frames", "9", "--window"], "no --window"), (["--frames", "9", "--press", "8:a,0:b"], '"0:b"'),
                           (["--frames", "9", "--press", "8:q"], '"8:q"'), (["--frames", "9", "--press", "8:touch=320x9"], '"8:touch=320x9"')):
            code, _, err = self.run_program(*args)
            self.assertEqual(code, 2)
            self.assertIn(word, err)
            self.assertIn("Usage:", err)
        code, out, _ = self.run_program("--help")
        self.assertEqual(code, 0)
        self.assertIn("Usage:", out)
        self.assertFalse(self.folder.exists())

    def test_user_folder_is_refused_in_tests(self):
        code, _, err = self.run_program(write_dir=False)
        self.assertEqual(code, 1)
        self.assertIn("MSR_NO_USER_FOLDERS", err)

    def test_settings_mistakes_are_named_and_skipped(self):
        self.write_settings('\ufeff[game]\nspeed = 2\nwhat\ndump = "C:\\Games\\a.3ds"\ndump = \'b\'\n[video]\nsize = 1\n')
        _, _, err = self.run_program("--check")
        for words in ("line 2: there is no setting called game.speed", "line 3: not understood", "line 4: game.dump needs text",
                      "line 5: game.dump is set twice", "line 7: there is no setting called video.size", "I need your own copy"):
            self.assertIn(words, err)

    def test_the_remembered_dump_is_used(self):
        for text in ("dump = 'C:\\new\\{gone}.3ds'  # mine", 'dump = "C:\\\\new\\\\{gone}.3ds"'):
            with self.subTest(text):
                if not self.folder.exists():
                    self.write_settings("")
                self.settings.write_text("[game]\r\n" + text + "\r\n", "utf-8", newline="")
                code, _, err = self.run_program("--check")
                self.assertEqual(code, 1)
                self.assertIn("C:\\new\\{gone}.3ds", err)
                self.assertNotIn("settings.toml", err)


class RealDump(Program):
    def test_the_games_files_open_by_name(self):
        def opened(name):
            code, out, err = self.run_program("--dump", os.environ["MSR_DUMP"], "--file", name)
            return code, out.splitlines()[-1], err
        code, out, err = opened("system/files.toc")
        self.assertEqual((code, err), (0, ""))
        self.assertRegex(out, r"^Opened system/files.toc: \d+ bytes$")
        self.assertEqual(opened("rom:system/files.toc")[1].split(": ")[-1], out.split(": ")[-1])
        for name in ("no/such/file", "nowhere:system/files.toc"):
            code, out, err = opened(name)
            self.assertEqual(code, 1)
            self.assertIn("Packs loaded: 2", out)
            self.assertIn("no file called " + name, err)

    def test_the_real_dump_is_remembered(self):
        first = "# my notes\r\n[other]\r\ndump = 'theirs'\r\n[game]\r\n  dump = 'old'  # mine\r\n"
        self.write_settings(first)
        dump = self.scratch / "Sam's \"copy\".3ds"
        dump.symlink_to(os.path.abspath(os.environ["MSR_DUMP"]))
        code, out, err = self.run_program("--dump", dump)
        self.assertEqual(code, 0, err)
        self.assertIn("its code is right: " + str(dump), out)
        kept = str(dump).replace('"', '\\"')
        self.assertEqual(self.settings.read_bytes().decode("utf-8"), first.replace("'old'", f'"{kept}"'))
        code, out, err = self.run_program("--check")
        self.assertEqual(code, 0, err)
        self.assertNotIn("from now on", out)

    def test_the_real_dump_is_remembered_in_a_new_or_bare_file(self):
        for text in (None, "[game]\n", "# nothing here\n"):
            with self.subTest(text):
                if text is not None:
                    self.settings.write_text(text, "utf-8")
                code, out, err = self.run_program("--dump", os.environ["MSR_DUMP"])
                self.assertEqual((code, err), (0, ""))
                self.assertIn("from now on", out)
                self.assertEqual(self.settings.read_text("utf-8").count("[game]"), 1)
                code, out, err = self.run_program("--check")
                self.assertEqual((code, err), (0, ""))

    def test_the_loop_runs_and_ends(self):
        code, out, err = self.run_program("--dump", os.environ["MSR_DUMP"], "--frames", "45")
        self.assertEqual(code, 0, err)
        self.assertIn("ran 45 times: 1.500 seconds of game time", out)
        self.only_what_the_title_lacks(err)   # the start-up scripts load, run and find every other function they call

    def only_what_the_title_lacks(self, err):
        """Neither the menu nor the scripts ask for anything that isn't there."""
        asked = [line.split(" asked for ")[1].split(" ")[0] for line in err.splitlines() if " asked for " in line]
        self.assertEqual(asked, [], err)
        self.assertNotIn("The main menu needs", err)
        self.assertNotIn("stopped with an error", err)

    def test_a_made_up_button_reaches_the_main_menu(self):
        for press, state in (("40:a,70:a", 14),                                                      # A on an empty file
                             ("40:a,55:touch=160x120,65:touch=160x120,95:b", 13),          # to the new file's screen, and back
                             ("40:a,70:down,90:b", 12),                                    # to the files, another one, and back
                             ("20:b,40:a,70:touch=160x120,90:touch=20x225", 12)):          # and by touch
            code, out, err = self.run_program("--dump", os.environ["MSR_DUMP"], "--frames", "120", "--press", press)
            self.assertEqual(code, 0, err)
            self.assertIn(f"in state {state}", out)
            self.assertNotIn("The main menu needs", err)
            self.assertNotIn("A sound was asked for that isn't loaded", err)
        code, out, err = self.run_program("--dump", os.environ["MSR_DUMP"], "--frames", "60", "--press", "40:b,45:up,50:touch=160x120")
        self.assertEqual(code, 0, err)
        self.only_what_the_title_lacks(err)   # the title has nothing for these

    def test_a_new_game_is_begun_and_its_story_read_to_the_end(self):
        """Play on an empty file, then A twice for each of the ten pages: the last leads into the first level, where there is no menu."""
        pages = [at for page in range(10) for at in (175 + 45 * page, 185 + 45 * page)]
        for frames, presses, state in (570, pages[:-2], "in state 35"), (640, pages, ""):
            press = ",".join(f"{at}:a" for at in (40, 70, 110, *presses))
            code, out, err = self.run_program("--dump", os.environ["MSR_DUMP"], "--frames", str(frames), "--press", press)
            self.assertEqual(code, 0, err)
            self.assertIn(state or "The game's loop ran", out)
            self.assertEqual("in state" in out, bool(state), out)


class RealDrawing(Program):
    def test_a_picture_is_saved_and_nothing_is_left_out(self):
        picture = self.scratch / "picture.png"
        code, out, err = self.run_program("--dump", os.environ["MSR_DUMP"], "--frames", "5", "--picture", picture)
        self.assertEqual(code, 0, err)
        self.assertRegex(out, r"Pieces of the picture drawn: \d+\. Left out: 0\.")
        self.assertNotIn("Not drawn yet", err)
        head = picture.read_bytes()[:24]
        self.assertEqual((head[:4], int.from_bytes(head[16:20], "big"), int.from_bytes(head[20:24], "big")), (b"\x89PNG", 426, 240))   # one view, the wider one


if __name__ == "__main__":
    unittest.main()
