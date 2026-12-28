// Worn edge of a hold. The blend is 2*source*target, so .5 changes nothing and darkness stays dark.
float4 weight : register(c0);           // x: strength of this mesh, 0 far away
float4 main(float2 uv : TEXCOORD0) : COLOR {
    float wear = .72 + .28*sin(uv.x*11 + 2.1*sin(uv.x*4.7))*sin(uv.x*29 + uv.y*6);
    float up = uv.y < 1.5 ? saturate(uv.y < .4 ? uv.y*2.5 : (1 - uv.y)*1.6667)*wear*.34 : -saturate(3 - uv.y)*.24;
    return float4((.5*(1 + up*weight.x)).xxx, 1);
}
