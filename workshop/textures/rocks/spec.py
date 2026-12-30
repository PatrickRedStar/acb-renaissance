import json
K="Keep the position, size and outline of every large form, ledge, crack and block exactly as in the source, so that its existing normal map still fits. "
E=" Neutral even light: cracks are dark only because they are deep. No single bright spot or streak that would show the repeat."
V=K+"Tall natural cliff face with vertical ribs, folds and long cracks. Redraw as weathered layered limestone and grey-ochre volcanic tuff: thin bedding lines, broken flaky edges, hairline fractures, pores, rust-brown iron stains, flat grey-green and dull yellow lichen crusts, small sharp chips wedged in the cracks. Turn the white streaks of the source into calm pale fractured limestone."+E
B=K+"Rock surface with rough crumbly eroded bands and smoother worn areas between them. Redraw as warm beige-grey tuff and limestone: the rough bands porous and pitted with small angular inclusions, the smooth areas with fine grain, hairline cracks, shallow chips and thin flat lichen."+E
F=" Very important: the fine grain must be plain fine sandstone-like mineral grain, sharp and random like a macro photo. No curls, no worms, no hooks, no little rings, no hair-like squiggles, no embossed dots anywhere. Between the cracks the faces are calm, clean, broad fractured planes with only a few straight hairline cracks."
def C(tone):return K+"Broken cliff wall of large angular blocks and flaky ledges split by deep cracks. Redraw as layered tuff and limestone, "+tone+": every block with its own slight tone, visible thin strata, sharp fractured edges, pores, hairline cracks, small splinters in the joints, sparse flat lichen crusts."+E
S={
'a165697d':('b201586f',5,V.replace(', pores','').replace('flat grey-green and dull yellow lichen crusts','a few smooth grey-green stains')+F),
'5202293d':('d5260a6e',5,C('warm beige-grey and brown')),
'b051523c':('f621ea69',8,K+"Rugged cliff of flaky slabs, vertical splinters and jagged ledges. Redraw as grey-beige limestone and tuff: thin layered plates with sharp broken edges, vertical splits, pores, brown iron stains, pale grey-green lichen, chips on the ledges. The combed, hairy scratches of the source are a defect: make them real fractured rock."+E),
'd4382047':('7e479f14',6,B),
'845c9913':('0ab543a1',6,B),
'f81b6a2a':('b7b96cc2',6,"Dry reddish-brown earth with scattered fine rock debris seen from above. Keep the areas with more stones and the areas of bare earth where they are. Redraw as warm brown compacted soil with grit and sand, and crisp individual angular chips of tuff and limestone in brown, beige and grey, varied in size, half sunk in the dust. No large feature."+E),
'873cef87':('c6d0c398',5,"Fine sandy rock floor seen from above. Keep the overall mid brightness and warm brown tone, without large cloudy patches. Redraw as weathered soft tuff bedrock under a thin layer of sand: fine grit, tiny pores, small pebbles, faint hairline cracks, subtle warm brown, beige and grey variation. No large feature, because it repeats often."+E),
'17152215':('b6159cf1',5,K+"Rocky ground and cliff surface of cracked slabs, flakes and rubble. Redraw as layered olive-brown and grey tuff and limestone: fractured plates, thin strata, angular shards and grit between them, pores, brown iron stains, sparse flat lichen. The pale glowing edges of the source become ordinary chipped edges."+E),
'762330e5':('a93f4c1b',6,K+"Massive weathered boulder surface, mottled, without large blocks. Redraw as grey limestone with patches of ochre tuff: fine pores and pits, hairline cracks, shallow broken scales, flat crusts of grey-green, pale grey and dull yellow lichen with crisp irregular borders."+E),
'50020e12':('699d63a7',5,C('dark olive-brown and grey').replace(', pores','').replace(', sparse flat lichen crusts','')+F),
'296b1f6a':(None,5,V),
'5f84f6bf':('4821aaec',5,C('dark grey-brown with a slight ochre tint')),
'd35c0687':('ab2e727a',5,K+"Side of an excavation: many flat angular stones stuck in packed earth. Redraw as ochre-brown clay and crumbling tuff with pale limestone shards: each stone crisp, chipped and with its own tone, grit, small pebbles, fine roots and drying cracks in the earth between them."+E)}
json.dump({k:{'normal':n,'depth':d,'tone':.6,'layout':.75,'atlas':0,'hole':None,'text':t} for k,(n,d,t) in S.items()},open('spec.json','w'),indent=1)
