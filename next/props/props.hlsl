// Пара к вершинному шейдеру стен 4d76bef0. Собирается python3 next/props/apply.py --code.
#ifdef SHADE
// Мягкое пятно: uv от -1 до 1, сила в альфе вершины. Смешивание оставляет от фона 1 - a.
float4 main(float2 uv : TEXCOORD0, float4 c : COLOR1) : COLOR {
    float a = saturate(1.35*(1 - dot(uv, uv)));
    return float4(0, 0, 0, c.a*a*a);
}
#else
// Стекло фонаря светит само. Туман и вторая цель как у шейдера стены.
float4 glow : register(c0);
float4 eye : register(c12);
float4 fog : register(c16);
float4 fogK : register(c17);
void main(float2 uv : TEXCOORD0, float4 zw : COLOR0, float4 c : COLOR1, float3 p : TEXCOORD1, out float4 o : COLOR0, out float4 z : COLOR1) {
    float2 q = float2(frac(uv.x) - .5, uv.y - .6);
    float hot = saturate(1 - dot(q, q)*float(3.2));
    float3 rgb = saturate(c.rgb*glow.x*(.55 + .75*hot*hot));
    float f = saturate((distance(eye.xyz, p) - fogK.x)*fogK.y)*fogK.z;
    o = float4(lerp(rgb, fog.rgb, f), 1);
    z = float4((zw.z/zw.w).xxx, 1);
}
#endif
