/* сглаживание по времени: прошлый кадр переносится на новое место по глубине и движению камеры и подмешивается только там, где много мелких деталей. s0 кадр, s1 глубина, s2 прошлый итог (в альфе расстояние) */
sampler2D C : register(s0); sampler2D D : register(s1); sampler2D H : register(s2);
float4 A0 : register(c4); float4 A1 : register(c5); float4 A2 : register(c6);      /* прошлые x, y, w = w*(A.xyz . (nx, ny, 1)) + A.w */
float4 Q : register(c7);      /* наибольшая доля прошлого, запас рамки цвета, контраст полной силы, прошлый кадр годен */
#ifdef NEAR
float4 Nh : register(c8); float4 Nk : register(c9);      /* направление на героя в осях камеры, до какого пути там прозрачны ветки; край просвета по тангенсу^2, граница у самой камеры */
#endif
float wd(float2 u) { return min(P.y/min(tex2Dlod(D, float4(u, 0, 0)).x - P.x, -1e-6), 9000); }
float3 yc(float3 c) { return float3(dot(c, float3(.25, .5, .25)), dot(c, float3(.5, 0, -.5)), dot(c, float3(-.25, .5, -.25))); }
float3 rg(float3 c) { float t = c.x - c.z; return float3(t + c.y, c.x + c.z, t - c.y); }
float4 main(float2 uv : TEXCOORD0) : COLOR {
    float2 e = T.zw; float4 c0 = tex2Dlod(C, float4(uv, 0, 0)); float3 c = yc(c0.xyz), n0 = yc(tex2Dlod(C, float4(uv - float2(0, e.y), 0, 0)).xyz), n1 = yc(tex2Dlod(C, float4(uv + float2(0, e.y), 0, 0)).xyz), n2 = yc(tex2Dlod(C, float4(uv - float2(e.x, 0), 0, 0)).xyz), n3 = yc(tex2Dlod(C, float4(uv + float2(e.x, 0), 0, 0)).xyz);
    float3 m0 = yc(tex2Dlod(C, float4(uv - e, 0, 0)).xyz), m1 = yc(tex2Dlod(C, float4(uv + e, 0, 0)).xyz), m2 = yc(tex2Dlod(C, float4(uv + float2(e.x, -e.y), 0, 0)).xyz), m3 = yc(tex2Dlod(C, float4(uv + float2(-e.x, e.y), 0, 0)).xyz);
    float3 s = c + n0 + n1 + n2 + n3 + m0 + m1 + m2 + m3, q = c*c + n0*n0 + n1*n1 + n2*n2 + n3*n3 + m0*m0 + m1*m1 + m2*m2 + m3*m3, av = s/9, sd = sqrt(max(q/9 - av*av, 0));
#ifdef NEAR   /* листва у камеры растворена узором (fade.h). Где он есть, берём среднее 3x3: получается ровная прозрачность. Узор узнаём по глубине: близкие точки стоят поодиночке, у них с боков даль; у края сплошного предмета такого не бывает */
    { float3 v = float3((uv*float2(2, -2) + float2(-1, 1))*T.xy, 1); float ln = length(v), cs = dot(v, Nh.xyz)/ln, z = (cs > 0 && 1 - cs*cs < Nk.x*cs*cs ? max((Nh.w + 1./3.)/max(cs, .01), Nk.y) : Nk.y)/ln, nn = 0, fl = 0;
      /* Пять бит на строку. У прута или каната строки одинаковы либо сдвинуты на пиксель. */
      float prev = 0, irregular = 0;
      [unroll] for (int y = -2; y < 3; y++) {
          float p = 0, row = 0;
          [unroll] for (int x = -2; x < 3; x++) { float q = step(wd(uv + float2(x, y)*e), z); nn += q; row = row*2 + q; if (x > -2) fl += abs(q - p); p = q; }
          if (y > -2) {
              float left = abs(floor(row*.5) - 16*frac(prev/16));
              float right = abs(floor(prev*.5) - 16*frac(row/16));
              irregular += min(abs(row - prev), min(left, right));
          }
          prev = row;
      }
      float count = min(nn, 25 - nn), pattern = saturate(irregular)*step(2, count);
      c = lerp(c, av, pattern*saturate((fl/max(count, 1) - 1.1)*2.5)); }
#endif
    float3 lo = min(c, min(min(min(n0, n1), min(n2, n3)), min(min(m0, m1), min(m2, m3)))), hi = max(c, max(max(max(n0, n1), max(n2, n3)), max(max(m0, m1), max(m2, m3))));
    float w0 = wd(uv), w = w0, t; float2 b = 0; t = wd(uv - e); if (t < w) { w = t; b = -e; } t = wd(uv + e); if (t < w) { w = t; b = e; } t = wd(uv + float2(e.x, -e.y)); if (t < w) { w = t; b = float2(e.x, -e.y); } t = wd(uv + float2(-e.x, e.y)); if (t < w) { w = t; b = float2(-e.x, e.y); }
    float2 u = uv + b; float3 n = float3(u.x*2 - 1, 1 - u.y*2, 1); float3 r = float3(dot(A0.xyz, n), dot(A1.xyz, n), dot(A2.xyz, n))*w + float3(A0.w, A1.w, A2.w); float rz = max(r.z, .05); float2 h = float2(.5 + .5*r.x/rz, .5 - .5*r.y/rz) - b; float gw = tex2Dlod(H, float4(h, 0, 0)).w, sw = tex2Dlod(H, float4(uv, 0, 0)).w;
    if (abs(w - sw) + .02 + .004*w < abs(r.z - gw)) { h = uv; r.z = w; }      /* бежит вместе с камерой (герой, конь): на экране он стоит на месте */
    float2 v = abs(h - .5);
    float2 x = h/e - .5, f = frac(x), p = (floor(x) + .5)*e, w0_ = f*(-.5 + f*(1 - .5*f)), w1 = 1 + f*f*(-2.5 + 1.5*f), w2 = f*(.5 + f*(2 - 1.5*f)), w3 = f*f*(-.5 + .5*f), w12 = w1 + w2, p12 = p + e*w2/w12, p0 = p - e, p3 = p + 2*e;
    float4 hh = tex2Dlod(H, float4(p12, 0, 0)); float k = w12.x*w12.y; float3 o = hh.xyz*k; float ks = k;
    k = w12.x*w0_.y; o += tex2Dlod(H, float4(p12.x, p0.y, 0, 0)).xyz*k; ks += k; k = w12.x*w3.y; o += tex2Dlod(H, float4(p12.x, p3.y, 0, 0)).xyz*k; ks += k;
    k = w0_.x*w12.y; o += tex2Dlod(H, float4(p0.x, p12.y, 0, 0)).xyz*k; ks += k; k = w3.x*w12.y; o += tex2Dlod(H, float4(p3.x, p12.y, 0, 0)).xyz*k; ks += k; o = yc(o/ks);
    lo = max(lo, av - sd*Q.y); hi = min(hi, av + sd*Q.y); lo = min(lo, c); hi = max(hi, c); float3 cl = clamp(o, lo, hi);
    float a = Q.x*saturate(sd.x/Q.z)*Q.w; if (v.x > .5 || v.y > .5 || r.z < .05) a = 0; a *= saturate(3 - abs(r.z - hh.w)/(.04*r.z + .06)); a *= saturate(1.6 - 4*abs(o.x - cl.x)/(hi.x - lo.x + .02));
    return float4(rg(lerp(c, cl, a)), w); }
