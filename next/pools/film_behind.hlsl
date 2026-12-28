// Nothing found: take the colour of what the ray went behind, unless it ends in open sky inside the frame.
float3 last = S + D*60; float2 lu = UV(last), le = min(lu, 1 - lu);
if (tb > 1e5 && !(last.z > .1 && min(le.x, le.y) > 0 && dep(saturate(lu)) > 400)) tb = behind;
