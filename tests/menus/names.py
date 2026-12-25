"""The names of properties and where the original keeps their ids, which its static constructors fill in."""
import binascii

from harness.differential import Object
from harness.memory import NO_NAME, name_place

PLACES = dict(
    Enabled=0x70823C, Visible=0x708F68, Focusable=0x708308, DragDropEnabled=0x7081DC, Autosize=0x707E98, FocusIdx=0x70830C, X=0x708FA4, LeftX=0x7087C8,
    RightX=0x708BBC, CenterX=0x707FC0, Y=0x708FB4, TopY=0x708EB4, BottomY=0x707F38, CenterY=0x707FC4, Depth=0x708184, ScaleX=0x708C58, ScaleY=0x708C5C,
    Angle=0x707DF4, ColorR=0x70808C, ColorG=0x70807C, ColorB=0x70806C, ColorA=0x70805C, SizeX=0x708D34, SizeY=0x708D38, BlinkColorR=0x707EF4,
    BlinkColorG=0x707EF0, BlinkColorB=0x707EEC, BlinkColorA=0x707EE8, Blink=0x707EE4, TimeToDisableBlink=0x708EA4, FadeColorR=0x7082AC,
    FadeColorG=0x7082A8, FadeColorB=0x7082A4, FadeColorA=0x7082A0, FadeTime=0x7082B4, StageID=0x708DC0, State=0x708DE0,
    ClickableAreaShapeID=0x707C8C, ID=0x708508, Parent=0x708A70, ScreenIdx=0x708C74, ScaledSizeX=0x708C50, ScaledSizeY=0x708C54,
    GlobalStageID=0x7083F0, GlobalScreenIdx=0x7083E4, GlobalX=0x7083F8, GlobalY=0x7083FC, GlobalEnabled=0x7083D8, GlobalVisible=0x7083F4,
    GlobalScaleX=0x7083DC, GlobalScaleY=0x7083E0, GlobalSizeX=0x7083E8, GlobalSizeY=0x7083EC, InDisplayList=0x708608, Path=0x708A74)
OTHERS = dict(x0=0x708FAC, y0=0x708FBC, x1=0x708FB0, y1=0x708FC0, BlinkFX=0x707EF8, FadeFX=0x7082B0, TransformInterpFX=0x708EC4, ShakeFX=0x708D04)
ALL = {**PLACES, **OTHERS}
EMPTY, BESIDE_EMPTY = 0x7049F8, 0x7049EC     # an empty id of the file system's, and the word it is told apart by
GLUE = f"""
namespace msr::game {{
struct TheNames {{
    static constexpr uint32_t k3dsSize = {4 * len(ALL) + 4};
    StringId m_names[{len(ALL) + 1}];   // +0x00
}};
}}
"""


def hashed(name):
    return binascii.crc32(name.encode()) ^ 0xFFFFFFFF


def names():
    return Object("TheNames", m_names=[*ALL, "Down"])


def fill(calls, _case=None):
    for name, place in ALL.items():
        calls.write(place, name_place(hashed(name)))
    calls.write(EMPTY, NO_NAME)
    calls.write(BESIDE_EMPTY, NO_NAME - 4)
