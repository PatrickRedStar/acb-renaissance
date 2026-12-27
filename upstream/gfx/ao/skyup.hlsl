/* купол неба: сверху облака из sky.hlsl, у самого горизонта небо игры, иначе по краю дальней дымки идёт шов. Формула игры — шейдер c1463849 */
sampler2D Cl : register(s0); sampler2D Rm : register(s1); sampler2D Sk : register(s2);
float4 Tod : register(c19); float4 Sd : register(c21); float4 U1 : register(c23); float4 U3 : register(c103); float4 Us : register(c128); float4 Os : register(c129); float4 Si : register(c130); float4 Z : register(c200);
float4 main(float2 t : TEXCOORD0, float3 col : COLOR0, float3 nr : TEXCOORD3, float2 vp : VPOS) : COLOR {
    float y = t.y*16, f = frac(y), r = (y - f)/16; float3 m = lerp(tex2Dlod(Rm, float4(Tod.x, r, 0, 0)).xyz, tex2Dlod(Rm, float4(Tod.x, r + .0625, 0, 0)).xyz, f), b = max(saturate(dot(normalize(nr), -Sd.xyz))*t.y*Si.x*m, m); float4 c = tex2Dlod(Cl, float4(float2(Os.x + t.x, t.y)*Us.xy, 0, 0));
    float3 x = (c.xyz - .5)*U3.w*2 + b; x = lerp(x.yyy, x, U1.w)*U1.xyz*col;
    /* Z.z = 1 только на основном куполе с четвертями. Сдвиг от центра пикселя,
       иначе собственное смещение подвыборки второй раз смещает сетку. */
    float2 fr = frac(vp + .5) - .5;
    float2 uv = (vp + .5 + Z.z*(sign(fr)*(2./3.) - fr))*Z.xy;
    float4 s = tex2Dlod(Sk, float4(uv, 0, 0));
    return float4(lerp(x, s.xyz, s.w*Z.w), c.w); }
