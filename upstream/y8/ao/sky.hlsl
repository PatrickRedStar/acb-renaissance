/* небо с объёмными облаками: луч -> воздух (градиент, ореол солнца) -> слой 1,3–3 км, 24 шага, 3 пробы к солнцу. Рисуется в свою цель меньше экрана, накапливается по времени, купол берёт готовое (skyup.hlsl). Проверка вида без игры: ai_textures/sky.py
   A,B,C: луч = A + x*B + y*C в мире; A.w сдвиг сетки. S: к солнцу, w покрытие. Цвета считает sky.h по времени суток. M: прошлый кадр, Kh.x доля нового */
sampler3D V : register(s0); sampler2D H : register(s1);
float4 A : register(c4); float4 B : register(c5); float4 C : register(c6); float4 S : register(c7); float4 Zn : register(c8); float4 Hz : register(c9); float4 Gl : register(c10); float4 Tp : register(c11); float4 Bt : register(c12); float4 Su : register(c13); float4 W : register(c14); float4 M0 : register(c15); float4 M1 : register(c16); float4 M2 : register(c17); float4 Kh : register(c18);
#define H0 1.3
#define HT 1.7
#define RE 6371.
/* VOL1. Крупная форма в L, выпуклые клубы в A. */
#define SCALE 7.5
float puff(float3 p) {
    float2 v = tex3Dlod(V, float4(p, 0)).xw;
    return v.x + (v.y - .5)*.42;
}
float4 main(float2 uv : TEXCOORD0) : COLOR { float2 n = uv*float2(2, -2) + float2(-1, 1); float3 v = normalize(A.xyz + n.x*B.xyz + n.y*C.xyz); float z = max(v.z, .012), mu = dot(v, S.xyz), g = max(mu, 0);
    float t = 1 - max(v.z, 0); t *= t; t *= t; float3 hor = lerp(Hz.xyz, float3(.93, .68, .46), Hz.w*saturate(.55 + .45*mu)), base = lerp(Zn.xyz, hor, t); float g8 = g*g; g8 *= g8; g8 *= g8; float g64 = g8*g8; g64 *= g64; g64 *= g64; base += Gl.xyz*((g8*.16 + g64*.22)*Gl.w);
    float rz = RE*z, a0 = sqrt(rz*rz + 2*RE*H0 + H0*H0) - rz, a1 = sqrt(rz*rz + 2*RE*(H0 + HT) + (H0 + HT)*(H0 + HT)) - rz, dt = min(a1 - a0, 9)/24; float2 px = uv*W.zw; float j = frac(52.9829189*frac(dot(px, float2(.06711056, .00583715))) + A.w), cu = (1 - z*z)/(2*RE);
    float x = 1.5184 - 1.44*mu, y = 1.0324 + .36*mu, ph = min(max(.089*rsqrt(x)/x, .26612*rsqrt(y)/y) + .10, 1.25);
    float4 dist = float4(0, .09, .29, .72), dz = S.z*dist;
    float3 s1 = S.xyz*(dist.y/SCALE), s2 = S.xyz*(dist.z/SCALE), s3 = S.xyz*(dist.w/SCALE);
    float T = 1, ds = 0, ws = .0001; float3 L = 0;
    [unroll] for (int i = 0; i < 24; i++) {
        float r = a0 + (i + j)*dt; float3 p = v*r; p.z += r*r*cu; p.xy += W.xy;
        float h = (p.z - H0)/HT, c = S.w + (tex3Dlod(V, float4(p.xy/31, .37, 0)).x - .55)*.54;
        /* Один изгиб для контура и его тени. Два масштаба завитков, без дополнительных чтений. */
        float2 w = tex3Dlod(V, float4(p/2.15, 0)).xw*.65 + tex3Dlod(V, float4(p/.59, 0)).xw*.35 - .5;
        p += float3(w.x*.15, w.y*.15, (w.x - w.y)*.09);
        /* x — точка луча, yzw — три пробы той же формы к солнцу. */
        float4 ht = (p.z - H0 + dz)/HT;
        float3 u = p/SCALE;
        float4 raw = float4(puff(u), puff(u + s1), puff(u + s2), puff(u + s3));
        float4 f = saturate(ht*8)*sqrt(saturate((1 - ht)*1.52));
        float4 den = saturate((raw*f - 1 + c)/max(c, .05));
        float d = saturate((den.x - (.5 - w.y)*.51*(1 - den.x))*2.85);
        float o = max(dot(den.yzw, float3(.115, .255, .53)) + w.y*.215 - .135, 0);
        float be = max(exp(-15*o), exp(-3*o)*.42), pw = 1 - exp(-7.6*d - .25)*.75;
        float a = (1 - exp(-16*d*dt))*T;
        L += (Su.xyz*(be*pw*ph*7.1) + lerp(Bt.xyz, Tp.xyz, saturate(h))*.74)*a;
        ds += r*a; ws += a; T -= a;
    }
    /* На солнечной стороне экспонента сводила разные плотности к одному белому.
       Сжимаем только избыток света в облаке, до смешивания с чистым небом. */
    float3 light = L/ws, hi = max(light - 1, 0);
    L = 1 - exp(-1.25*(min(light, 1) + hi/(1 + .58*hi)));
    float al = 1 - T; float hz = exp(-ds/(ws*25))*smoothstep(.012, .09, v.z); base = lerp(base, lerp(base, L, hz), al);
    float3 q = float3(dot(M0.xyz, v), dot(M1.xyz, v), dot(M2.xyz, v)); float2 u = q.xy/max(q.z, 1e-4)*float2(.5, -.5) + .5, k2 = abs(u - .5); float4 old = tex2Dlod(H, float4(u, 0, 0)); float ok = step(max(k2.x, k2.y), .5)*step(1e-3, q.z)*step(.001, old.w);
    /* До 1 — прежняя доля купола. Выше 1 — непрозрачность облака для звёзд.
       В сумерках тёмная туча бывает одного цвета с ясным небом. */
    float mixK = lerp(1, Kh.x, ok), cloud = lerp(saturate(old.w - 1), al, mixK);
    return float4(lerp(old.xyz, base, mixK), max(smoothstep(-.005, .10, v.z), .002) + smoothstep(.10, .12, v.z)*cloud); }
