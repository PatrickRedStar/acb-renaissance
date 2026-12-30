// ringwatch СЕКУНД ПАПКА — только чтение памяти игры. Что игра отдаёт видеокарте как точки тканей: три буфера по 4 МБ, меняются каждый кадр (предмет рисования 0xace7a50: +0x3740 буферы, +0x374c смещение, +0x3750 номер).
// Один поток ловит каждую выдачу места, второй после кадра читает весь буфер, делит на ткани и пишет в ПАПКА/bad.bin кадр, где ткань растянута (больше 5 м, хотя в соседних кадрах — нет). Сборка: gcc -O2 -march=native -pthread
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <fcntl.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/uio.h>
#define OBJ 0xace7a50u
#define MS 600
typedef struct { double t; uint32_t ring, end, n; uint32_t off[MS]; float at[MS]; } F;
static F q[64]; static volatile uint32_t head; static volatile int stop; static pid_t pid; static int mf; static uint32_t map[3];
static double now(void) { struct timespec a; clock_gettime(CLOCK_REALTIME, &a); return a.tv_sec + a.tv_nsec*1e-9; }
static int rd(uint32_t a, void *d, size_t n) { struct iovec l = { d, n }, r = { (void *)(uintptr_t)a, n }; return process_vm_readv(pid, &l, 1, &r, 1, 0) == (ssize_t)n; }
static int rm(uint32_t a, void *d, size_t n) { size_t k = 0; while (k < n) { ssize_t g = pread(mf, (char *)d + k, n - k, (off_t)a + k); if (g <= 0) return 0; k += g; } return 1; }
static void *poll(void *x) { uint32_t r[2], l[2] = { 0, 9 }; F *c = &q[0]; c->n = 0; c->t = now(); (void)x;
    while (!stop) { if (!rd(OBJ + 0x374c, r, 8)) { stop = 1; break; } if (r[1] != l[1]) { c->ring = l[1]; c->end = l[0]; head++; c = &q[head & 63]; c->n = 0; c->t = now(); l[0] = 0; l[1] = r[1]; } if (r[0] != l[0]) { if (c->n < MS) { c->off[c->n] = r[0]; c->at[c->n++] = (float)((now() - c->t)*1e3); } l[0] = r[0]; } else __builtin_ia32_pause(); }
    return 0; }
int main(int ac, char **av) {
    FILE *g = popen("pgrep -x ACBSP.exe", "r"); if (!g || fscanf(g, "%d", &pid) != 1) { puts("игра закрыта"); return 0; } pclose(g); char s[512]; sprintf(s, "/proc/%d/mem", pid); mf = open(s, O_RDONLY); (void)ac;
    for (int k = 0; k < 3; k++) { uint32_t w, vb, b; if (!rd(OBJ + 0x3740 + 4*k, &w, 4) || !rd(w + 8, &vb, 4) || !rd(vb + 84, &b, 4) || !rd(b + 0x88, &map[k], 4)) { puts("буферы не найдены"); return 1; } printf("буфер %d: %x\n", k, map[k]); }
    snprintf(s, sizeof s, "%s/bad.bin", av[2]); FILE *f = fopen(s, "ab"); pthread_t th; pthread_create(&th, 0, poll, 0); double T = now() + atof(av[1]), tp = now(); uint32_t at = 1; long fr = 0, bad = 0, lost = 0, seg = 0, nanv = 0, sv = 0; static float b[3][1 << 20]; static F h[3];
    while (!stop && now() < T) { if (at == head) { usleep(300); continue; } if (head - at > 1) { lost += head - at - 1; at = head - 1; } F *c = &q[at & 63]; h[2] = h[1]; memcpy(b[2], b[1], h[1].end); h[1] = h[0]; memcpy(b[1], b[0], h[0].end); h[0] = *c; at++; F *u = &h[0]; if (u->ring > 2 || !u->end || u->end > sizeof b[0] || !rm(map[u->ring], b[0], u->end)) { u->end = 0; continue; } fr++;
        int hit = -1; float hd = 0; uint32_t p = 0; for (uint32_t i = 0; i < u->n; i++) { uint32_t e = u->off[i]; if (e <= p || (e - p) % 24) { p = e; continue; } float lo[3] = { 1e9, 1e9, 1e9 }, hi[3] = { -1e9, -1e9, -1e9 }; int na = 0; for (uint32_t v = p/24; v < e/24; v++) for (int j = 0; j < 3; j++) { float z = b[0][v*6 + j]; if (!(z == z)) { na++; continue; } if (z < lo[j]) lo[j] = z; if (z > hi[j]) hi[j] = z; } float d = fmaxf(fmaxf(hi[0] - lo[0], hi[1] - lo[1]), hi[2] - lo[2]); nanv += na/3; seg++; if (d > 5 && (e - p)/24 != 149 && !na && d > hd) { hd = d; hit = i; } p = e; }
        if (hit >= 0) { bad++; if (sv < 260000000) { for (int k = 2; k >= 0; k--) { fwrite(&h[k], sizeof(F), 1, f); fwrite(b[k], 1, h[k].end, f); sv += sizeof(F) + h[k].end; } fflush(f); } uint32_t p0 = hit ? u->off[hit-1] : 0; if (bad < 400) printf("%.3f буфер %u: ткань №%d из %u, вершин %u, растянута на %.1f м, выдана на %.2f мс\n", u->t, u->ring, hit, u->n, (u->off[hit] - p0)/24, hd, u->at[hit]); fflush(stdout); }
        if (now() - tp > 60) { tp = now(); time_t w = tp; struct tm m; localtime_r(&w, &m); printf("%02d:%02d:%02d кадров %ld (пропущено %ld), тканей за кадр %.0f, вершин-нечисел за кадр %.0f, растянутых кадров %ld\n", m.tm_hour, m.tm_min, m.tm_sec, fr, lost, (double)seg/(fr ? fr : 1), (double)nanv/(fr ? fr : 1), bad); fflush(stdout); } }
    stop = 1; pthread_join(th, 0); fclose(f); printf("конец: кадров %ld, растянутых %ld\n", fr, bad);
}
