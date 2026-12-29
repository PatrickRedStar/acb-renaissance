"""The camera is never the mirrored one of the river. Repairs camRead in wet.h.

At a river the game first draws the mirrored view: the same eye, the camera under the water. It was told apart by the depth of
the eye, with 10 cm to spare. A camera near the water that looks almost level is less than that from its mirror image, so the
whole frame was computed with the mirrored camera: the banks left the water, and every line on it, the hood and the shoulders
climbed up the picture as a ladder of copies. A mirror turns the axes inside out, so the sign of the determinant tells for sure."""
OLD='    { float q = o[8]*e[0] + o[9]*e[1] + o[10]*e[2] + o[11]; if (!(q*q < .01f)) {'
NEW='''    if (o[0]*(o[5]*o[10] - o[6]*o[9]) - o[1]*(o[4]*o[10] - o[6]*o[8]) + o[2]*(o[4]*o[9] - o[5]*o[8]) > 0) return 0;      /* зеркальный вид: оси вывернуты, определитель другого знака */
'''+OLD


def apply(g):
    f=g/'wet.h'; s=f.read_text()
    if s.count(OLD)!=1: raise ValueError('Unknown integration point: '+OLD[:50])
    f.write_text(s.replace(OLD,NEW))
