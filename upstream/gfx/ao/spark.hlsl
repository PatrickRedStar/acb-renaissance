/* искра: белое ядро, оранжевый край */
float4 main(float3 t1 : TEXCOORD1, float4 c : COLOR0) : COLOR { float2 d = t1.xy*2 - 1; float r = saturate(1 - dot(d, d)); r *= r; return float4(c.xyz*(r + r*r*r*2)*c.w, r*c.w); }
