/* размытие к солнцу: два прохода по 12 точек дают 144 ступени */
sampler2D A : register(s0); float4 S : register(c5); float4 G : register(c6);      /* G.z: длина шага в этом проходе, G.w: затухание за шаг */
float4 main(float2 uv : TEXCOORD0) : COLOR { float2 d = (S.xy - uv)*G.z; float3 s = 0; float k = 1, n = 0; for (int i = 0; i < 12; i++) { s += tex2Dlod(A, float4(uv + d*i, 0, 0)).xyz*k; n += k; k *= G.w; } return float4(s/n, tex2Dlod(A, float4(uv, 0, 0)).w); }
