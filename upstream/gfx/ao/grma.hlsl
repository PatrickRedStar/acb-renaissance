/* замер оттенка, шаг 1: 8x8 клеток по 36 проб кадра уже с таблицей игры. rgb — цвет, делённый на яркость, a — вес: чёрное и пересветы не считаем */
sampler2D C : register(s0); sampler3D L : register(s1); float4 k0 : register(c0); float4 k1 : register(c1); float4 G : register(c200);
#define LW float3(.2126, .7152, .0722)
float4 main(float2 uv : TEXCOORD0) : COLOR { float4 s = 0; float2 b = floor(uv*8 + .01)/8; [unroll] for (int i = 0; i < 6; i++) [unroll] for (int j = 0; j < 6; j++) { float3 c = tex2Dlod(C, float4(b + float2(i + .5, j + .5)/48, 0, 0)).xyz; c = lerp(c, tex3Dlod(L, float4(c*k0.xyz + k1.xyz, 0)).xyz, G.x); c = lerp(pow((c + .055)/1.055, 2.4), c/12.92, step(c, .04045));
        float y = dot(c, LW), w = saturate((y - .004)*50)*saturate((.9 - y)*5)/(y + .02); s += float4(c*w, w*(y + .02)); } return s/36; }
