float4x4 VP : register(c0);
void main(float4 p : POSITION, float2 uv : TEXCOORD0, out float4 o : POSITION, out float2 t : TEXCOORD0, out float4 w : TEXCOORD1, out float3 T : TEXCOORD2, out float3 B : TEXCOORD3, out float3 N : TEXCOORD4) { o = mul(p, VP); t = uv; w = float4(p.xyz, 1); T = float3(1, 0, 0); B = float3(0, 0, 1); N = float3(0, -1, 0); }
