float4x4 VP : register(c0); float4 Sx : register(c4); float4 Sy : register(c5); float4 Sz : register(c6);      /* стенд мягкой тени: Sx, Sy, Sz — оси солнца */
void main(float4 p : POSITION, float3 n : NORMAL, out float4 o : POSITION, out float3 l : TEXCOORD0, out float4 c : TEXCOORD1) { p.w = 1; o = mul(p, VP); l = float3(dot(p, Sx), dot(p, Sy), dot(p, Sz));
#ifdef DZ
    l = float3(o.z, o.w, 0);
#endif
    float k = saturate(dot(n, Sz.xyz)); float2 q = frac(p.xy*.5); c = float4(float3(1, .93, .8)*k*.8, .3 + .1*n.z); }
