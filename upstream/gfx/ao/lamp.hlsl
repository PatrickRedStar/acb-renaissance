/* короткая мягкая тень на земле от фонаря. Берём место, радиус и цвет из игры (lamp.h), долю света на земле оцениваем приближённо. От точки земли луч идёт к фонарю и ищет преграду в буфере глубины. Только земля: на лицах и одежде такая тень дала бы чёрные глаза. Кладётся умножением.
   s0 глубина. O: фонарь в метрах от камеры, радиус^2; U: верх мира в осях камеры, сила; F: узор кадра и три спада; A и C: соседи; B: яркости A, O, фона, C */
sampler2D D : register(s0); float4 O : register(c4); float4 U : register(c5); float4 F : register(c6); float4 A : register(c7); float4 B : register(c8); float4 C : register(c9);
float dz(float2 u) { return min(P.y/min(tex2Dlod(D, float4(u, 0, 0)).x - P.x, -1e-6), 9000); }
float3 at(float2 u) { float z = dz(u); return float3((u*float2(2, -2) + float2(-1, 1))*T.xy*z, z); }
float other(float3 p, float3 n, float4 lamp, float falloff) {
    float3 l = lamp.xyz - p; float r2 = dot(l, l);
    return saturate((lamp.w - r2)*falloff)*saturate(dot(n, l)*rsqrt(max(r2, 1e-8)));
}
#define N 24
float4 main(float2 uv : TEXCOORD0, float2 vp : VPOS) : COLOR {
    float3 p = at(uv), l = O.xyz - p; float d = max(length(l), .0001), s = 0, f = B.y*saturate((O.w - d*d)*F.w)*saturate(1.5 - p.z/30);
    [branch] if (f > .004) {
        float3 a = at(uv + float2(T.z, 0)) - p, b = p - at(uv - float2(T.z, 0)), c = at(uv + float2(0, T.w)) - p, e = p - at(uv - float2(0, T.w)); a = abs(a.z) < abs(b.z) ? a : b; c = abs(c.z) < abs(e.z) ? c : e;
        float3 n = cross(a, c); n *= rsqrt(max(dot(n, n), 1e-20)); float g = smoothstep(.55, .85, dot(n, U.xyz)), q0 = .012 + .003*p.z; float2 h = clamp(.035/(p.z*T.xy), 2*T.zw, 40*T.zw);
        /* травинка и ступня земле не ровня: хотя бы две точки из четырёх рядом обязаны лежать в той же плоскости */
        g *= saturate(step(abs(dot(at(uv + float2(h.x, 0)) - p, n)), q0) + step(abs(dot(at(uv - float2(h.x, 0)) - p, n)), q0) + step(abs(dot(at(uv + float2(0, h.y)) - p, n)), q0) + step(abs(dot(at(uv - float2(0, h.y)) - p, n)), q0) - 1);
        float fill = B.x*other(p, n, A, F.y) + B.w*other(p, n, C, F.z);
        f *= saturate(dot(n, l)/d); f = g*f/(f + fill + max(B.z, .04));
        [branch] if (f > .015) { float j = frac(52.9829189*frac(dot(vp, float2(.06711056, .00583715))) + F.x), j2 = frac(j*7.13 + F.x*3.7), len = min(2.4, d*.9); float2 o; sincos(j2*6.2832, o.y, o.x); l += float3(o*.1*sqrt(j), 0); l /= max(length(l), .0001); p += n*(.012 + .0022*p.z); float3 w = float3(uv, p.z);
            [unroll] for (int i = 0; i < N; i++) { float k = (i + j)/N, t = len*k*k; float3 q = p + l*t; float2 u = q.xy/(max(q.z, .05)*T.xy)*float2(.5, -.5) + .5, m = abs(u - .5); float z = dz(u), y = q.z - z, v = step(.01 + .0015*q.z + t*.03, y)*step(y, .10 + t*.35)*step(max(m.x, m.y), .5)*(1 - smoothstep(.55, 1, k)); w = v > s ? float3(u, z) : w; s = max(s, v); }
            /* травинка тоньше 5 см качается на ветру: тень от неё втрое слабее, иначе земля рябит */
            float r = .0125/(w.z*T.x); s *= .35 + .65*saturate(step(dz(w.xy + float2(r, 0)), w.z + .12) + step(dz(w.xy - float2(r, 0)), w.z + .12)); } }
    return float4((1 - s*f*U.w).xxx, 1); }
