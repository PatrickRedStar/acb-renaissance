/* замер оттенка, шаг 2: одно число на кадр, сглаженное по времени. Держим среднее по месту, а не по взгляду, иначе тон плывёт при повороте; на новой сцене (скачок больше трети) догоняем быстро */
sampler2D M : register(s0); sampler2D O : register(s2); float4 Rt : register(c202);
float4 main(float2 uv : TEXCOORD0) : COLOR { float4 s = 0; [unroll] for (int i = 0; i < 8; i++) [unroll] for (int j = 0; j < 8; j++) s += tex2Dlod(M, float4(float2(i + .5, j + .5)/8, 0, 0)); s /= 64; float3 m = s.xyz/max(s.y, 1e-5); float4 o = tex2Dlod(O, float4(.5, .5, 0, 0)); float2 q = abs(log2(max(m.xz, .01)/max(o.xz, .01)));
    float r = lerp(Rt.x, Rt.y, saturate((max(q.x, q.y) - .45)*4)); r = lerp(1, r, step(.5, o.w)); r *= saturate(s.y*400 - 1); return float4(lerp(o.xyz, m, r), max(o.w, step(.99, r))); }
