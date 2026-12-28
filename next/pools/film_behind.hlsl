// Nothing found: take the colour of what the ray went behind, unless it ends in open sky inside the frame.
float3 last = S + D*60; float2 lu = UV(last), le = min(lu, 1 - lu);
if (tb > 1e5 && !(last.z > .1 && min(le.x, le.y) > 0 && dep(saturate(lu)) > 400)) tb = behind;
// The steps grow by 1.28 and end metres apart: halve the last one, or edges come out in teeth as wide as a step.
// On a surface the place lies between the two ends; at a jump in depth it is always the thing in front.
if (tb < 1e5) { float lo = tb/1.28, hi = tb*1.28, dl = -1, dh = 1;
    [unroll] for (int n = 0; n < 6; n++) { float mid = .5*(lo + hi); float3 g = S + D*mid; float dm = g.z - dep(saturate(UV(g))); if (dm > .01 + .002*g.z) { hi = mid; dh = dm; } else { lo = mid; dl = dm; } }
    tb = dh - dl < .05*hi ? lerp(lo, hi, saturate(-dl/max(dh - dl, 1e-4))) : hi*1.02; }
