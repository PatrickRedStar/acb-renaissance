/* отражение в луже: луч идёт в мире, его точки ищутся в глубине и цвете прошлого кадра (матрица V тоже прошлого кадра) */
sampler2D Mk : register(s0); sampler2D Dp : register(s1); sampler2D Cl : register(s2); sampler2D Nr : register(s3); sampler2D Al : register(s4); sampler2D Ps : register(s5); sampler2D Pn : register(s6);
float4 V0 : register(c190); float4 V1 : register(c191); float4 V2 : register(c192); float4 Ey : register(c193); float4 A : register(c194); float4 B : register(c195); float4 Fg : register(c196);
/* V: мир -> x, y, w. Ey.xyz глаз, w время. A: глубина P.x P.y, есть маска, прозрачность материала (c134.w). B: рябь, масштаб ряби, сила, дальность. Fg: цвет дымки у горизонта */
float dep(float2 uv) { return A.y/(tex2Dlod(Dp, float4(uv, 0, 0)).x - A.x); }
#define UV(s) float2(.5 + .5*(s).x/(s).z, .5 - .5*(s).y/(s).z)
float4 main(float2 uv : TEXCOORD0, float4 p : TEXCOORD1, float4 vc : COLOR1, float2 vp : VPOS) : COLOR {
    float m = lerp(1, saturate(tex2D(Mk, uv).x*1.6 - .45), A.z)*saturate(tex2D(Al, uv).w*vc.w*A.w); float3 P = p.xyz, E = P - Ey.xyz; float L = length(E); E /= L;
    float3 N = normalize(cross(ddx(P), ddy(P))); N *= N.z < 0 ? -1 : 1; float2 q = P.xy*B.y;
    float2 rp = tex2D(Nr, q + Ey.w*float2(.013, .021)).xy + tex2D(Nr, q.yx*1.37 - Ey.w*float2(.017, .009)).xy - .98; N = normalize(N + float3(rp*B.x, 0));
    float3 R = reflect(E, N); R.z = max(R.z, .02);
    if (A.z < .5) { float4 g = float4(P, 1); float3 G = float3(dot(V0, g), dot(V1, g), dot(V2, g)); float k = dep(UV(G))/max(G.z, .1); P += E*L*(k > .7 && k < 1 ? k - 1 : 0); }      /* у реки два слоя, в глубине лежит верхний, сантиметров на 20 выше: без сдвига луч сразу «находит» саму воду */
    float4 h = float4(P + N*.03, 1); float3 S = float3(dot(V0, h), dot(V1, h), dot(V2, h)), D = float3(dot(V0.xyz, R), dot(V1.xyz, R), dot(V2.xyz, R));
    float j = frac(52.9829189*frac(dot(vp, float2(.06711056, .00583715)))), fs = max(1, L*.05), t = (.1 + .008*j)*fs, o = 0, dp = -.03, tb = 1e6;
    [unroll] for (int i = 0; i < 26; i++) { float3 s = S + D*t; float2 u = UV(s); float d = s.z - dep(u), c = s.z > .1 && u.x > 0 && u.x < 1 && u.y > 0 && u.y < 1 && d > .01 + .002*s.z && d < .35 + (t - o)*1.6 ? o + (t - o)*saturate(dp/min(dp - d, -1e-4)) : 1e6; tb = min(tb, c); o = t; dp = d; t *= 1.28; }      /* пробы независимы, берём ближайшее попадание; место — секущая между соседними */
    float hit = tb < 1e5 ? 1 : 0;
    float3 s = S + D*(hit > .5 ? tb : 60); float2 u = s.z > .1 ? UV(s) : float2(.5, -1), e = min(u, 1 - u); float ed = saturate(min(e.x*lerp(5, 9, A.z), e.y*lerp(8, 14, A.z)));
    float3 dn = normalize(E*L + R*max(12, L*2.5));      /* с постоянными 12 м вода дальше 12 м вся читала горизонт карты: вертикальные полосы */ float2 eo = R.xy/(abs(R.x) + abs(R.y) + R.z), en = dn.xy/(abs(dn.x) + abs(dn.y) + max(dn.z, 0)); float4 k0 = tex2Dlod(Ps, float4(float2(eo.x + eo.y, eo.x - eo.y)*.5 + .5, 0, 0)), k1 = tex2Dlod(Pn, float4(float2(en.x + en.y, en.x - en.y)*.5 + .5, 0, 0)), kt = tex2Dlod(Ps, float4(.5, .5, 0, 0));
    float3 sky = lerp(lerp(Fg.xyz, kt.xyz, kt.w), k0.xyz, k0.w); { float ls = dot(sky, float3(.3, .59, .11)), lf = dot(Fg.xyz, float3(.3, .59, .11))*1.35 + .03; sky *= min(1, lf/max(ls, 1e-3)); }      /* карта помнит небо прошлого часа: к вечеру оно светлее нынешнего */ sky = lerp(sky, k1.xyz, saturate(k1.w*1.15 - .1));      /* луч ушёл за кадр: берём из карты окружения (pano.hlsl), дом поверх неба */
    float far = dep(saturate(u)) > 400 ? 1 : 0, ok = hit > .5 ? ed : ed*far; float3 r = lerp(sky, tex2Dlod(Cl, float4(saturate(u), 0, 0)).xyz, lerp(1, ok, A.z));
    float co = saturate(-dot(E, N)), f = 1 - co; f = (.1 + .9*f*f*f)*B.z*m*saturate(2 - L*B.w)*lerp(1, .85, saturate(L*.004)); /* у реки своё мягкое отражение: добавляем только то, что есть в кадре, без карты окружения (край «виденного» ложился на воду прямой линией) */ return float4(r, min(f, lerp(.7, 1, A.z))*lerp(ok, 1, A.z)); }
