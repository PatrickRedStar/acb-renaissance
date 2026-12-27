sampler2D A : register(s0); sampler2D C : register(s1);
float4 main(float2 uv : TEXCOORD0) : COLOR { float4 c = tex2Dlod(C, float4(uv, 0, 0)); float2 a = tex2Dlod(A, float4(uv, 0, 0)).xy; float l = dot(c.xyz, float3(.3, .59, .11)), o = a.x*saturate(1 - (a.y - K.z)*K.w); o *= .82*(1 - .6*saturate((l - .42)*2.1));      /* освещённое солнцем темнеет слабее */
#ifdef DBG
    return DV;
#endif
    return float4(c.xyz*(1 - o + o*c.xyz*.4), c.w); }
