// Synthetic response. RGB reports luminance of the diffuse part, the
// direct highlight, and their sum. Both s1 and s2 use the same BC1 colour.
sampler2D normals : register(s0);
sampler2D pigment : register(s1);
sampler2D gloss : register(s2);
float4 lod : register(c0);
float4 ax : register(c1);
float4 ay : register(c2);
float4 bx : register(c3);
float4 by : register(c4);
float4 light : register(c5);
float4 camera : register(c6);
float4 bias : register(c7);
float4 main(float2 uv : TEXCOORD0) : COLOR0 {
    float3 p = float3(uv, 1.0);
    float2 a = float2(dot(ax.xyz,p), dot(ay.xyz,p));
    float2 b = float2(dot(bx.xyz,p), dot(by.xyz,p));
    float4 packed = (tex2Dlod(normals,float4(a,0,lod.x)) +
                     tex2Dlod(normals,float4(b,0,max(lod.x+bias.x,0.0)))) * 0.5;
    float2 xy = float2(packed.r * packed.a, packed.g) * 2.0 - 1.0;
    float3 n = normalize(float3(xy, sqrt(abs(1.0 - dot(xy,xy)))));
    float3 albedo = tex2Dlod(pigment,float4(uv,0,lod.x)).rgb;
    float3 tint = tex2Dlod(gloss,float4(uv,0,lod.x)).rgb;
    float3 l = light.xyz;
    float3 v = camera.xyz;
    float3 r = 2.0 * dot(n,l) * n - l;
    float pwr = pow(saturate(dot(r,v)),camera.w);
    float f = abs(1.0 - dot(v,n));
    float fresnel = lerp(light.w,1.0,f*f*f*f*f);
    float3 spec = tint * pwr * fresnel * saturate((l.z+0.05)*50.0);
    float3 diffuse = albedo * (0.27 + 1.15 * saturate(dot(n,l)));
    float3 y = float3(54.0,183.0,19.0) / 256.0;
    float3 channels = float3(dot(y,saturate(diffuse)),dot(y,saturate(spec)),
                             dot(y,saturate(diffuse+spec)));
    return float4(lerp(channels,saturate(diffuse+spec),bias.y),1.0);
}
