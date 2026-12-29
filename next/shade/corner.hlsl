/* тени в углах, второй вариант: видит уступ от пары сантиметров, предмет сверху затеняет сильнее, чем земля снизу.
   c5: xy — куда на экране верх мира, длина — насколько верх сильнее низа; zw — предел тени и на сколько он меньше на солнце */
sampler2D D : register(s0); sampler2D C : register(s1); float4 U : register(c5); float4 S : register(c6); float4 A : register(c7);      /* S: к солнцу в осях камеры, сила; s1 кадр: где уже темно, второй раз не затемняем. A: верх мира в осях камеры и высота глаза над водой: гладь отражает, угловой тени на ней не бывает, вокруг свай висел чёрный дым */
float3 at(float2 uv) { float w = P.y/(tex2Dlod(D, float4(uv, 0, 0)).x - P.x); return float3((uv.x*2 - 1)*T.x*w, (1 - uv.y*2)*T.y*w, w); }
float4 main(float2 uv : TEXCOORD0, float2 vp : VPOS) : COLOR {
    float3 c = at(uv), l = at(uv - float2(T.z, 0)), r = at(uv + float2(T.z, 0)), t = at(uv - float2(0, T.w)), b = at(uv + float2(0, T.w));
    float3 dx = abs(l.z - c.z) < abs(r.z - c.z) ? c - l : r - c, dy = abs(t.z - c.z) < abs(b.z - c.z) ? t - c : c - b, n = normalize(cross(dy, dx));
    float j = frac(52.9829189*frac(dot(vp, float2(.06711056, .00583715)))), j2 = frac(j*7.13 + .37); float2 cs; sincos(j*6.2831853, cs.y, cs.x); float2 o = 0; float eps = .0012*c.z + .003;
#define RING(M, RM, OUT, NEAR) { float px = min(RM*R.z/c.z, R.w), a = 0; [unroll] for (int i = 0; i < M; i++) { float k = (i + .25 + .75*j2)/M; k *= lerp(1, k, NEAR); float3 q = at(saturate(uv + cs*T.zw*(px*k + 1.5))) - c; float vv = dot(q, q), f = saturate(1 - vv/(RM*RM)), s = rsqrt(vv + 1e-6); a += f*saturate((dot(q, n) - eps)*s*1.15 - .12)*(1 + dot(cs, U.xy)); cs = float2(cs.x*-.73737 - cs.y*.67549, cs.x*.67549 - cs.y*.73737); } OUT = a/M; }
    RING(11, R.x, o.x, .7) RING(17, R.y, o.y, 0)      /* малый круг гуще у самой точки: отсюда тёмная линия на стыке */
    float2 e = T.zw*6; float4 q = float4(at(uv - float2(e.x, 0)).z, at(uv + float2(e.x, 0)).z, at(uv - float2(0, e.y)).z, at(uv + float2(0, e.y)).z) - c.z, m = abs(q);
    float4 bp = float4(dot(at(uv - float2(e.x, 0)) - c, n), dot(at(uv + float2(e.x, 0)) - c, n), dot(at(uv - float2(0, e.y)) - c, n), dot(at(uv + float2(0, e.y)) - c, n));
    /* край предмета перед ровной землёй или стеной — не листва: с каждой стороны та же плоскость либо сплошной предмет ближе к глазу, и через 10 точек он ещё там (дальше проба проскакивала стопу). Иначе у силуэта оставалась светлая кайма */
    e *= 1.67; float4 far = float4(dot(at(uv - float2(e.x, 0)) - c, n), dot(at(uv + float2(e.x, 0)) - c, n), dot(at(uv - float2(0, e.y)) - c, n), dot(at(uv + float2(0, e.y)) - c, n));
    float tol = .0015*c.z + .003; float4 k4 = saturate(step(abs(bp), 2.5*tol)*step(-4*tol, far) + step(2.5*tol, bp)*step(.4*bp, far)*step(far, 1.4*bp + .04));      /* допуск на булыжник: при .6*tol рельеф мостовой сходил за листву, и у ступней оставался светлый поясок */
    float2 leaf = 1 - k4.xz*k4.yw;
    float ro = min(abs(q.x + q.y), 2.5*min(m.x, m.y))*leaf.x + min(abs(q.z + q.w), 2.5*min(m.z, m.w))*leaf.y;
    float body = saturate(-(min(max(bp.x, bp.y), 0) + min(max(bp.z, bp.w), 0))/(1.2*T.y*T.w*c.z) - .2);      /* выпуклое тело, а не стена: людям прежняя сила, иначе проваливаются лица */
    ro = saturate(ro/(.009*c.z + .0115) - .4);      /* листва и трава затеняют сами себя */
    float lum = dot(tex2Dlod(C, float4(uv, 0, 0)).xyz, float3(.3, .59, .11)), y = o.y*K.y, x = (o.x*K.x + y*y/(y + (U.z - .82)*5 + 1e-5))*(1 - .97*ro)*(1 - .5*body)*lerp(.15, 1, saturate(2.375 - .45*R.z/(c.z*R.w)));      /* крупный план (метр шире половины кадра) почти в семь раз слабее: на лице были видны тёмные грани модели; днём ровное слабое затенение большого круга гасится: открытые стены и земля остаются светлыми */
    /* днём в глубокой тени предел ниже, чтобы вместе с отсветом giapply (o*r*.4) осталось не меньше .04 + .1*lum: детали там видны. Слабые углы и всё светлее .4 прежние */
    float top = lerp(U.z, min(U.z, saturate(.9 - .04/max(lum, .001))/(1 - .4*lum)), saturate((U.z - .82)/.12));
    float s = 1 - (1 - exp(-x*U.z/max(top, .001)))*top*(1 - U.w*saturate((lum - .42)*2.1));
    /* короткая тень от солнца: 24 шага к нему на 2,2 метра, у точки чаще. Только от того, что ближе 35 см к поверхности: этого карта теней игры не видит, а всё выше рисует она сама, второй силуэт не нужен. Преграда толще полуметра не считается: человек перед стеной не даёт ореола */
    float hit = 0, len = 2.2, up = 9.5*len*dot(n, S.xyz); float3 p = c + n*(.0015*c.z + .003);
    [unroll] for (int g = 0; g < 24; g++) { float k = (g + j2)/24; k = k*(.25 + .75*k); float3 q = p + S.xyz*(k*len); float2 u = float2(.5 + .5*q.x/(T.x*q.z), .5 - .5*q.y/(T.y*q.z)); float h = q.z - at(saturate(u)).z; hit = max(hit, saturate(h/(.0012*c.z + .003) - 1)*saturate(4 - h*8)*saturate(3 - 3*k)*saturate(3.3 - k*up)); }
    hit *= S.w*saturate(dot(n, S.xyz)*5 - .4)*saturate(lum*3.5 - 1.2)*(1 - ro);
    s = lerp(1, s*(1 - hit), max(saturate(abs(dot(c, A.xyz) + A.w)/(.02 + .0015*c.z) - 1), step(dot(n, A.xyz), .9)));
    return float4(1 - s, c.z, 0, 1); }
