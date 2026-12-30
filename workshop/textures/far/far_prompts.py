"""far_prompts.py: old.png and prompt.txt for every overlapping tile KEY/tN, and spec.json. Then: fan.py paint $(cat tiles.txt)"""
import json,sys
from pathlib import Path
sys.dont_write_bytecode=True;sys.path[:0]=[str(Path(__file__).resolve().parents[1])]
from core import *
sys.path[:0]=[str(T/'textures-first')]
from prompts1 import ATLAS
def tiles(w,h):
    if w<2048:return [(0,0,w)]
    if w==4096==h:return [(y,x,1536) for y in (0,1280,2560) for x in (0,1280,2560)]
    xs=(0,981,1963,2944) if w==4096 else (0,896)
    return [(y,x,1152) for y in (0,896) for x in xs]
PART="far-away {}, one part of a larger picture: flat pieces of buildings laid out side by side on a plain empty background. "
KEEP=" The wavy fibres, worm-like cracks and smeared blotches of the source are defects of a bad enlargement: replace them by the real material, but keep every patch of plaster, brick, stone or moss where it is, with the same size, the same brightness and about the same colour. Add no new patches, no new windows, no ornament that is not there. Every small window, door, cornice, ledge, joint line and edge stays sharp and exactly in place, also where a piece is cut by the picture border. Keep the plain background exactly as plain and in the same colour, with no outline and no shadow around the pieces."
STONE="Redraw rough walls as warm ochre and tan tufa blocks with pale recessed mortar, smooth walls as warm grey-beige aged lime plaster, thin courses as weathered terracotta brick, trims, frames and cornices as pale travertine with crisp edges, doors as dark walnut, windows as dark glass with fine lead cames or bars, roofs as small rows of old terracotta tiles."
P={
'f9ab42ef':PART.format('medieval and Renaissance houses, a small church, a tower and a stone bridge of Rome')+STONE+" The grey-green facades with pale mouldings are painted plaster: keep them calm grey-green. The large grey walls at the bottom of the full picture are big weathered peperino blocks with worn plaster: keep them grey. Wooden panels: weathered oak planks. The background is pure white: keep it pure white.",
'ebf92f10':PART.format('Roman city walls, bridges, bridge decks, stairs, market stalls, wooden sheds and shop fronts')+STONE+" Bridge decks: small worn cobbles. Pale grey and pinkish walls: weathered limestone and tufa blocks with lime remains. Planks and stall frames: weathered grey-green oak with grain. Grass: short dense dry olive grass. Ivy patches: small dark green leaves in the same outline. Small sign boards: keep them as blurred and unreadable as they are. The background is plain taupe grey.",
'202ac87c':PART.format('Roman fortress walls, a round castle keep, houses, terraces, a small bridge and wooden sheds')+STONE+" Large brown-grey walls without big visible blocks are thin Roman brick in fine regular courses, never large blocks: keep them brown-grey and even. The curved piece with ribs is the plank hull of a small wooden boat, not a roof. Pale grey-green areas: calm old lime plaster, partly fallen off, with thin brown-grey bricks showing in the same patches. Dark blue-grey flat areas: old lead roof sheet and dark basalt paving, calm and even. Teal parts: faded painted wooden shutters. Red parts: faded red cloth. The background is plain taupe grey.",
'6cede788':PART.format('parts of Castel Sant Angelo in Rome')+"Redraw brown walls as thin weathered brown-grey Roman brick in fine regular courses, pale grey-green areas as calm old lime plaster worn off in the same patches, frames, bands and curved mouldings as pale travertine with crisp profiles, doors as dark walnut with panels, windows dark with fine iron grilles, the dark blue-grey square as calm lead sheet, cobbles as small worn stones, the ochre squares as plain ochre plaster, the large rough grey area with moss as weathered layered rock and rubble with dry moss. Statue and relief fragments: leave them as they are. The plain grey gaps are background.",
'95a7a2d8':PART.format('ruins of the Colosseum, of Roman arches, walls and a small theatre')+"Redraw pale stone as warm weathered travertine blocks with pores and clear joints, arches with clear separate wedge stones, red areas as thin old terracotta brick in fine regular courses, grey areas as rough Roman concrete with small stones, green areas as dry moss, ivy and short olive grass growing on the stone. Keep every arch opening, pillar, broken edge and joint in place. The background is plain dark mauve grey.",
'61064932':PART.format('a harbour gate and wooden river ships')+"Redraw the gate as warm travertine and grey-beige plaster with a few exposed terracotta bricks in the same patches, crisp marble columns, carved Corinthian capitals and clear moulded cornices, narrow windows dark, the arched gate with a fine iron lattice. Redraw the ship hulls as black tarred oak planks with fine seams running along the hull, the red stripe as worn red paint, the light deck boards as weathered oak, gold scrolls as thin worn gold paint in the same places, brown decks as dark planks, frames and ribs as lighter oak. The dark interior picture stays a dark blurred room. The background is plain taupe grey.",
'5eaa470a':"cut-out wooden parts of a small river boat, seen from far away. The flat cyan colour in the source is an empty placeholder: replace all cyan by real material, using the outline to see what each part is: a ladder, a spoked wheel, a round wheel, hatches, flat deck panels, a curved plank, railings with crossed bars, long poles, a tall mast with a cross yard, a rope. Redraw all wood as weathered dark brown oak planks with clear grain, plank seams and nail heads, poles as rounded worn wood, the rope as twisted hemp. No cyan and no blue anywhere."+' The plain pure black areas are holes: keep every one of them plain pure black, with a hard edge in exactly the same place, because a cut-out mask lies on the picture. Paint no outline and no glow around the holes.',
}
if __name__=='__main__':
    names=[]
    for k,b in P.items():
        t,_=R.read(G/(k+'.tex'));c=t[...,:3].copy();h,w=c.shape[:2];b=ATLAS+b+(KEEP if k!='5eaa470a' else '')
        if k=='5eaa470a':c[t[...,3]<96]=0
        for i,(y,x,s) in enumerate(tiles(w,h)):
            d=D/k/f't{i}';d.mkdir(parents=True,exist_ok=True);Image.fromarray(c[y:y+s,x:x+s]).resize((1536,1536),3).save(d/'old.png');(d/'prompt.txt').write_text(b+'\n');names.append(f'{k}/t{i}')
    (D/'tiles.txt').write_text('\n'.join(names)+'\n')
    # tone 1: build.py already matches brightness and colour locally
    (D/'spec.json').write_text(json.dumps({k:{'normal':None,'depth':0,'tone':1,'layout':.5,'atlas':1,'hole':0 if k=='5eaa470a' else None,'text':'far_prompts.py'} for k in P},indent=1))
