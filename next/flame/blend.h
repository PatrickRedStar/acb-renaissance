/* How the game mixes a flame: 0 by alpha, 1 added, 2 added by alpha. -1 means the flame shader has no form for it, so the game draws that flame itself.
   Its rare soft mode ignores alpha, and the empty part of every particle came out as an orange square (torch at Leonardo's blueprints, burning masts). */
static int flameBlend(unsigned long on, unsigned long op, unsigned long src, unsigned long dst) {
    if (!on) return 0;
    if (op != 1) return -1;                      /* D3DBLENDOP_ADD */
    if (dst == 2) return src == 2 ? 1 : src == 5 ? 2 : -1;      /* ONE; ONE, SRCALPHA */
    return src == 5 && dst == 6 ? 0 : -1;        /* SRCALPHA, INVSRCALPHA */
}
