/* тени в углах, второй вариант: видит уступ от пары сантиметров, предмет сверху затеняет сильнее, чем земля снизу.
   Проб столько же, сколько у прежнего ao.hlsl. c5: куда на экране верх мира, длина — насколько верх сильнее низа */
sampler2D D : register(s0); float4 U : register(c5);
float3 at(float2 uv) { float w = P.y/(tex2Dlod(D, float4(uv, 0, 0)).x - P.x); return float3((uv.x*2 - 1)*T.x*w, (1 - uv.y*2)*T.y*w, w); }
float4 main(float2 uv : TEXCOORD0, float2 vp : VPOS) : COLOR {
    float3 c = at(uv), l = at(uv - float2(T.z, 0)), r = at(uv + float2(T.z, 0)), t = at(uv - float2(0, T.w)), b = at(uv + float2(0, T.w));
    float3 dx = abs(l.z - c.z) < abs(r.z - c.z) ? c - l : r - c, dy = abs(t.z - c.z) < abs(b.z - c.z) ? t - c : c - b, n = normalize(cross(dy, dx));
    float j = frac(52.9829189*frac(dot(vp, float2(.06711056, .00583715)))), j2 = frac(j*7.13 + .37); float2 cs; sincos(j*6.2831853, cs.y, cs.x); float2 o = 0; float eps = .0012*c.z + .003;
#define RING(M, RM, OUT) { float px = min(RM*R.z/c.z, R.w), a = 0; [unroll] for (int i = 0; i < M; i++) { float k = (i + .25 + .75*j2)/M; float3 q = at(saturate(uv + cs*T.zw*(px*k + 1.5))) - c; float vv = dot(q, q), f = saturate(1 - vv/(RM*RM)), s = rsqrt(vv + 1e-6); a += f*saturate((dot(q, n) - eps)*s*1.15 - .12)*(1 + dot(cs, U.xy)); cs = float2(cs.x*-.73737 - cs.y*.67549, cs.x*.67549 - cs.y*.73737); } OUT = a/M; }
    RING(11, R.x, o.x) RING(17, R.y, o.y)
    float2 e = T.zw*6; float4 q = float4(at(uv - float2(e.x, 0)).z, at(uv + float2(e.x, 0)).z, at(uv - float2(0, e.y)).z, at(uv + float2(0, e.y)).z) - c.z, m = abs(q);
    float ro = min(abs(q.x + q.y), 2.5*min(m.x, m.y)) + min(abs(q.z + q.w), 2.5*min(m.z, m.w));
    ro = saturate(ro/(.012*c.z + .015) - .6);      /* листва и трава затеняют сами себя */
    float s = (o.x*K.x + o.y*K.y)*(1 - .84*ro); return float4(1 - exp(-s), c.z, 0, 1); }
