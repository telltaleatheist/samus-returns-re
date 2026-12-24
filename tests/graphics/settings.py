"""Settings that more than one file of tests begins with."""
from harness.memory import Global


def stages(rng):
    """The members of a MixStages."""
    stage = lambda: [rng.randrange(10), *(rng.randrange(14) for _ in range(3)), *(rng.randrange(16) for _ in range(3)), rng.randrange(3), rng.getrandbits(1),
                     rng.randrange(10), *(rng.randrange(8) for _ in range(3)), *(rng.randrange(16) for _ in range(3)), rng.randrange(3), rng.getrandbits(1),
                     *(rng.randrange(256) for _ in range(4))]
    return dict(m_stages=[v for _ in range(6) for v in stage()], m_buffer_start=[rng.randrange(256) for _ in range(4)])


def mixing(rng, **more):
    some = lambda n: [rng.randrange(256) for _ in range(n)]
    return Global("g_color_mixing", **{**dict(m_all=stages(rng), m_colors=some(24), m_told_colors=some(24),
                  m_choices=[v for _ in range(6) for v in (rng.randrange(6), rng.getrandbits(1))], m_colors_changed=rng.getrandbits(1), m_stages_changed=rng.getrandbits(1),
                  m_buffer_changed=rng.getrandbits(1)), **more})
