// Diagnostic PS only. The vertex stage and the fitted/legacy mesh use the
// release code. Output G separates a moving boundary from the lit interior.
sampler2D colour : register(s0);
sampler2D slopes : register(s1);
float4 sun : register(c1);
float4 settings : register(c2); // undeformed Z, 1/amplitude, RGB view

float4 main(float2 uv:TEXCOORD0, float3 p:TEXCOORD1, float3 t:TEXCOORD2,
            float3 b:TEXCOORD3, float3 n:TEXCOORD4) : COLOR0 {
    float2 xy=2.0*tex2D(slopes,uv).ag-1.0;
    float z=sqrt(saturate(1.0-dot(xy,xy)));
    float3 face=normalize(n);
    float3 material=normalize(t*xy.x+b*xy.y+n*z);
    float3 albedo=tex2D(colour,uv).rgb;
    float3 rgb=saturate(albedo*(.34+1.23*saturate(dot(material,sun.xyz))));
    float lum=dot(rgb,float3(.2126,.7152,.0722));
    float height=saturate((settings.x-p.z)*settings.y);
    float shape=saturate(.34+.64*dot(face,sun.xyz));
    return lerp(float4(lum,1.0,height,shape),float4(rgb,1.0),settings.z);
}
