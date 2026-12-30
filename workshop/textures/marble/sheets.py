"""fan.py sheet, with the tiling floors built as atlas 1 also shown in tile3x3.jpg."""
import sys;sys.path.insert(0,'..')
import fan
for k in ('d0d95c50','8a598ddb','0c842a4c','50160df1','260d7624','db163d93'):fan.M[k]=fan.M[k][:4]+(0,)+fan.M[k][5:]
fan.sheet()
