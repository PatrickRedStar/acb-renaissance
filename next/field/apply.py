"""Grass on the dry fields (SPN_Yellowfield_01a). The grass stopped at their edge, and a field looked like a bald carpet in the middle of a meadow."""
OLD,NEW='0xb52b6b96 }; enum { NG = 12 };','0xb52b6b96, 0x4ed71250 }; enum { NG = 13 };'


def apply(g):
    s=(g/'blades.c').read_text()
    if s.count(OLD)!=1: raise ValueError('Unknown list of grass')
    (g/'blades.c').write_text(s.replace(OLD,NEW))
