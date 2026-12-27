/* стенд и искры: точка, развёртка, цвет */
float4 M0 : register(c190); float4 M1 : register(c191); float4 M2 : register(c192); float4 M3 : register(c193);
void main(float3 p : POSITION, float2 uv : TEXCOORD0, float4 c : COLOR0, out float4 o : POSITION, out float4 t0 : TEXCOORD0, out float3 t1 : TEXCOORD1, out float4 co : COLOR0) { float4 q = float4(p, 1); o = float4(dot(q, M0), dot(q, M1), dot(q, M2), dot(q, M3)); t0 = o; t1 = float3(uv, 0); co = c; }
