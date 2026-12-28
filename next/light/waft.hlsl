// CPU emits clip XY, camera depth, energy and local coordinates in the
// scene quad layout. Preserve camera depth separately from clip depth.
#ifdef WAFT_VS
void main(float4 p : POSITION, float2 uv : TEXCOORD0,
          out float4 clip : POSITION, out float4 shape : TEXCOORD0)
{
    clip = float4(p.xy, 0, 1);
    shape = float4(uv, p.zw);
}
#else
sampler2D sceneZ : register(s0);
float4 projection : register(c0);
float4 lens : register(c1);
float4 emitter : register(c4); // center UV and probe radii
float4 energy : register(c5);  // radiance and emitter depth
float readZ(float2 uv) {
    float z = tex2Dlod(sceneZ,float4(uv,0,0)).x;
    return projection.y / min(z - projection.x,-1e-6);
}
float visible(float2 uv) {
    // At most a few centimetres of slack for source geometry.
    return saturate((readZ(uv) - energy.w + .09) * 8);
}
float4 main(float4 shape : TEXCOORD0, float2 pixel : VPOS) : COLOR {
    // Check both the emitter and the receiving pixel. A lamp behind a
    // corner should not paint motes into the open sky beside the building.
    // A fixed cross lets a straight edge cut two probes for the whole
    // plume at once. Centre the two axes at 22.5 and 112.5 degrees and
    // fan each opposite pair out across the particle's own smooth UVs.
    // Keep probes near the rim to avoid sudden bright flecks in motion.
    // With t = u*u in [0,1], 0 < c <= 1-.68*t. Thus c*c+s*s <=
    // 1-.4764*t+.4624*t*t <= 1. No time or screen jitter.
    float2 c = .93 + .07*float2(shape.y,-shape.x) - .68*shape.xy*shape.xy;
    float2 s = .94*shape.xy;
    float2 x = .9238795*c - .3826834*s;
    float2 y = .3826834*c + .9238795*s;
    float2 dx = emitter.zw * float2(x.x, y.x);
    float2 dy = emitter.zw * float2(-y.y, x.y);
    float sky = .25 * (visible(emitter.xy-dx) + visible(emitter.xy+dx)
                     + visible(emitter.xy-dy) + visible(emitter.xy+dy));
    float scene = readZ((pixel+.5)*lens.zw);
    float front = saturate((scene-shape.z)*9);
    float r = saturate(1-dot(shape.xy,shape.xy));
    // Signed power distinguishes hot rising embers within one draw.
    // The core is pale gold. The tail retains the emitter colour.
    float heat = saturate(-shape.w * 128) * r*r;
    float3 glow = energy.rgb + heat * (energy.rrr - energy.rgb) * float3(0,.66,.28);
    float scatter = r*r*(.5+.5*r)*max(shape.w,-shape.w)*sky*front;
    return float4(glow * scatter,0);
}
#endif
