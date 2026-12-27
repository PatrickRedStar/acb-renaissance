/* карта мягкости теней солнца, раз в кадр, вчетверо меньше экрана по стороне: x — радиус размытия в метрах, y — высота точки к солнцу от камеры (по ней шейдер узнаёт, что это тот же предмет).
   Карта теней игры отвечает только «закрыто / открыто» на заданной глубине. Поэтому на восьми уровнях от 0,26 до 29 м спрашиваем, проходит ли здесь край тени от предмета не ближе этого уровня; самый дальний найденный задаёт ширину полутени. Где вокруг всё закрыто или всё открыто, полутени нет — ноль, и шейдеры берут четыре пробы, как у игры.
   s0 глубина игры z/w, s1 карта теней. X,Y,Z,W4: место в осях солнца = z*(x*X + y*Y + Z) + W4. E0 край клетки карты, S/O четыре клетки. J: сдвиг узора, высота камеры к солнцу */
sampler2D D : register(s0); sampler3D H : register(s1);      /* на деле плоская: build.sh меняет вид в готовом коде. Иначе vkd3d выбрасывает из координаты глубину для сравнения */
float4 X : register(c4); float4 Y : register(c5); float4 Z : register(c6); float4 W4 : register(c7); float4 E0 : register(c8); float4 S0 : register(c9); float4 S1 : register(c10); float4 S2 : register(c11); float4 S3 : register(c12); float4 O0 : register(c13); float4 O1 : register(c14); float4 O2 : register(c15); float4 O3 : register(c16); float4 J : register(c17);
#define TAN .006      /* настоящее солнце .0047, в дымке край чуть мягче. Читает и sunps.py */
#define RMAX .35
float in_(float2 u, float2 m) { float2 a = min(u, 1 - u) - m; return min(a.x, a.y) >= E0.x; }
float4 main(float2 uv : TEXCOORD0, float2 vp : VPOS) : COLOR0 {
    float z = P.y/min(tex2Dlod(D, float4(uv, 0, 0)).x - P.x, -1e-6); float2 n = uv*float2(2, -2) + float2(-1, 1); float3 L = z*(n.x*X.xyz + n.y*Y.xyz + Z.xyz) + W4.xyz;
    float3 s = S0.xyz, o = O0.xyz; float t = 0, k = in_(L.xy*S1.xy + O1.xy, abs(S1.xy)*RMAX); s = lerp(s, S1.xyz, k); o = lerp(o, O1.xyz, k); t = k; k = in_(L.xy*S2.xy + O2.xy, abs(S2.xy)*RMAX); s = lerp(s, S2.xyz, k); o = lerp(o, O2.xyz, k); t = lerp(t, 2, k); k = in_(L.xy*S3.xy + O3.xy, abs(S3.xy)*RMAX); s = lerp(s, S3.xyz, k); o = lerp(o, O3.xyz, k); t = lerp(t, 3, k);
    float2 b = L.xy*s.xy + o.xy, q = s.xy*float2(.25, 1); /* За краем S0 соседствует S1. Не зацепить её и крайними пробами поиска. */
    float pad = RMAX*abs(s.x) + 2./4096;
    b.x = (clamp(b.x, pad, 1 - pad) + t)*.25; float zz = L.z*s.z + o.z, tx = 1/(4096*abs(s.x)), j = frac(52.9829189*frac(dot(vp, float2(.06711056, .00583715))) + J.x), sp = pow(1.8, frac(j*5.37) - .5)*.35, E = 0;
    /* на каждом уровне свой круг проб шириной с полутень от предмета на этой высоте. Часть закрыта — здесь его край, берём самый высокий. Закрыто всё — сплошная тень, края под ней уже не важны */
    [unroll] for (int l = 0; l < 8; l++) { float d = sp*pow(1.8, l), R = d*TAN*1.72 + tx*1.5, c = 0; [unroll] for (int i = 0; i < 6; i++) { float2 v; sincos((j + l*.0773 + i/6.)*6.2831853, v.y, v.x); c += tex3Dlod(H, float4(b + v*R*q, zz + d*s.z, 0)).x; } E = c <= .5 ? 0 : c < 5.5 ? d : E; }
    /* в глубине тени дома круг иногда задевает только его крышу. Если внизу вокруг всё закрыто, это не край */
    float r = min(E*1.32*TAN, RMAX), a = 0; [unroll] for (int m = 0; m < 8; m++) { float2 v; sincos((j + m*.125)*6.2831853, v.y, v.x); a += tex3Dlod(H, float4(b + v*(r*1.3 + tx*1.5)*q, zz + sp*s.z, 0)).x; }
    return float4(z < 300 && a > .5 ? r : 0, clamp(L.z - J.y, -400, 400), 0, 1); }
