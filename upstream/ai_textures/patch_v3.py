"""Собирает один архив: patch_v3.py имя.forge. Читает оригинал из бэкапа."""
import sys, os, pickle; sys.path.insert(0, "ai_textures"); os.environ["AC"] = "acb"; os.nice(10)
import build_acb as B, build_v3 as V
B.newres = V.newres; new = pickle.load(open(V.W + "/new.pkl", "rb"))
B.patch("backup_brotherhood/" + sys.argv[1], V.W + "/forge/" + sys.argv[1], new)
