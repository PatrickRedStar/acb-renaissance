/* сглаживание карты мягкости: среднее по соседям с полутенью на том же предмете. Ноль остаётся, только если полутени нет ни у кого рядом. S: размер точки карты */
sampler2D M : register(s0); float4 S : register(c4);
float4 main(float2 uv : TEXCOORD0) : COLOR0 { float2 c = tex2Dlod(M, float4(uv, 0, 0)).xy; float s = 0, w = 0;
    [unroll] for (int y = -2; y <= 2; y++) [unroll] for (int x = -2; x <= 2; x++) { float2 m = tex2Dlod(M, float4(uv + float2(x, y)*S.xy, 0, 0)).xy; float k = step(1e-4, m.x)*step(abs(m.y - c.y), .5)*exp(-.18*(x*x + y*y)); s += m.x*k; w += k; }
    return float4(w > .05 ? s/w : 0, c.y, 0, 1); }
