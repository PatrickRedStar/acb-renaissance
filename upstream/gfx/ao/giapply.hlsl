/* тени в углах и отражённый свет вместе. s0 тень и расстояние, s1 кадр, s2 отражённый свет (половина размера), s3 кадр в четверть */
sampler2D A : register(s0); sampler2D C : register(s1); sampler2D E : register(s2); sampler2D Q : register(s3); float4 G : register(c4); float4 H : register(c5);      /* G: сила, сколько оставить ровного света, предел усиления, насыщенность отблеска. H.xy: размер точки половинного кадра */
float4 main(float2 uv : TEXCOORD0, float2 vp : VPOS) : COLOR {
    float4 c = tex2Dlod(C, float4(uv, 0, 0)); float2 a = tex2Dlod(A, float4(uv, 0, 0)).xy; float l = dot(c.xyz, float3(.3, .59, .11)), o = a.x*saturate(1 - (a.y - K.z)*K.w); o *= .82*(1 - .6*saturate((l - .42)*2.1))*saturate(.45 + a.y*.14);      /* вплотную слабее: у лиц проваливались глаза и были видны треугольники модели */
    float2 x = uv/H.xy - .5, f = frac(x), b = (floor(x) + .5)*H.xy; float3 s = 0; float w = 1e-4, h = 1/(.02*a.y + .03);
    [unroll] for (int i = 0; i < 4; i++) { float2 k = float2(i & 1, i >> 1); float4 q = tex2Dlod(E, float4(b + k*H.xy, 0, 0)); float2 g = lerp(1 - f, f, k); float v = g.x*g.y*saturate(1 - abs(q.w - a.y)*h); s += q.xyz*v; w += v; }
    s /= max(w, .05); float4 env = tex2Dlod(Q, float4(uv, 0, 0)); float m = dot(env.xyz, float3(.3, .59, .11)), sl = dot(s, float3(.3, .59, .11)); s = lerp(sl.xxx, s, G.w);
    /* Q хранит квадрат цвета и обнуляется за 400 м (gidn). У силуэта глубина окружения другая. */
    float farK = smoothstep(55, 170, a.y)*(1 - smoothstep(340, 400, a.y))*saturate(1 - abs(env.w - a.y)*h);
    c.xyz *= 1 - .45*farK*max(l - sqrt(max(m, 0)), 0)/max(l, .02);
    float3 g3 = G.x*s/(m + .045)*saturate(1.15 - m*2.2);      /* отблеск виден в тени: освещённое солнцем он почти не меняет */ g3 = max(G.y + g3*G.z/(G.z + max(0, max(g3.x, max(g3.y, g3.z)))), .45);      /* предел мягкий и общий на все цвета: иначе тёплый отблеск зеленеет */ g3 = lerp(1, g3, saturate(1.6 - a.y/90)); if (a.y > 400) g3 = 1;
    float3 r = c.xyz*sqrt(g3); float m0 = max(c.x, max(c.y, c.z)), m1 = max(r.x, max(r.y, r.z)); r *= max(m0, m1 < .75 ? m1 : 1 - .0625/(m1 - .5))/max(m1, .001);      /* светлое не выбивается в белое, оттенок цел */
#ifdef GDBG
    return float4(sqrt(s), 1);
#endif
    float n = (frac(52.9829189*frac(dot(vp, float2(.06711056, .00583715)))) - .5)/255; return float4(r*(1 - o + o*r*.4) + n, c.w); }
