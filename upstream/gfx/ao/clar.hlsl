/* свой проход деталей: объём и чёткость фасадов без прибавки цвета. Две полосы яркости: мелкая (1-3 точки) и средняя (~1% высоты). Соседи с другой глубиной не участвуют, поэтому ореолов вокруг героя нет. s0 кадр, s1 глубина, s2 кадр в четверть (линейный, в альфе расстояние) */
sampler2D C : register(s0); sampler2D D : register(s1); sampler2D Q : register(s2); float4 G : register(c4);      /* G: сила средней, сила мелкой, подъём теней, насыщенность */
float wd(float2 u) { return min(P.y/min(tex2Dlod(D, float4(u, 0, 0)).x - P.x, -1e-6), 9000); }
float lm(float3 c) { return dot(c, float3(.3, .59, .11)); }
float4 main(float2 uv : TEXCOORD0) : COLOR { float4 c = tex2Dlod(C, float4(uv, 0, 0)); float z = wd(uv), l = lm(c.xyz), h = 1/(.03*z + .05); if (z > 2000) return c;
    float a = 0, w = 1e-3; [unroll] for (int i = 0; i < 16; i++) { float2 cs; sincos(i*2.3999632, cs.y, cs.x); float4 q = tex2Dlod(Q, float4(uv + cs*T.zw*(6 + i*2.6), 0, 0)); float k = saturate(1.4 - abs(q.w - z)*h); a += sqrt(max(lm(q.xyz), 0))*k; w += k; }
    float n = 0; [unroll] for (int j = 0; j < 4; j++) { float2 o = float2(j < 2 ? j*2 - 1 : 0, j < 2 ? 0 : j*2 - 5)*T.zw*1.5; n += lm(tex2Dlod(C, float4(uv + o, 0, 0)).xyz); }
    n *= .25; float m = n - lerp(n, a/w, saturate(w*.25)), f = l - n;      /* средняя полоса берётся от местного среднего, а не от точки: иначе она тащит за собой мелкую резкость */ m = m/(1 + abs(m)*4); f = f/(1 + abs(f)*7); float t = l + (m*G.x + f*G.y)*saturate(l*7) + G.z*l*(1 - l)*(1 - l)*(1 - l);
    /* Оставляем запас под свечение и таблицу игры на светлом камне. Сжимаем яркость до отсечки, сохраняя соотношение каналов. */
    float hi = max(t - .72, 0); t = clamp(t - .5*hi*hi, l*.55, 1);
    float3 r = c.xyz*(t/max(l, .004)); r = lerp(lm(r).xxx, r, G.w); return float4(saturate(r), c.w); }
