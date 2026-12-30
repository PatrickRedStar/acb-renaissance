/* проверка taMat: точка мира -> нынешний экран -> прошлый экран, против прямого расчёта */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
FUNC
int main(void) { double worst = 0; for (int n = 0; n < 20000; n++) { float M[12], P[12], o[12]; for (int m = 0; m < 2; m++) { double a = n*.37 + m*.01, b = .2*sin(n) + m*.005, e[3] = { 600 + n%900 + m*.05, -800 + n%700, 12 + m*.02 }, f[3] = { cos(a)*cos(b), sin(a)*cos(b), sin(b) }, r[3] = { sin(a), -cos(a), 0 }, u[3] = { r[1]*f[2] - r[2]*f[1], r[2]*f[0] - r[0]*f[2], r[0]*f[1] - r[1]*f[0] }; float *q = m ? P : M; for (int i = 0; i < 3; i++) { q[i] = r[i]/.9; q[4+i] = u[i]/.5; q[8+i] = f[i]; } for (int i = 0; i < 3; i++) q[4*i+3] = -(q[4*i]*e[0] + q[4*i+1]*e[1] + q[4*i+2]*e[2]);
        if (m) { if (!taMat(M, P, o)) { puts("провал: вырождена"); return 1; } double w = 2 + n%40, nx = .7*sin(n*1.3), ny = .7*cos(n*.7), p[3]; for (int i = 0; i < 3; i++) p[i] = 600 + 0*i; e[0] -= .05; e[2] -= .02; double a0 = n*.37, b0 = .2*sin(n), f0[3] = { cos(a0)*cos(b0), sin(a0)*cos(b0), sin(b0) }, r0[3] = { sin(a0), -cos(a0), 0 }, u0[3] = { r0[1]*f0[2] - r0[2]*f0[1], r0[2]*f0[0] - r0[0]*f0[2], r0[0]*f0[1] - r0[1]*f0[0] }; for (int i = 0; i < 3; i++) p[i] = e[i] + w*(f0[i] + nx*.9*r0[i] + ny*.5*u0[i]);
            double t[3], g[3]; for (int i = 0; i < 3; i++) { t[i] = P[4*i]*p[0] + P[4*i+1]*p[1] + P[4*i+2]*p[2] + P[4*i+3]; g[i] = w*(o[4*i]*nx + o[4*i+1]*ny + o[4*i+2]) + o[4*i+3]; } double dx = fabs(t[0]/t[2] - g[0]/g[2])*1280, dy = fabs(t[1]/t[2] - g[1]/g[2])*720; if (dx > worst) worst = dx; if (dy > worst) worst = dy; } } }
    printf("taMat: худшая ошибка %.4f точки -> %s\n", worst, worst < .1 ? "верно" : "провал"); return worst >= .1; }
