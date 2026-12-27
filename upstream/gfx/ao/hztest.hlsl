/* только для стенда: шейдер персонажа с двумя выходами. c0: глубина, прозрачность */
float4 K : register(c0); struct O { float4 a : COLOR0; float4 b : COLOR1; };
O main() { O o; o.a = float4(1, 0, 0, K.y); o.b = float4(K.xxx, K.y); return o; }
