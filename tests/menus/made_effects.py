"""Made-up effects of a widget, one maker for each kind."""
from harness.differential import Object
from menus.widgets import placement, text


def near(rng, color):
    """A color a widget may have at that moment: that one, nearly that, or another."""
    return [c + rng.choice([0, 0, 0.0005, -0.0011, rng.uniform(-1, 1)]) for c in color]


def color(rng):
    return [rng.choice([0.0, 1.0, -1.0, rng.random(), rng.random()]) for _ in range(4)]


def look(rng):
    p = placement(rng)
    return {k: p[k] for k in ("m_across", "m_down", "m_position", "m_angle", "m_size", "m_scale", "m_depth", "m_color")}


def blink(rng, widget):
    own = color(rng)
    widget.rows[0]["m_own"]["m_color"] = near(rng, own)
    return Object("BlinkEffect", m_is_new=rng.random() < 0.3, m_color=color(rng), m_period=rng.choice([-1.0, 0.0, 0.5, 0.2, 2.0]),
                  m_seconds_left=rng.choice([-1.0, 0.0, 0.03, 0.05, 1.0]), m_widgets_color=own, m_time=rng.uniform(0, 0.5), m_widget=widget)


def fade(rng, widget):
    length = rng.choice([-1.0, 0.0, 0.5, 0.05, 1.0])
    return Object("FadeEffect", m_is_new=rng.random() < 0.3, m_from=color(rng), m_to=color(rng), m_time=rng.choice([0.0, 0.03, rng.uniform(0, 1), length]),
                  m_length=length, m_widget=widget)


def move(rng, widget):
    length = rng.choice([0.0, 0.5, 0.05, 1.0])
    return Object("MoveEffect", m_widget=widget, m_from=look(rng), m_to=look(rng), m_across=rng.randrange(4), m_down=rng.randrange(4), m_curve=rng.choice([1, 2, 2, 3]),
                  m_what=rng.choice([1, 2, 8, 0x10, 0xFFFFFFFF, 0xFFFFFFFF]), m_length=length, m_time=rng.choice([0.0, 0.03, rng.uniform(0, 1), length]),
                  m_is_running=rng.random() < 0.9)


def shake(rng, widget):
    length = rng.choice([0.0, 0.5, 0.05, 1.0])
    return Object("ShakeEffect", m_curve=text(rng.choice(["", "s", "2", "q", "si"])).rows[0], m_strength=rng.choice([0.05, 0.5, 1.0]), m_length=length,
                  m_time=rng.choice([0.0, 0.03, rng.uniform(0, 1)]), m_from=[rng.uniform(-1, 1), rng.uniform(-1, 1)], m_widget=widget)


MAKERS = [blink, fade, move, shake]
