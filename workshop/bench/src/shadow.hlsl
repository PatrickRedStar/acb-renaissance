float4 c0:register(c0); float4 c1:register(c1); float4 c2:register(c2);
void vs(float4 p:POSITION,out float4 o:POSITION,out float z:TEXCOORD0) { float4 q=float4(p.xyz*(abs(p.w)*3.81481368e-6),1); o=float4(dot(q,c0),dot(q,c1),dot(q,c2),1); z=o.z; }
float4 ps(float z:TEXCOORD0):COLOR { return z; }
