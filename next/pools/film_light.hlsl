// A three-point horizontal footprint for steep projected edges. The
// clamp keeps a depth discontinuity from sampling a distant surface.
float2 dx = clamp(ddx(u)*0.58, -0.0028, 0.0028);
float3 sceneLight = lerp(tex2Dlod(Cl, float4(saturate(u), 0, 0)).xyz,
    (tex2Dlod(Cl, float4(saturate(u+dx), 0, 0)).xyz
    +tex2Dlod(Cl, float4(saturate(u-dx), 0, 0)).xyz)/2.0,
    foreshorten*.72);
