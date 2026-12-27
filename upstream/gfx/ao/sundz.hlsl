/* стенд: глубина z/w в R32F, как её пишет игра */
float4 main(float3 l : TEXCOORD0) : COLOR { return l.x/l.y; }
