sampler2D C : register(s0); float4 main(float2 uv : TEXCOORD0) : COLOR { return float4(tex2Dlod(C, float4(uv, 0, 0)).xyz, 1); }
