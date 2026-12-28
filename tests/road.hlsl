// Diagnostic PS. Only the base layer mix is modelled. No WIDE detail,
// shadow sampling or parallax, so that subdivision can be isolated.
sampler2D stoneN : register(s0);
sampler2D borderN : register(s1);
sampler2D stoneC : register(s2);
sampler2D borderC : register(s3);
float4 option : register(c1);
float4 settings : register(c2); // gain, bias, scale.xy
float4 sun : register(c3);

float4 main(float2 uv:TEXCOORD0, float2 info:TEXCOORD1, float3 pos:TEXCOORD2,
            float3 t:TEXCOORD3, float3 b:TEXCOORD4, float3 n:TEXCOORD5,
            float4 ao:COLOR0, float4 tint:COLOR1) : COLOR0 {
    float2 other=uv*settings.zw;
    float4 a=tex2D(stoneC,uv), c=tex2D(borderC,other);
    float v=saturate(.5+(1+settings.x)*(info.x-.5)+
                     settings.x*(.5*(c.a-a.a)+settings.y));
    float height=saturate(-pos.z*62.5);
    float4 slopes=lerp(tex2D(stoneN,uv),tex2D(borderN,other),v);
    float2 xy=float2(slopes.r*slopes.a,slopes.g)*2-1;
    float3 material=normalize(t*xy.x-b*xy.y+n*sqrt(saturate(1-dot(xy,xy))));
    float3 colour=lerp(a.rgb,c.rgb,v);
    float light=saturate(dot(material,sun.xyz));
    float3 rgb=saturate(colour*(.38+1.55*light)*(.72+.28*ao.x)*(.75+.25*tint.rgb));
    float lum=dot(rgb,float3(.2126,.7152,.0722));
    float4 result=float4(rgb,1);
    result=option.x==1 ? float4(info,uv*.25+.5) : result;
    result=option.x==2 ? float4(v,height,ao.x,tint.r) : result;
    result=option.x==3 ? float4(1,1,1,1) : result;
    result=option.x==4 ? float4(saturate(2*height),height,height*height*.53,1) : result;
    result=option.x==5 ? float4(lum,1,height,v) : result;
    return result;
}
