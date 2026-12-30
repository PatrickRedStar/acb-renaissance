"""trims: tall atlases are painted in pieces cut along clean band lines, each with a wrapped right margin.
tr.py prep   KEY_i/old.png + prompt.txt      then: fan.py paint KEY_i...
tr.py smooth KEY...   after fan.py build: game height for maps that move the mesh
tr.py join [KEY...]  KEY_i/new.png -> KEY/new.png at full size: wrap margin blended in, protected areas from the old map"""
import sys;from pathlib import Path
sys.dont_write_bytecode=True;sys.path[:0]=[str(Path(__file__).resolve().parents[i]/n) for i,n in ((1,''),(2,'textures-first'))]
from core import *
from prompts1 import ATLAS
from PIL import ImageFilter
PAD=8   # margin = width/PAD
S=" Stone is warm honey-beige Roman travertine: pores, fine horizontal veins, chipped edges, brown dirt and soot in the recesses, a little lichen. The carving in the source is melted by a bad enlargement: redraw it as crisp, deep, readable chiselled carving of the same motifs in the same places, same count and spacing. Every horizontal band keeps its exact height and runs unbroken from the left edge to the right edge. The far right strip repeats the far left strip: keep both the same. No white paint streaks, no bright lone spots."
C={ # key: (cut rows, one text per piece)
'5df42f6c':([1983],["top half of a classical cornice atlas, from top to bottom: a stone block with a sunken moulded rectangular panel, beside it an acanthus capital with leaves, two small volutes and a round flower below; a wide plain weathered frieze with a vertical joint; a second plain frieze; a stack of straight mouldings; the pearl line that ends the piece at the bottom."+S,
 "lower half of a classical cornice atlas, from top to bottom: an egg-and-dart row; a row of brackets with acanthus leaves, between them square coffers with small rosettes and leaf borders; a plain fascia; a band of dark old oak beam with real grain; a band of terracotta roof tiles with half-round openings; a fluted pilaster lying on its side with round flute ends on the left. Keep wood as wood and terracotta as terracotta."+S]),
'99ec77c0':([2053],["upper half of an antique ruin atlas: fluted column shafts at the left and along the top; right of them a rough broken core of Roman concrete with rubble; below it a cracked moulded marble panel with missing pieces over brick (the faint marks on it are not letters: make them plain worn stone); at the lower left fragments of an acanthus capital, a small dark end-grain square and a scroll volute. Redraw the white streaks on the flutes as softly worn paler stone."+S,
 "lower half of an antique ruin atlas, from top to bottom: a fluted pilaster lying on its side with round flute ends on the left and a crack in the middle; a frieze of carved palmettes and lotus with a vertical joint; a plain weathered frieze; a row of carved acanthus leaves; an egg-and-dart row; a stack of plain rounded mouldings; two dark flat courses at the bottom."+S]),
'0854c490':([],["horizontal bands of old stone trim, from top to bottom: two soft mouldings; a tall plain weathered stone course with one vertical joint; a narrow stack of dark damp mouldings; a stack of thin brown mouldings of old wood; a plain stained course with a little green damp at its foot; bottom left a panel of overlapping laurel leaves carved like scales; bottom right a cracked plaster relief with remains of leaves. The white flakes are a defect: make them slightly paler worn stone."+S]),
'5e640629':([],["polished Renaissance marble floor border: one row of three wide dark grey-black marble slabs with fine white veins, a narrow row of cream marble above and below, thin joints. The picture is stretched vertically, keep it. Keep every joint line exactly in place. Redraw as real old polished marble: crisp natural veins, light wear, fine scratches, small chips and dirt along the joints. Calm, no bright lone spots. The far right strip repeats the far left strip: keep both the same."]),
'2c94a6b2':([1307],["upper part of a carved stone fountain front: a frieze of strapwork scrolls with small pedestals and leaves; mouldings; below them a wall of moulded panels, a block pilaster in the middle, half pilasters at both edges, and in two sunken panels weathered draped stone statues hanging upside down; keep the statues exactly as they are."+S,
 "lower part of a carved stone fountain front, upside down: a heraldic winged dragon carved in stone, hanging head down in the middle on a plain block wall: same pose, same outline, same number of wing ribs, redrawn as crisp chiselled travertine with scales, ribbed wing membranes and claws; broken carved mouldings at the left and right edge; a dark ledge; at the bottom a bead-and-reel row of long ovals and small knots."+S]),
'0c66edee':([1030,3030],["part of an atlas of Roman stone fragments: a worn inscription slab, keep its marks as they are; a small round rosette; a scroll capital with mouldings; a big S-shaped scroll bracket with acanthus leaves; a second scroll fragment; fluted pilasters on the right. The flat grey-brown areas between the pieces are empty filler: keep them flat and plain."+S,
 "part of an atlas of Roman stone fragments: scallop shells, a plain framed panel, a small panel with a flower, an acanthus capital, a palmette, a dark bracket, a slanting pediment moulding, a carved arch with leaves, a round target rosette, a coat of arms relief, a rich crest with leaves over a round boss, a wavy strigil panel, inscription slabs. Keep small faces, figures and inscriptions exactly as they are. The flat grey-brown areas between the pieces are empty filler: keep them flat and plain."+S,
 "part of an atlas of Roman stone fragments: a curved pediment arch of stepped mouldings ending in a scroll, a long S-shaped volute buttress, a small winged head, keep it as it is, a round boss, a stepped cornice end, an inscription slab, keep its marks as they are, a round flower rosette, a small scroll. The flat grey-brown areas between the pieces are empty filler: keep them flat and plain."+S]),
'008d08d7':([1366,3546],["part of an atlas of Renaissance stone trim: a plain block and an inscription slab at the top, keep its marks as they are; a dark brown rough course; a fluted pilaster lying on its side with round flute ends on the left; a framed relief of a torch and trophies; a large plain framed panel; pilaster tops with narrow hanging ornaments and a small scroll capital."+S,
 "part of an atlas of Renaissance stone trim: scroll capitals, a volute ornament with leaves, three spirals above flutes, a tall band of interlaced rings, a tall band of heart-shaped leaves ending in an acanthus capital, a plain pilaster, a framed panel with a garland, a laurel band, a framed flower relief, a big S-shaped bracket, an arch corner with a dark red porphyry field. Keep the porphyry red. The flat grey areas between the pieces are empty filler: keep them flat and plain."+S,
 "bottom of an atlas of Renaissance stone trim, stretched vertically, keep it: a plain course; a row of small carved beads and drops; a rough mortar course; at the bottom left worn acanthus leaves, at the bottom right a plain framed sunken panel."+S]),
'47bce1a2':([2256],["upper half of the Pantheon doorway atlas, upside down: an inscription band at the top; a dark green bronze door with rivets, panels and a star-shaped grille with pure black openings; an egg-and-dart moulding on dark stone; two large marble slabs with inscriptions, a coat of arms with scrolls and garlands, a relief with candlesticks and a fruit garland. Keep all lettering exactly as it is, stroke by stroke. Redraw bronze as old cast bronze with dark green patina and worn brown edges."+S,
 "lower half of the Pantheon doorway atlas, from top to bottom: a brown moulding; dark grey fluted pilaster lying on its side; then a tall pale marble door frame with thin carved bead rows, a leaf-and-dart row, a wide plain field, a second leaf row, an egg-and-dart row and a fine leaf row at the bottom. Keep the dark flutes dark."+S]),
'c28cbda0':([1738],["old doors and beams of a poor Roman house: two weathered plank doors with frames, posts between them, a long dark beam at the bottom. The right door has a small inner door with a keyhole. Keep every plank, crack line and hole in place. Redraw as real old chestnut and oak: crisp grain, splits, nail heads, worn pale edges, dark dirt in the joints, warm brown-grey tone. The far right strip repeats the far left strip: keep both the same. No white streaks.",
 "parts of a poor Roman house: plaster and stone slabs, a small six-petal flower, a barred window, a shuttered window, a moulded stone plaque (the marks on it are not letters: make them plain worn stone), a sunken stone trough panel, rubble with bricks on edge, brick quoins, a curved brick arch, a wreath medallion, a brick niche, plank shutters and a plank door, an end-grain square, a coarse grey cloth at the lower right. Redraw brick as warm terracotta with lime mortar, wood as weathered oak with crisp grain, cloth as coarse linen weave."+S]),
'e23cc062':([],["polished Renaissance marble wall skirting: a row of dark grey-black marble, a tall row of three warm cream marble slabs, a second dark row, then a plain pale stone strip with a thin gilded moulding line near the bottom. Keep every joint and the exact position of every vein and crack, because a gloss mask lies on the picture. Redraw as real old polished marble: crisp natural veins, light wear, fine scratches, small chips and dirt along the joints, worn gold leaf. No bright lone spots. The far right strip repeats the far left strip: keep both the same."]),
}
KEEP={ # x0,y0,x1,y1 in texels: people, faces, lettering stay as they are
'2c94a6b2':[(150,556,356,1208),(685,556,874,1208)],
'0c66edee':[(16,16,370,494),(790,1470,1000,1600),(430,1700,560,1960),(20,2215,345,2690),(0,2712,425,3022),(455,2700,570,3030),(780,2585,1022,3042),(280,3425,490,3610),(590,3645,815,4066)],
'008d08d7':[(385,8,1024,178)],
'47bce1a2':[(0,0,2048,112),(172,1080,808,1648),(1060,728,1925,1436)],
}
def edges(k):h=head(G/(k+'.tex'))[1];return [0,*C[k][0],h]
def ids(k):return [f'{k}_{i}' for i in range(len(C[k][1]))]
def prep():
    for k in C:
        a=R.read(G/(k+'.tex'))[0][...,:3];e=edges(k);w=a.shape[1];a=np.concatenate([a,a[:,:w//PAD]],1)
        for i,n in enumerate(ids(k)):
            (D/n).mkdir(exist_ok=True);Image.fromarray(a[e[i]:e[i+1]]).resize((1536,1536),3).save(D/n/'old.png');(D/n/'prompt.txt').write_text(ATLAS+C[k][1][i]+'\n')
def soft(m,r):return np.asarray(Image.fromarray((m*255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(r))).astype(float)/255
def lum(a):return R.fit((a@np.array([.299,.587,.114],np.float32))[...,None],1024,1024)[...,0]
def mid(l):return R.blur(l,5)-R.blur(l,40)   # same band as relief in holds.py: edges of ledges and their shadows
def low(a,r):return np.stack([np.asarray(Image.fromarray(a[...,i],'F').resize((max(1,a.shape[1]//r),max(1,a.shape[0]//r)),4).resize((a.shape[1],a.shape[0]),2)) for i in range(3)],2)
ONE={'0c66edee','008d08d7','2c94a6b2'}   # one stone in every piece: give the pieces one tint
def join(k):
    old=R.read(G/(k+'.tex'))[0][...,:3].astype(np.float32);h,w=old.shape[:2];m=w//PAD;e=edges(k);c=np.empty_like(old)
    for i,n in enumerate(ids(k)):
        p=np.asarray(Image.open(D/n/'new.png').convert('RGB').resize((w+m,e[i+1]-e[i]),3)).astype(np.float32)
        p*=old[e[i]:e[i+1]].mean()/p[:,:w].mean()   # pieces keep their old brightness relation
        t=np.clip((np.arange(m,dtype=np.float32)/m-.1)/.5,0,1);t=(t*t*(3-2*t))[None,:,None]
        c[e[i]:e[i+1]]=p[:,:w];c[e[i]:e[i+1],:m]=p[:,:m]*t+p[:,w:]*(1-t)
    if k in ONE:
        q=[c[x:y].mean((0,1))/old[x:y].mean((0,1)) for x,y in zip(e,e[1:])];one=np.mean(q,0)
        for x,y,r in zip(e,e[1:],q):v=one/r;c[x:y]*=(v*c[x:y].mean()/(c[x:y]*v).mean()).astype(np.float32)
    if spec[k]['normal']:
        a,l=mid(lum(old)),lum(c);b=mid(l);gain=np.clip(1.08*a.std()/b.std(),1,1.6)
        c*=R.fit((1+(gain-1)*b/np.maximum(l,20)).clip(.5,1.6)[...,None],w,h);print(k,'ledge relief old %.1f new %.1f, gain %.2f -> %.1f'%(a.std(),b.std(),gain,mid(lum(c)).std()))
    for x0,y0,x1,y1 in KEEP.get(k,[]):
        # the painting shows the same motif there: the kept old pixels take its mean colour and its sharpness
        z=np.s_[max(0,y0-60):y1+60,max(0,x0-60):x1+60];o,n=old[z],c[z];f,g=o-low(o,4),n-low(n,4);box=np.zeros(o.shape[:2],bool);box[y0-z[0].start:y1-z[0].start,x0-z[1].start:x1-z[1].start]=1
        gain=np.clip(g[box].std()/f[box].std(),.8,1.35);a=soft(box,w/160)[...,None].astype(np.float32)
        c[z]=n*(1-a)+(o+f*(gain-1))*(n[box].mean(0)/o[box].mean(0))*a
    (D/k).mkdir(exist_ok=True);Image.fromarray(c.clip(0,255).astype(np.uint8)).save(D/k/'new.png')
def smooth(k):   # this height moves the mesh: the game's own height is smooth, fits the unchanged layout and keeps the full step of every ledge
    n='w_'+k+'.tex';(D/'maps'/n).write_bytes((G/n).read_bytes());print(k,'height = game height')
if __name__=='__main__':
    if sys.argv[1]=='prep':prep();print(*[n for k in C for n in ids(k)])
    if sys.argv[1]=='join':
        for k in sys.argv[2:] or C:join(k)
    if sys.argv[1]=='smooth':
        for k in sys.argv[2:]:smooth(k)
    if sys.argv[1]=='tile':   # all maps are atlases, so fan.py makes no tile3x3.jpg: here 3x3, old above new
        S_=Image.new('RGB',(len(M)*306,1210))
        for i,k in enumerate(M):
            for j,p in enumerate((G,D/'maps')):
                t=Image.fromarray(R.read(p/(k+'.tex'))[0][...,:3]).resize((100,200),3)
                for n in range(9):S_.paste(t,(i*306+n%3*100,j*605+n//3*200))
        S_.save('tile3x3.jpg',quality=92)
        for k in M:
            r=[]
            for p in (G,D/'maps'):
                a=R.read(p/(k+'.tex'))[0][...,:3].mean(2);s=lambda x,y:np.abs(np.convolve(a[:,x]-a[:,y],np.ones(9)/9,'same')).mean()
                r.append(s(0,-1)/np.median([s(x,x+1) for x in range(40,a.shape[1]-41,37)]))
            print(k,'left-right seam old %.1f new %.1f'%tuple(r))
