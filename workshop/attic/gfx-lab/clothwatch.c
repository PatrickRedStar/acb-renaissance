// clothwatch СЕКУНД ФАЙЛ — только чтение памяти игры. Следит за точками всех тканей (хвосты, плащи, полы; предмет ткани см. 0xab0f50 в ACBSP.exe) и пишет скачки:
// вершина ушла больше чем на 0,5 м между двумя замерами. Запись: заголовок J и снимок точек до и после. Сборка: gcc -O2 -march=native -o out/clothwatch clothwatch.c
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <unistd.h>
#include <sys/uio.h>
#define NC 256
#define MV 1500
typedef struct { uint32_t obj, pts, nv, tris; double moved; int act; float p[MV][6]; } C;
typedef struct { double t; uint32_t obj, nv, tris, far_, ring, off; float dev, ms; } J;   /* far_ — сколько вершин прыгнуло, ms — от смены кадрового буфера */
static long hw[20], hu[20];   /* по миллисекундам кадра: когда игра меняет точки (hw) и когда отдаёт их видеокарте (hu) */
static C c[NC]; static int nc; static pid_t pid;
static double now(void) { struct timespec a; clock_gettime(CLOCK_REALTIME, &a); return a.tv_sec + a.tv_nsec*1e-9; }
static int rd(uint32_t a, void *d, size_t n) { struct iovec l = { d, n }, r = { (void *)(uintptr_t)a, n }; return process_vm_readv(pid, &l, 1, &r, 1, 0) == (ssize_t)n; }
static void scan(void) {
    static uint32_t b[(1 << 22) + 32]; char s[64], ln[512]; sprintf(s, "/proc/%d/maps", pid); FILE *f = fopen(s, "r"); if (!f) return; static uint8_t live[NC]; memset(live, 0, sizeof live);
    while (fgets(ln, sizeof ln, f)) { unsigned long a, z, ino = 0; char pr[8]; if (sscanf(ln, "%lx-%lx %7s %*s %*s %lu", &a, &z, pr, &ino) < 3 || pr[0] != 'r' || pr[1] != 'w' || pr[3] != 'p' || ino || z > 0x100000000ul) continue;
        for (unsigned long q = a; q < z; q += 1 << 24) { size_t n = z - q; if (n > sizeof b) n = sizeof b; if (!rd(q, b, n)) continue; size_t m = n/4; if (m > (1 << 22)) m = 1 << 22; if (n/4 < 32) continue; if (m > n/4 - 32) m = n/4 - 32;
            for (size_t i = 0; i < m; i++) { uint32_t *w = b + i; if (w[0] != 0x243fa10) continue; uint32_t k = w[25]; if (k < 240 || k > MV*24 || k % 24 || w[30] > 2 || w[31] > 3 || w[22] < 65536 || w[11] < 65536 || w[27] < 65536) continue; uint32_t e[6]; if (!rd(w[11], e, 24) || e[4] != 24 || e[2]*24 != k || e[1] > 5000 || e[1] < 10) continue;
                uint32_t o = q + i*4; int j = 0; while (j < nc && (c[j].obj != o || c[j].pts != w[22] || c[j].nv != e[2])) j++; if (j == nc) { j = 0; while (j < nc && c[j].obj) j++; if (j == NC) continue; if (j == nc) nc++; c[j].obj = o; c[j].pts = w[22]; c[j].nv = e[2]; c[j].tris = e[1]; c[j].act = 0; c[j].moved = 0; rd(w[22], c[j].p, k); } live[j] = 1; } } }
    fclose(f); for (int j = 0; j < nc; j++) if (!live[j]) c[j].obj = 0;
}
int main(int ac, char **av) {
    FILE *g = popen("pgrep -x ACBSP.exe", "r"); if (!g || fscanf(g, "%d", &pid) != 1) { puts("игра закрыта"); return 0; } pclose(g); double T = now() + atof(av[1]), ts = 0, tr = 0, tl = now(); FILE *f = fopen(av[2], "ab"); uint32_t r[2], lr = 9; long n = 0, jn = 0; static float q[MV][6];
    for (;; n++) { double t = now(); if (t > T || !rd(0xace7a50 + 0x374c, r, 8)) break; static uint32_t lo; if (r[1] != lr) lr = r[1], tr = t, lo = 0; int ms = (int)((t - tr)*1e3); if (ms > 19) ms = 19; if (r[0] != lo) hu[ms]++, lo = r[0]; if (t - ts > 15) { scan(); ts = t = now(); int a = 0; for (int i = 0; i < nc; i++) a += c[i].act; int al = 0, na = 0; for (int i = 0; i < nc; i++) if (c[i].obj) { al++; if (!(c[i].p[0][0] == c[i].p[0][0])) na++; } printf("живых тканей %d, движется %d, с нечислами %d, замеров %ld, скачков %ld\n", al, a, na, n, jn); printf("  меняет:"); for (int i = 0; i < 18; i++) printf(" %ld", hw[i]); printf("\n  отдаёт:"); for (int i = 0; i < 18; i++) printf(" %ld", hu[i]); puts(""); memset(hw, 0, sizeof hw); memset(hu, 0, sizeof hu); fflush(stdout); }
        { int a = 0; for (int i = 0; i < nc; i++) a |= c[i].act; usleep(a ? 20 : 400); }
        for (int i = 0; i < nc; i++) { C *o = &c[i]; if (!o->obj || (!o->act && (n + i) % 64)) continue; if (!rd(o->pts, q, o->nv*24)) { o->obj = 0; continue; } float m = 0; uint32_t k = 0; int ch = 0; for (uint32_t v = 0; v < o->nv; v++) { float d = 0; for (int j = 0; j < 3; j++) { float e = fabsf(q[v][j] - o->p[v][j]); if (e > d) d = e; } ch |= d != 0; k += d > .5f; if (d > m) m = d; }   /* нечисла не считаем: у части прохожих ткань в игре навсегда «взорвалась» */
            if (ch) o->moved = t, o->act = 1, hw[ms]++; else if (t - o->moved > 1) o->act = 0; if (k) { J h = { t, o->obj, o->nv, o->tris, k, r[1], r[0], m, (float)((t - tr)*1e3) }; if (jn++ < 6000) { fwrite(&h, sizeof h, 1, f); fwrite(o->p, 24, o->nv, f); fwrite(q, 24, o->nv, f); } } if (ch) memcpy(o->p, q, o->nv*24); } }
    fclose(f); printf("конец: %.0f тыс. замеров/с, скачков %ld\n", n/(now() - tl)/1e3, jn);
}
