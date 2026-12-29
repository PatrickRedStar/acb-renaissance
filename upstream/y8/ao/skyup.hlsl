/* купол неба: сверху облака из sky.hlsl, у самого горизонта небо игры, иначе по краю дальней дымки идёт шов. Формула игры — шейдер c1463849 */
sampler2D Cl : register(s0); sampler2D Rm : register(s1); sampler2D Sk : register(s2);
float4 Tod : register(c19); float4 Sd : register(c21); float4 U1 : register(c23); float4 U3 : register(c103); float4 Us : register(c128); float4 Os : register(c129); float4 Si : register(c130); float4 Z : register(c200);
/* звёзды, у игры их нет. Луч точки экрана: A + x*B + y*C; A.w — размер точки в радианах, B.w — насколько ночь. Zn, Hz — небо без облаков в зените и у горизонта: по разнице гасим звёзды в засветке. C.w, Zn.w, Hz.w — направление диска. Вид без игры: ai_textures/stars.py */
float4 A : register(c201); float4 B : register(c202); float4 C : register(c203); float4 Zn : register(c204); float4 Hz : register(c205);
#define CELLS 48.   /* клеток на полуось; звезда в клетке одна и от края не ближе пятой части, соседей смотреть не надо */
float3 hash(float2 p) { float3 q = frac(p.xyx*float3(.1031, .1030, .0973)); q += dot(q, q.yzx + 33.33); return frac((q.xxy + q.yzz)*q.zyx); }
float3 stars(float2 n, float4 s) {
    float3 ray = A.xyz + n.x*B.xyz + n.y*C.xyz, v = ray*rsqrt(max(dot(ray, ray), 1e-12));
    float2 o = v.xy/(abs(v.x) + abs(v.y) + max(v.z, .001)), c = floor(float2(o.x + o.y, o.x - o.y)*CELLS); float3 h = hash(c + 200);
    float2 p = (c + .2 + .6*h.xy)/CELLS; p = float2(p.x + p.y, p.x - p.y)*.5; float3 d = v - normalize(float3(p, 1 - abs(p.x) - abs(p.y)));
    float b = h.z < .4 ? min(.24*pow(max(h.z/.4, 1e-4), -.4), 1) : 0, r = A.w*(.9 + .6*b), e = frac(h.z*977), t = 1 - max(v.z, 0); t *= t; t *= t;      /* ярких мало, тусклых много, как на настоящем небе */
    float cl = dot(s.xyz - lerp(Zn.xyz, Hz.xyz, t), float3(.3, .59, .11));
    float vis = 1 - max(saturate(s.w - 1), smoothstep(.006, .03, cl));
    vis *= 1 - smoothstep(.999, .9998, dot(v, float3(C.w, Zn.w, Hz.w)));
    return float3(.85 + .15*e, .92 + .04*e, 1.08 - .3*e)*(b*exp(-dot(d, d)/max(r*r, 1e-12))*vis*smoothstep(.12, .3, v.z)*B.w); }
float4 main(float2 t : TEXCOORD0, float3 col : COLOR0, float3 nr : TEXCOORD3, float2 vp : VPOS) : COLOR {
    float y = t.y*16, f = frac(y), r = (y - f)/16; float3 m = lerp(tex2Dlod(Rm, float4(Tod.x, r, 0, 0)).xyz, tex2Dlod(Rm, float4(Tod.x, r + .0625, 0, 0)).xyz, f), b = max(saturate(dot(normalize(nr), -Sd.xyz))*t.y*Si.x*m, m); float4 c = tex2Dlod(Cl, float4(float2(Os.x + t.x, t.y)*Us.xy, 0, 0));
    float3 x = (c.xyz - .5)*U3.w*2 + b; x = lerp(x.yyy, x, U1.w)*U1.xyz*col;
    /* Z.z = 1 только на основном куполе с четвертями. Сдвиг от центра пикселя,
       иначе собственное смещение подвыборки второй раз смещает сетку. */
    float2 fr = frac(vp + .5) - .5;
    float2 uv = (vp + .5 + Z.z*(sign(fr)*(2./3.) - fr))*Z.xy;
    float4 s = tex2Dlod(Sk, float4(uv, 0, 0)); [branch] if (B.w > 0) s.xyz += stars((vp + .5)*Z.xy*float2(2, -2) + float2(-1, 1), s);
    s.xyz += (frac(52.9829189*frac(dot(floor(vp + .5), float2(.00583715, .06711056)))) - .5)/255;      /* один порог на все пробы пикселя, оси переставлены относительно giapply */
    return float4(lerp(x, s.xyz, saturate(s.w)*Z.w), c.w); }
