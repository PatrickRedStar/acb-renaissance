"""Быстрая проверка strands.py на трёх картах: python3 ai_textures/three.py"""
import numpy as np, sys
from multiprocessing import Pool
import strands as t, ndlite as nd
if __name__ == "__main__":
    H, C = t.names()
    with Pool(4) as P:
        pr = nd.gaussian_filter(np.mean(P.map(t.mask0, H), 0)*t.zone(256), 2)
        print(P.map(t.make, [(0x0a455559, pr), (0xec6ba7f2, pr if 0xec6ba7f2 in H else None), (0x6eecc40c, None)], 1))
