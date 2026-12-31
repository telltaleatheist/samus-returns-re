"""What an amiibo opens in the main menu's gallery, ours (src/game/menus/main_menu_gallery_extras.cpp) against the original's: the pictures of Metroid II (state 31: 0x4C779C, 0x4C5374, 0x4C93E8, 0x4DC45C, 0x4CAFC4), the
concept art (32: 0x4C1BC4, 0x4BFEEC, 0x4C4EA0, 0x4D4D48, 0x4C7640) and the music (33: 0x4AC328, 0x4A9400, 0x4AD18C, 0x4C7BF0, 0x4AEC7C). Each from the gallery's menu and back, all of its pictures or pieces and around both
ends, what is pressed at any moment of a change, and what goes into the file. The sounds and pieces that are asked for are compared, none is played. Run by the test ledger (docs/testing.md)."""
import menu_scripts as ms

GALLERY, METROID_2, CONCEPT_ART, MUSIC = 26, 31, 32, 33
LEFT, RIGHT, BACK, ACCEPT, UP, DOWN, ARROW_LEFT, ARROW_RIGHT = 0x4CBF08, 0x4D17EC, 0x4E4028, 0x4AC7A0, 0x4C7E40, 0x4CB684, 0x4CBF0C, 0x4D17F0


def show():
    yield ("gallery",)
    yield ("look",)


def run(count, each=1):
    for _ in range(0, count, each):
        yield "steps", each, 0.0625, 0
        yield from show()


def whole():
    yield ("tree_changes",)
    yield "sheets", "metroidgallery", "artgallery"
    yield ("parts",)


def enter(state, seen, at_once=0):
    yield from ms.file_with_images("111", seen)
    yield "screen", GALLERY, 11, GALLERY, 0, 0, 0, 0, 0.0, 2, 0.1, 0, *ms.AT_REST
    yield "go", state, 1, at_once
    yield from run(12)
    yield ("profile_shown",)


def commands():
    yield from (*ms.scripts_of_the_dump(), ("root_off",), ("enter", "", 0))
    yield "plain", 14, GALLERY, METROID_2, CONCEPT_ART, MUSIC
    yield ("begin",)
    yield "steps", ms.TITLE_STEPS, 0.0625, 0
    yield "go", 13, 1, 0
    yield "steps", 20, 0.0625, 0
    for state, count in (METROID_2, 37), (CONCEPT_ART, 35), (MUSIC, 21):
        yield from enter(state, "000")
        yield from whole()
        for function in LEFT, RIGHT, UP, DOWN, ACCEPT, ARROW_RIGHT, ARROW_LEFT:
            yield "press", function
            yield from run(12)
        yield from whole()
        for _ in range(count):                         # all of them, and on to the first
            yield "press", RIGHT
            yield "steps", 9, 0.0625, 0
            yield from show()
            yield "sheets", "metroidgallery", "artgallery"
        for wait in range(1, 12):                      # and again on the way, twice
            yield "press", LEFT if wait % 2 else RIGHT
            yield from run(wait)
            yield "press", LEFT if wait % 3 else RIGHT
            yield "press", LEFT
            yield from run(18)
        for wait in range(1, 12, 2):                   # B on the way is kept
            yield "press", RIGHT if wait % 4 == 1 else LEFT
            yield from run(wait)
            yield "press", BACK
            yield from run(20)
            yield "go", GALLERY, 0, 1
            yield "sheets", "metroidgallery", "artgallery"
            yield "go", state, 1, 1
            yield from run(3)
        yield "press", RIGHT
        yield from run(12)
        yield "press", BACK
        yield from run(12)
        yield ("profile_shown",)
        yield from whole()
        yield from enter(state, "111", 1)              # seen already: nothing is written
        yield "go", GALLERY, 0, 1
        yield from whole()


if __name__ == "__main__":
    ms.compare(commands(), True)
