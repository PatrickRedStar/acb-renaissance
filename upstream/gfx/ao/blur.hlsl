sampler2D A : register(s0); float4 S : register(c4);      /* шаг размытия */
float4 main(float2 uv : TEXCOORD0) : COLOR { float2 c = tex2Dlod(A, float4(uv, 0, 0)).xy; float s = c.x, w = 1, h = 1/(.025*c.y + .04);
    [unroll] for (int i = 1; i < 5; i++) { float g = 1 - i*.17; float2 p = tex2Dlod(A, float4(uv + S.xy*i, 0, 0)).xy, m = tex2Dlod(A, float4(uv - S.xy*i, 0, 0)).xy; float wp = g*saturate(1 - abs(p.y - c.y)*h), wm = g*saturate(1 - abs(m.y - c.y)*h); s += p.x*wp + m.x*wm; w += wp + wm; }
    return float4(s/w, c.y, 0, 1); }
