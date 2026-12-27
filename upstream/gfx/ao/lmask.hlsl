/* четверть экрана: небо у солнца, источник лучей. Огонь здесь больше не ищем: по цвету его не отличить от освещённой бумаги, рук и плитки, см. halo.hlsl */
sampler2D C : register(s0); sampler2D D : register(s1); float4 S : register(c5); float4 G : register(c6);      /* S: солнце на экране, соотношение сторон, 1/размер ореола */
float4 main(float2 uv : TEXCOORD0) : COLOR { float3 c = 0; float sky = 0;
    for (int i = 0; i < 4; i++) { float2 q = uv + float2(i & 1 ? 1 : -1, i > 1 ? 1 : -1)*T.zw; c += tex2Dlod(C, float4(q, 0, 0)).xyz*.25; sky += (P.y/(tex2Dlod(D, float4(q, 0, 0)).x - P.x) > G.x)*.25; }
    float2 r = (uv - S.xy)*float2(S.z, 1); float h = exp(-dot(r, r)*S.w), h2 = h*h, h6 = h2*h2*h2; return float4((c*c*h*.12 + h6*1.9*(.15 + .85*c*c))*sky*G.y, 0); }
