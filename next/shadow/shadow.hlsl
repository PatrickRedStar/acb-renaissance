/* Предмет в карту теней солнца: только глубина. c0..c3 сетка -> клетка карты, c4: x и y — масштаб места без W и с W (SHORT4), z — масштаб UV. */
#ifdef VERTEX
float4 R0 : register(c0); float4 R1 : register(c1); float4 R2 : register(c2); float4 R3 : register(c3); float4 K : register(c4);
void main(float4 p : POSITION, float2 t : TEXCOORD0, out float4 o : POSITION, out float2 u : TEXCOORD0) {
    float4 q = float4(p.xyz*(K.x + abs(p.w)*K.y), 1); o = float4(dot(q, R0), dot(q, R1), dot(q, R2), dot(q, R3)); u = t*K.z; }
#else
sampler2D C : register(s0); float4 K : register(c0);      /* K.x: порог альфы */
float4 main(float2 u : TEXCOORD0) : COLOR0 {
#ifdef LEAF
    clip(tex2D(C, u).w - K.x);
#endif
    return 0; }
#endif
