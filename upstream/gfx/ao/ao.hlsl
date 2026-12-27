sampler2D D : register(s0);
float3 at(float2 uv) { float w = P.y/(tex2Dlod(D, float4(uv, 0, 0)).x - P.x); return float3((uv.x*2 - 1)*T.x*w, (1 - uv.y*2)*T.y*w, w); }
float4 main(float2 uv : TEXCOORD0, float2 vp : VPOS) : COLOR {
    float3 c = at(uv), l = at(uv - float2(T.z, 0)), r = at(uv + float2(T.z, 0)), t = at(uv - float2(0, T.w)), b = at(uv + float2(0, T.w));
    float3 dx = abs(l.z - c.z) < abs(r.z - c.z) ? c - l : r - c, dy = abs(t.z - c.z) < abs(b.z - c.z) ? t - c : c - b, n = normalize(cross(dy, dx));      /* из двух соседей берём того, что на той же поверхности */
    float j = frac(52.9829189*frac(dot(vp, float2(.06711056, .00583715)))), j2 = frac(j*7.13 + .37); float2 cs; sincos(j*6.2831853, cs.y, cs.x); float2 o = 0; float eps = .004*c.z + .012;
#define RING(M, RM, OUT) { float px = min(RM*R.z/c.z, R.w), a = 0; [unroll] for (int i = 0; i < M; i++) { float k = (i + .25 + .75*j2)/M; float3 q = at(uv + cs*T.zw*(px*k + 1.5)) - c; float vv = dot(q, q), f = saturate(1 - vv/(RM*RM)); a += f*saturate((dot(q, n) - eps)/sqrt(vv + 1e-5) - .06); cs = float2(cs.x*-.73737 - cs.y*.67549, cs.x*.67549 - cs.y*.73737); } OUT = a/M; }
    RING(10, R.x, o.x) RING(18, R.y, o.y)
    float2 e = T.zw*6; float4 q = float4(at(uv - float2(e.x, 0)).z, at(uv + float2(e.x, 0)).z, at(uv - float2(0, e.y)).z, at(uv + float2(0, e.y)).z) - c.z, m = abs(q);
    float ro = min(abs(q.x + q.y), 2.5*min(m.x, m.y)) + min(abs(q.z + q.w), 2.5*min(m.z, m.w));      /* у чистого края хотя бы с одной стороны та же поверхность — это не листва */
    ro = saturate(ro/(.012*c.z + .015) - .35);      /* рваная глубина — трава и листва: они и так затеняют сами себя */
    return float4(saturate((o.x*K.x + o.y*K.y)*(1 - .84*ro)), c.z, 0, 1); }
