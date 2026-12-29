sampler2D Al : register(s4);
float4 main(float2 uv : TEXCOORD0) : COLOR {
    return float4(tex2D(Al,uv).rgb,1);
}
