// Diagnostic wall behind the unmodified INTZ particle pass. The local
// position is measured in scene units. Both variants see identical light.
sampler2D albedo : register(s0);
sampler2D normalMap : register(s1);
float4 wall : register(c2); // screen XY scale and world XY offset
float4 mode : register(c3); // AG, mip, foreground, emitter strength
float4 main(float2 st : TEXCOORD0) : COLOR0 {
    float2 pos = (st-.5)*wall.xy + wall.zw;
    float4 uv = float4(.507+pos.x*.34,.471-pos.y*.34,0,mode.y);
    float3 c = tex2Dlod(albedo,uv).rgb;
    float4 code = tex2Dlod(normalMap,uv);
    float2 xy = lerp(code.rg,code.ag,mode.x)*2.-1.;
    float3 n = float3(xy,sqrt(saturate(1.-dot(xy,xy))));
    float3 toLight = float3(-pos.x,-pos.y,.67);
    float inv = 1./dot(toLight,toLight);
    float light = saturate(dot(n,toLight*sqrt(inv)));
    float3 ambient = float3(.19,.235,.32)*(.76+.24*n.z);
    float3 lamp = float3(1.,.51,.19)*(mode.w*inv*(.13+light)*.75);
    float3 back = c*(ambient+lamp);
    float3 front = c*(ambient+float3(.08,.044,.02));
    return float4(lerp(back,front,mode.z),.64);
}
