"""The lights, for commands.py: what the original's registers say, unpacked, and the same from what ours tells.

Both start from nothing told, and only what differs from that is compared. Numbers in the chip's own formats become floats here, so ours
must have cut them off in the same places."""
import struct

SLOTS = {"first": 0, "second": 1, "fresnel": 3}            # where a table's uses are in 0x1D0 to 0x1D2, and its number
AT_HAND = [{"first"}, {"fresnel"}, {"first", "second"}, set(SLOTS), {"first", "second"}, {"first", "fresnel"}, set(SLOTS), set(SLOTS)]   # by the setup, as libctru lists them
SPOT, FALLOFF = 8, 16                                      # and the first light's own tables


def is_light(register):
    return register == 0x8F or 0x140 <= register < 0x1C5 or register == 0x1C6 or 0x1D0 <= register <= 0x1D9


def chip_float(bits, exponent, fraction):
    """A float's bits from one with fewer."""
    sign, bits = bits >> exponent + fraction & 1, bits & (1 << exponent + fraction) - 1
    if bits == 0:
        return sign << 31
    value = (1 + (bits & (1 << fraction) - 1) / 2 ** fraction) * 2.0 ** ((bits >> fraction) - (2 ** (exponent - 1) - 1))
    return struct.unpack("<I", struct.pack("<f", -value if sign else value))[0]


def in_2048ths(bits):
    bits &= 0x1FFF
    return struct.unpack("<I", struct.pack("<f", (bits - 0x2000 if bits & 0x1000 else bits) / 2048))[0]


def color(word):
    return [word >> at & 0xFF for at in (20, 10, 0)]


def steps(words):
    """(value, step) of a table's 256 words."""
    assert len(words) == 256 and not any(word >> 24 for word in words)
    return [[word & 0xFFF, -(word >> 12 & 0x7FF) if word >> 23 else word >> 12 & 0x7FF] for word in words]


def words_of(rows):
    """The commands the original keeps of such a table: 0x408 bytes."""
    words = [value | abs(step) << 12 | (step < 0) << 23 for value, step in rows]
    return struct.pack("<258I", words[0], 0x0FFF01C8, *words[1:], 0)


NOTHING = {"count": 0, "overall": [0, 0, 0], "fresnel for": [0, 0], **{f"{name} on": 0 for name in SLOTS}, **{f"{name} use": [0, 0, 0] for name in SLOTS},
           **{name: [[0, 0]] * 256 for name in (*SLOTS, "spot", "falloff")}}
NO_LIGHT = {"diffuse": [0, 0, 0], "first": [0, 0, 0], "second": [0, 0, 0], "place": [0, 0, 0], "spot direction": [0, 0, 0], "point": 0, "weakens": [0, 0], "offset": 0, "scale": 0,
            "falls off": 0, "spot": 0, "shadow": 0}


def _told(values, lights):
    out = {f"light {k}": v for k, v in values.items() if v != NOTHING.get(k)}
    return out | {f"light {i} {k}": v for i, light in lights.items() for k, v in light.items() if v != NO_LIGHT[k]}


def from_registers(registers, tables):
    """registers: {register: value}. tables: {number: its words}."""
    get, out, lights = registers.get, {}, {i: {} for i in range(8)}
    for i, light in lights.items():
        base = 0x140 + i * 0x10
        for at, name in enumerate(("first", "second", "diffuse")):
            if base + at in registers:
                light[name] = color(registers[base + at])
        assert get(base + 3, 0) == 0, "a light on everything"
        if base + 4 in registers:
            place, z, spot, spot_z = (registers[base + at] for at in range(4, 8))
            flags = registers[base + 9]
            assert registers[base + 8] == 0 and flags & ~0xD == 0
            light |= {"place": [chip_float(v, 5, 10) for v in (place & 0xFFFF, place >> 16, z)], "spot direction": [in_2048ths(v) for v in (spot, spot >> 16, spot_z)],
                      "point": 1 - (flags & 1), "weakens": [flags >> 2 & 1, flags >> 3 & 1],
                      "offset": chip_float(registers[base + 10], 7, 12), "scale": chip_float(registers[base + 11], 7, 12)}
    if 0x1C0 in registers:
        out["overall"] = color(registers[0x1C0])
    if 0x1C3 in registers:
        on = registers[0x8F]
        assert registers[0x1C6] == 1 - on
        count = out["count"] = registers[0x1C2] + 1 if on else 0
        if count:
            out["order"] = [registers[0x1D9] >> 4 * i & 7 for i in range(count)]
        config, off = registers[0x1C3], registers[0x1C4]
        assert config & ~0xFC == 0x80000400 and off & 0x700000 == 0x700000
        out["fresnel for"] = [config >> 2 & 1, config >> 3 & 1]
        out |= {f"{name} on": int(not off >> 16 + slot & 1 and name in AT_HAND[config >> 4 & 7]) for name, slot in SLOTS.items()}
        for i, light in lights.items():
            light |= {"shadow": 1 - (off >> i & 1), "spot": 1 - (off >> 8 + i & 1), "falls off": 1 - (off >> 24 + i & 1)}
    if 0x1D0 in registers:
        out |= {f"{name} use": [registers[0x1D1] >> slot * 4 & 7, registers[0x1D0] >> slot * 4 + 1 & 1, registers[0x1D2] >> slot * 4 & 7] for name, slot in SLOTS.items()}
    names = {slot: name for name, slot in SLOTS.items()}
    for number, words in tables.items():
        if not words:               # a test that gave no table: all zeros, which tell nothing
            continue
        name = names.get(number, "falloff" if number >= FALLOFF else "spot")
        assert out.setdefault(name, steps(words)) == steps(words), "a light with a table of its own"
    return _told(out, lights)


def from_told(told):
    out = {"count": told["count"], "order": told["order"][:told["count"]], "overall": told["overall"], "fresnel for": told["fresnel_alpha"], "spot": told["spot"], "falloff": told["falloff"]}
    for name in SLOTS:
        table = told[name]
        out |= {name: table["steps"], f"{name} on": table["use"][0], f"{name} use": [table["use"][2], table["use"][1], table["use"][3]]}
    if not told["count"]:
        out.pop("order")
    assert not told["bumps"]
    lights = {i: {"diffuse": v["diffuse"], "first": v["first"], "second": v["second"], "place": v["place"], "spot direction": v["spot_direction"], "point": v["flags"][0],
                  "falls off": v["flags"][1], "spot": v["flags"][2], "shadow": v["flags"][3], "weakens": v["flags"][4:], "offset": v["falloff"][0], "scale": v["falloff"][1]}
              for i, v in enumerate(told["lights"])}
    return _told(out, lights)
