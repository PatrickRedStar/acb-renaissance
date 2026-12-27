/* отражённый свет, шаг 2 (половина размера): из точки в 12 сторон идём по экрану и ведём горизонт. Поверхность, которая его поднимает, видна из точки: её цвет добавляется с весом открывшейся дуги.
   s0 глубина, s1 gidn, s2 прошлый итог (в альфе расстояние). Шум углов каждый кадр новый, поэтому итог копится по кадрам */
sampler2D D : register(s0); sampler2D Q : register(s1); sampler2D H : register(s2); sampler2D I : register(s3);      /* s3 — giirr */
float4 G : register(c4);      /* дальность в метрах, точек на метр на расстоянии 1 м (доли высоты экрана), предел в долях высоты, сдвиг шума */
float4 A0 : register(c5); float4 A1 : register(c6); float4 A2 : register(c7); float4 B : register(c8); float4 W0 : register(c9); float4 W1 : register(c10); float4 W2 : register(c11);      /* перенос прошлого кадра, как в taa.hlsl; B.x доля прошлого, B.y сила света неба (уже делённая на силу отблеска). W: оси камеры в мире */
float3 at(float2 uv, float w) { return float3((uv.x*2 - 1)*T.x*w, (1 - uv.y*2)*T.y*w, w); }
float3 ad(float2 uv) { return at(uv, P.y/min(tex2Dlod(D, float4(uv, 0, 0)).x - P.x, -1e-6)); }
float4 main(float2 uv : TEXCOORD0, float2 vp : VPOS) : COLOR {
    float2 e = T.zw*1.5; float3 c = ad(uv), l = ad(uv - float2(e.x, 0)), r = ad(uv + float2(e.x, 0)), t = ad(uv - float2(0, e.y)), b = ad(uv + float2(0, e.y));
    float3 dx = abs(l.z - c.z) < abs(r.z - c.z) ? c - l : r - c, dy = abs(t.z - c.z) < abs(b.z - c.z) ? t - c : c - b, n = normalize(cross(dy, dx)); if (c.z > 400) return float4(0, 0, 0, 9000);
    float j = frac(52.9829189*frac(dot(vp, float2(.06711056, .00583715))) + G.w), j2 = frac(j*7.13 + G.w*1.7), px = min(G.x*G.y/c.z, G.z); float3 E = 0; float2 asp = float2(T.z/T.w, 1);
    [unroll] for (int s = 0; s < 12; s++) { float2 cs; sincos((s + j)*.52359878, cs.y, cs.x); float h = .06;
        [unroll] for (int i = 0; i < 10; i++) { float k = (i + .15 + .85*j2)/10; float2 u = uv + cs*asp*(px*k*k + T.w*3); float4 q = tex2Dlod(Q, float4(u, 0, 0)); float3 v = at(u, q.w) - c; float d = length(v), f = saturate(1.25 - d/G.x), a = dot(v, n)/(d + .02);
            if (u.x > 0 && u.x < 1 && u.y > 0 && u.y < 1 && a > h) { E += q.xyz*(a*a - h*h)*f; h = lerp(h, a, f); } } }
    E /= 12;
    float3 wn = n.x*W0.xyz + n.y*W1.xyz + n.z*W2.xyz; wn /= abs(wn.x) + abs(wn.y) + abs(wn.z); float2 ou = wn.z >= 0 ? wn.xy : (1 - abs(wn.yx))*(wn.xy >= 0 ? 1 : -1); float4 ir = tex2Dlod(I, float4(ou*.5 + .5, 0, 0)); ir.xyz = lerp(dot(ir.xyz, float3(.3, .59, .11)).xxx, ir.xyz, .45);
    E += (ir.xyz - 1)*ir.w*B.y*(dot(tex2Dlod(Q, float4(uv, 0, 0)).xyz, float3(.3, .59, .11)) + .045);      /* домножено на яркость места: giapply на неё поделит */
    float2 o = float2(uv.x*2 - 1, 1 - uv.y*2); float3 m = float3(o, 1), rp = float3(dot(A0.xyz, m), dot(A1.xyz, m), dot(A2.xyz, m))*c.z + float3(A0.w, A1.w, A2.w); float2 hu = float2(.5 + .5*rp.x/rp.z, .5 - .5*rp.y/rp.z);
    float4 p = tex2Dlod(H, float4(hu, 0, 0)), p0 = tex2Dlod(H, float4(uv, 0, 0)); float z = rp.z; if (abs(c.z - p0.w) + .02 + .004*c.z < abs(rp.z - p.w)) { p = p0; z = c.z; }      /* герой бежит вместе с камерой */
    float a = B.x*saturate(2.5 - abs(z - p.w)/(.03*z + .04)); if (hu.x < 0 || hu.x > 1 || hu.y < 0 || hu.y > 1 || rp.z < .05) a = 0;
    return float4(lerp(E, p.xyz, a), c.z); }
