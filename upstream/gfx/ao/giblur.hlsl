/* отражённый свет, шаг 3: размытие вдоль поверхности. S.xy — шаг */
sampler2D A : register(s0); float4 S : register(c4);
float4 main(float2 uv : TEXCOORD0) : COLOR { float4 c = tex2Dlod(A, float4(uv, 0, 0)); float3 s = c.xyz; float w = 1, h = 1/(.02*c.w + .05);
    [unroll] for (int i = 1; i < 5; i++) { float g = 1 - i*.18; float4 p = tex2Dlod(A, float4(uv + S.xy*i, 0, 0)), m = tex2Dlod(A, float4(uv - S.xy*i, 0, 0)); float l = (p.w - m.w)*.5, wp = g*saturate(1.3 - abs(p.w - l - c.w)*h), wm = g*saturate(1.3 - abs(m.w + l - c.w)*h); s += p.xyz*wp + m.xyz*wm; w += wp + wm; }
    return float4(s/w, c.w); }
