// The matched coverage texture has dry ground above the waterline in V.
// Probe three texels inland at the native 256 level. Retain the original
// alpha mask and bend the water normal only from the wet side.
float inland = saturate(tex2D(Mk, uv - float2(0, 3.0/256.0)).x*1.6 - .45);
float rim = 1 - inland;
float2 up = -float2(ddx(uv.y), ddy(uv.y));
float3 tangent = up.x*ddx(P) + up.y*ddy(P);
tangent *= rsqrt(max(dot(tangent,tangent), 1e-10));
float2 tideA = q + Ey.w*float2(.013,.021);
float2 tideB = q.yx*1.37 - Ey.w*float2(.017,.009);
// Only magnified reflection footprints need coarser normal mips.
float foreshorten = saturate((.30 + dot(E,N))*12.);
float2 rp = tex2Dbias(Nr, float4(tideA,0,.60*foreshorten)).xy
          + tex2Dbias(Nr, float4(tideB,0,.85*foreshorten)).xy - .98;
float roll = B.x * (.48 + .52*inland);
N = normalize(N + float3(rp*roll,0) - tangent*(.009*rim));
