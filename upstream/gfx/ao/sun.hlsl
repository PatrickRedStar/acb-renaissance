/* тень солнца взамен четырёх проб игры. Здесь только подготовка, сами пробы собирает sunps.py: у vkd3d на них уходило 14 регистров. Врезается в шейдеры игры (gfx/sun.h), отдельным проходом не рисуется.
   Вход: место точки в осях солнца, метры (z — к солнцу). Ширину полутени даёт карта мягкости s13 (soft.hlsl, раз в кадр): где она ноль — четыре пробы, как у игры.
   c64/c65 края клетки карты, c78..c85 четыре клетки (масштаб, сдвиг), c77.x радиус в точках карты (у персонажей больше). J (c209): размер точки карты мягкости, сила, сдвиг шума; Q (c205): высота камеры к солнцу, допуск, размер карты */
sampler2D M : register(s13); float4 E0 : register(c64); float4 R0 : register(c77); float4 S3 : register(c78); float4 O3 : register(c79); float4 S2 : register(c80); float4 O2 : register(c81); float4 S0 : register(c82); float4 S1 : register(c83); float4 O0 : register(c84); float4 O1 : register(c85); float4 J : register(c209); float4 Q : register(c205);
#define FAR .0117      /* полутень шире 48 точек клетки берём с клетки крупнее: пробы, разбросанные на сотни точек, стоили видеокарте втрое дороже, а вид тот же */
float in_(float2 u, float2 m, float w) { float2 a = min(u, 1 - u) - m; return min(min(a.x, a.y) - E0.x, FAR - w) >= 0; }
float4 main(float3 L : TEXCOORD0, float2 vp : VPOS, out float4 X : COLOR1, out float4 Y : COLOR2, out float4 K : COLOR3) : COLOR0 {      /* проба = B + X*сдвиг.x + Y*сдвиг.y: повёрнутые оси и наклон поверхности внутри. K: наименьший радиус, радиус полутени, масштаб глубины, точка карты в метрах */
    float2 u = (vp + .5)*J.xy, m = tex2Dlod(M, float4(u, 0, 0)).xy; float h = L.z - Q.x, e = abs(h - m.y), k;
    [branch] if (e > Q.y) {      /* край предмета: среднее двух разных поверхностей не годится, берём ближайшую по высоте из четырёх соседних точек */
        float2 c = floor(u*Q.zw - .5) + .5; float2 a = tex2Dlod(M, float4(c/Q.zw, 0, 0)).xy; m = a; e = abs(h - a.y); a = tex2Dlod(M, float4((c + float2(1, 0))/Q.zw, 0, 0)).xy; k = step(abs(h - a.y), e); m = lerp(m, a, k); e = min(e, abs(h - a.y)); a = tex2Dlod(M, float4((c + float2(0, 1))/Q.zw, 0, 0)).xy; k = step(abs(h - a.y), e); m = lerp(m, a, k); e = min(e, abs(h - a.y)); a = tex2Dlod(M, float4((c + 1)/Q.zw, 0, 0)).xy; k = step(abs(h - a.y), e); m = lerp(m, a, k); e = min(e, abs(h - a.y)); m.x *= step(e, Q.y*3); }
    m.x *= J.z; float3 dx = ddx(L), dy = ddy(L); float fp = .35*max(abs(dx.x) + abs(dx.y), abs(dy.x) + abs(dy.y)), nearR = max((R0.x - 1.3)*.01, fp), w = max(m.x, nearR);      /* fp: точка экрана на косой поверхности шире клетки */
    float3 s = S0.xyz, o = O0.xyz; float t = 0; k = in_(L.xy*S1.xy + O1.xy, abs(S1.xy)*w, abs(S1.x)*w); s = lerp(s, S1.xyz, k); o = lerp(o, O1.xyz, k); t = k; k = in_(L.xy*S2.xy + O2.xy, abs(S2.xy)*w, abs(S2.x)*w); s = lerp(s, S2.xyz, k); o = lerp(o, O2.xyz, k); t = lerp(t, 2, k); k = in_(L.xy*S3.xy + O3.xy, abs(S3.xy)*w, abs(S3.x)*w); s = lerp(s, S3.xyz, k); o = lerp(o, O3.xyz, k); t = lerp(t, 3, k);
    float2 b = L.xy*s.xy + o.xy, q = s.xy*float2(.25, 1); float z = L.z*s.z + o.z, tx = 1/(4096*abs(s.x));
    float rn = max(R0.x*tx, nearR);
    /* У дальней клетки нет следующего уровня. У самого края сужаем круг, чтобы
       не читать другую четверть даже при большом fp. Один тексель оставляем фильтру. */
    float room = max(0, min(b.x, 1 - b.x)*4096 - 1)*tx;
    m.x = min(m.x, room); rn = min(rn, room);
    b.x = (clamp(b.x, 1./4096, 1 - 1./4096) + t)*.25;
    float det = dx.x*dy.y - dx.y*dy.x; det = (det < 0 ? -1 : 1)/max(abs(det), 1e-9); float2 g = clamp(float2(dy.y*dx.z - dx.y*dy.z, dx.x*dy.z - dy.x*dx.z)*det, -3, 3);      /* наклон поверхности: иначе широкое размытие затеняет само себя */
    float j = frac(52.9829189*frac(dot(vp, float2(.06711056, .00583715))) + J.w); float2 v; sincos(j*6.2831853, v.y, v.x);
    X = float4(v*q, dot(v, g)*s.z, 0); Y = float4(-v.y*q.x, v.x*q.y, dot(float2(-v.y, v.x), g)*s.z, 0); K = float4(rn, m.x, s.z, tx); return float4(b, z, 0); }
