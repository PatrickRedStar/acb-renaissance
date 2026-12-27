/* ореол одного пламени: мягкий круг вокруг места, где игра рисует огонь. Цвет кадра не смотрим вообще. s0 глубина. O: середина на экране и 1/размах; L: цвет с силой, расстояние до пламени; F: размах самого пламени на экране, запас по глубине */
sampler2D D : register(s0); float4 O : register(c4); float4 L : register(c5); float4 F : register(c6);
float dz(float2 u) { return min(P.y/min(tex2Dlod(D, float4(u, 0, 0)).x - P.x, -1e-6), 9000); }
float4 main(float2 uv : TEXCOORD0, float2 vp : VPOS) : COLOR { float2 p = (uv - O.xy)*O.zw; float r = saturate(1 - dot(p, p)), v = 0, f = r*r*(.18 + .82*exp(-7*(1 - r)));
    [unroll] for (int i = 0; i < 12; i++) { float2 o; sincos(i*2.3999632, o.y, o.x); v += saturate((dz(clamp(O.xy + o*F.xy*sqrt((i + .5)/12), .002, .998)) - L.w)/F.z + 1); }      /* пламя за углом или за спиной — ореола нет, наполовину — половина */
    float n = saturate((dz(uv) - L.w)/F.z + 1);      /* что стоит перед огнём, тем светом не накрывается: туман поверх капюшона */
    return float4(max(L.xyz*(f*v/12*n) + (frac(52.9829189*frac(dot(vp, float2(.06711056, .00583715)))) - .5)/255*step(.002, f*v/12*n), 0), 0); }
