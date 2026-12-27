/* пламя вместо восьми шейдеров частиц игры: те же входы и константы. J: мягкий стык с землёй, стык у камеры, дымка (0/1); w: как смешивается — 0 по прозрачности, 1 сложением, 2 сложением с прозрачностью (1 и 2 игра складывала, у нас слой закрывает задний). Кадр листа — из игры, сверху непрерывное течение вверх, рваные языки и цвет по жару: один слой оранжевый, белым становится только наложение языков. F: время, столбцы, строки, сила; H: низ пламени у v=0 (1), у v=1 (0) или это клуб без низа (-1), доля родного цвета, яркость */
sampler2D S : register(s0); sampler2D Dz : register(s8); sampler2D No : register(s9); float4 c100_ : register(c100); float4 c90_ : register(c90); float4 c91_ : register(c91); float4 c92_ : register(c92); float4 c93_ : register(c93); float4 c16_ : register(c16); float4 c128_ : register(c128); float4 F : register(c190); float4 H : register(c191); float4 J : register(c192);
#define FOP 2.6      /* плотность: сколько закрывает слой */
float4 main(float4 t0 : TEXCOORD0, float3 t1 : TEXCOORD1, float4 vc : COLOR0, float2 vp : VPOS) : COLOR {
#ifdef NOSOFT      /* ee32c0bc, 6bcd92c7: глубины у частицы нет */
    float soft = 1;
#else
    float zw = t0.z/t0.w, soft = lerp(1, saturate((tex2D(Dz, (vp + .5)*c100_.xy).x - zw)*c90_.z), J.x)*lerp(1, saturate(zw*c90_.w), J.y);
#endif
    float4 sf = saturate(soft*c93_.x + c92_); t1.z *= J.z;
    float2 g = F.yz, q = t1.xy*g, id = floor(q), f = q - id; float up = H.x > .5 ? f.y : H.x < -.5 ? .5 : 1 - f.y, dir = H.x > .5 ? -1 : 1, sd = frac(dot(id, float2(.37, .61))); float2 p = float2(f.x, f.y*.8);
    float3 a = tex2D(No, p*.55 + float2(sd, F.x*.42*dir)).xyz, b = tex2D(No, p*1.35 + float2(-sd, F.x*.85*dir) + a.xy*.12).xyz; float k = F.w*(.25 + .75*up);
    float2 d = float2((a.x - .5)*.20 + (b.y - .5)*.10, (a.y - .5)*.12 + (b.z - .5)*.05)*k, e = clamp(f + d*saturate(min(f.x, 1 - f.x)*8)*float2(1, saturate(min(f.y, 1 - f.y)*8)), .012, .988);
    float4 c = tex2D(S, (id + e)/g); float l = dot(c.xyz, float3(.45, .4, .15)), big = saturate(F.w*1.7 - .6), lick = lerp(1, saturate(1.25 - up*.55 + (b.y - .5)*1.7*(.3 + up)), big), n = tex2D(No, p*2.7 + float2(sd*3, F.x*1.3*dir) + b.xy*.18).x;
    float h = l*lick*H.z*lerp(1, saturate(.35 + 1.35*n + (l - .55)*1.2), .75*big); h = h*(.55 + .75*h)/(1 + .3*h); h = max(h - lerp(.02, .06, big), 0)*1.06;      /* пустое место листа не совсем пустое: в жаровне с её десятками слоёв эта слабая краснота складывалась в сплошное марево (кадр 27.12 17:45) */      /* мелкие языки: шум выедает края клуба, середина остаётся */
    float4 m = c128_*vc; float mm = max(m.x, max(m.y, m.z)) + 1e-4, s = h*mm; float3 tn = m.xyz/mm; tn = lerp(tn, lerp(1, tn, .25), step(tn.y, tn.x)*step(tn.z, tn.y + .02));      /* игра сама красит бледный лист в рыжий, а у нас цвет уже по жару: второй раз — и пламя багровое (жаровня, 27.12 17:45). Необычный цвет, синий или зелёный, остаётся */      /* s — плотность слоя вместе с яркостью, которую дала игра */
    /* слой и светит, и закрывает: цвет зависит от жара, а не от числа слоёв, поэтому и сорок слоёв на башне не дают белого пятна, и на светлом небе огонь остаётся огнём */
    float ht = h + (1 - big)*.7 + (H.x < -.5 ? 0 : (.42 - up*.75)*big*saturate(h*3));      /* у основания жарче */ float3 fl = lerp(lerp(float3(.95, .27, .03), float3(1, .47, .06), smoothstep(.05, .50, ht)), float3(1, .80, .32), smoothstep(.55, 1.30, ht)); fl = lerp(fl, c.xyz/(max(c.x, max(c.y, c.z)) + .02), H.y)*tn;
    float op = 1 - exp(-FOP*s); float4 r; if (J.w > .5) { op *= J.w > 1.5 ? c.w*m.w : 1; fl *= float3(1.3, .85 + .4*op, .55 + .7*op); r = float4(lerp(fl, c16_.xyz, t1.z)*op, op);      /* светит чуть сильнее, чем закрывает; тонкий слой краснее, иначе жёлтый на тёмном выходит болотным */
         return r*sf.x; }
    r = float4(lerp(fl, c16_.xyz, t1.z), c.w*lerp(1, saturate(lick*1.15), .7)*m.w); return c91_ + sf*(r - c91_); }
