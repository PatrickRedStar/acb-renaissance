// Local plane experiment. c1..4 project (u,v,1) onto two independent UV pairs.
// Implicit derivatives select the mip for each lookup, including diffuse.
sampler2D normals : register(s0);
sampler2D pigment : register(s1);
float4 ax : register(c1);
float4 ay : register(c2);
float4 bx : register(c3);
float4 by : register(c4);
float4 sun : register(c5);

float4 main(float2 uv : TEXCOORD0) : COLOR0 {
    float3 p = float3(uv, 1.0);
    float2 a = float2(dot(ax.xyz,p), dot(ay.xyz,p));
    float2 b = float2(dot(bx.xyz,p), dot(by.xyz,p));
    float4 packed = (tex2D(normals,a) + tex2D(normals,b)) * 0.5;
    float2 xy = float2(packed.r * packed.a, packed.g) * 2.0 - 1.0;
    float3 n = normalize(float3(xy, sqrt(abs(1.0 - dot(xy,xy)))));
    float4 color = tex2D(pigment,uv);
    float strength = 0.27 + 1.15 * saturate(dot(n,sun.xyz));
    return float4(color.rgb * strength,color.a);
}
