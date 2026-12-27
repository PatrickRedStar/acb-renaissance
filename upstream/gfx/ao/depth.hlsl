sampler2D D : register(s0); float4 P : register(c0);      /* P.xy: z/w = x + y/w */
float4 main(float2 uv : TEXCOORD0) : COLOR { float z = tex2Dlod(D, float4(uv, 0, 0)).x; return P.y/(z - P.x); }
