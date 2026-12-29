"""Grass on the dry fields (SPN_Yellowfield_01a). The grass stopped at their edge, and a field looked like a bald carpet in the middle of a meadow.
A blade takes the mean colour of the ground and darkens to its root: right for a green meadow, too brown for straw. So straw is half as bright again, blended by the share of the field in the ground."""
KEY='0x4ed71250'
EDITS=[('0xb52b6b96 }; enum { NG = 12 };','0xb52b6b96, '+KEY+' }; enum { NG = 13 }; static int straw;      /* 1, 2: сухое поле в слоте 2, 3 */'),
       ('t.c = mul(o.c, br*(f < .1f','t.c = mul(o.c, br*(1 + .5f*((straw & 1 ? 1 - (o.n >> 24)/255.f : 0) + (straw & 2 ? (o.n >> 24)/255.f : 0)))*(f < .1f'),
       ('    if (!r && !ab_ && gr) grassy(d,','    straw = (gr & 4 && wk_[2] == '+KEY+') | (gr & 8 && wk_[3] == '+KEY+') << 1; if (!r && !ab_ && gr) grassy(d,')]


def apply(g):
    s=(g/'blades.c').read_text()
    for a,b in EDITS:
        if s.count(a)!=1: raise ValueError('Unknown integration point: '+a)
        s=s.replace(a,b)
    (g/'blades.c').write_text(s)
