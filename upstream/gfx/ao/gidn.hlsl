/* отражённый свет, шаг 1: кадр в четверть размера, цвет в линейном свете, в альфе расстояние. Небо не светит: оно уже есть в ровном свете игры */
sampler2D D : register(s0); sampler2D C : register(s1); sampler2D H : register(s2); float4 G : register(c4);      /* H — отражённый свет прошлого кадра: он сам светит дальше (второй и следующие отскоки), G.x его доля */
float wd(float2 u) { return P.y/min(tex2Dlod(D, float4(u, 0, 0)).x - P.x, -1e-6); }
float4 main(float2 uv : TEXCOORD0) : COLOR { float w0 = wd(uv + T.zw*.5), s = 0; float3 c = 0; float2 o[4] = { float2(-1, -1), float2(1, -1), float2(-1, 1), float2(1, 1) };
    [unroll] for (int i = 0; i < 4; i++) { float2 u = uv + o[i]*T.zw; float w = saturate(1 - abs(wd(u) - w0)/(.05*w0 + .1)) + .001; float3 q = tex2Dlod(C, float4(u, 0, 0)).xyz; c += q*q*w; s += w; }
    c /= s; float4 p = tex2Dlod(H, float4(uv, 0, 0)); float m = dot(c, float3(.3, .59, .11)); c += min(c/(m + .045), 1.5)*p.xyz*G.x*saturate(1.5 - abs(p.w - w0)/(.04*w0 + .1));
    return float4(w0 > 400 ? 0 : c, min(w0, 9000)); }
