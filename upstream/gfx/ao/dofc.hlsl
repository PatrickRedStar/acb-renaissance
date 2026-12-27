/* наводка, сборка: резкий кадр s0 и размытая половина s1. Из четырёх точек половины берутся те, что размыты так же, как эта: край ветки не двоится. H: размер половины и её точка */
sampler2D C : register(s0); sampler2D B : register(s1); sampler2D Dp : register(s2); float4 k2 : register(c2); float4 F : register(c202); float4 M : register(c203); float4 G : register(c200); float4 H : register(c201);
#define COC float coc(float2 u, out float z) { z = k2.y/(tex2Dlod(Dp, float4(u, 0, 0)).x + k2.x); float2 t = saturate((z.xx - F.xz)*F.yw); t *= lerp(1, t, G.w); return M.x + dot(t, M.yz); }      /* F: начало и крутизна дальнего и ближнего размытия (у ближнего с минусом), M: в наводке, прибавка дальнего, ближнего */
COC
float4 main(float2 uv : TEXCOORD0) : COLOR { float z, a = coc(uv, z); float4 c = tex2Dlod(C, float4(uv, 0, 0)); float2 b = (floor(uv*H.xy - .5) + .5)*H.zw;
    float4 s0 = tex2Dlod(B, float4(b, 0, 0)), s1 = tex2Dlod(B, float4(b + float2(H.z, 0), 0, 0)), s2 = tex2Dlod(B, float4(b + float2(0, H.w), 0, 0)), s3 = tex2Dlod(B, float4(b + H.zw, 0, 0)); float4 e = float4(s0.w, s1.w, s2.w, s3.w), n = saturate(e*2 - 1), o = e*2;
    float4 w = 1/(.03 + abs(o - a)*(e < .5)); float t = dot(w, 1); float3 m = (s0.xyz*w.x + s1.xyz*w.y + s2.xyz*w.z + s3.xyz*w.w)/t; float near = dot(n, w)/t;
    return float4(lerp(c.xyz, m, smoothstep(.5, 2.2, max(a, near)*G.z)), c.w); }
