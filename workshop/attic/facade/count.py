"""count.py CLONE: windows, leaves, boxes on the meshes of run/h.in (made by layers.py)."""
import subprocess,sys
from pathlib import Path
Q=Path(__file__).parent; C=sys.argv[1]
subprocess.run(['clang','-O2','-Wno-everything','-I'+C,str(Q/'count.c'),'-lm','-o',str(Q/'run/count')],check=True)
subprocess.run([str(Q/'run/count'),str(Q/'run/h.in')],check=True)
