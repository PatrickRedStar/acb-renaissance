/* небо: каждый кадр sky.hlsl считает четверть точек (Q, вдвое меньше по стороне, со сдвигом Ph.xy), здесь они ложатся на свои места, остальные берутся из прошлого кадра с поправкой на поворот камеры. Где прошлого нет — соседние посчитанные. Ph.zw — размер этой цели, Kh.x — доля нового */
sampler2D Q : register(s0); sampler2D H : register(s1);
float4 A : register(c4); float4 B : register(c5); float4 C : register(c6); float4 M0 : register(c15); float4 M1 : register(c16); float4 M2 : register(c17); float4 Kh : register(c18); float4 Ph : register(c19);
float4 main(float2 uv : TEXCOORD0) : COLOR { float2 n = uv*float2(2, -2) + float2(-1, 1); float3 v = A.xyz + n.x*B.xyz + n.y*C.xyz, q = float3(dot(M0.xyz, v), dot(M1.xyz, v), dot(M2.xyz, v)); float2 u = q.xy/max(q.z, 1e-4)*float2(.5, -.5) + .5, k2 = abs(u - .5);
    float4 old = tex2Dlod(H, float4(u, 0, 0)), nw = tex2Dlod(Q, float4(uv - (Ph.xy - .5)/Ph.zw, 0, 0)); float ok = step(max(k2.x, k2.y), .5)*step(1e-3, q.z)*step(.001, old.w); float2 m = abs(frac(floor(uv*Ph.zw)*.5)*2 - Ph.xy);
    return lerp(nw, old, ok*(1 - Kh.x*step(m.x + m.y, .5))); }
