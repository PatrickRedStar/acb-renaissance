sampler2D A : register(s0); sampler2D C : register(s1); sampler2D D : register(s2); float4 Q : register(c5);      /* Q: цвет и сила лучей */
float4 main(float2 uv : TEXCOORD0) : COLOR { float4 c = tex2Dlod(C, float4(uv, 0, 0)); float z = P.y/(tex2Dlod(D, float4(uv, 0, 0)).x - P.x), n = z > 400 ? .22 : .25 + .75*saturate(z*.022);      /* луч виден в воздухе: чем ближе предмет, тем воздуха перед ним меньше; небо светится и само */
    return float4(1 - (1 - c.xyz)*exp(-tex2Dlod(A, float4(uv, 0, 0)).xyz*Q.xyz*Q.w*n), c.w); }
