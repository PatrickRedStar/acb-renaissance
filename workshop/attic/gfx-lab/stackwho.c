/* stackwho PID файл_acbw секунд ПОТОК — кто держит игру в паузе между рисованиями. Только чтение: раз в 1 мс смотрит кольцо acbw.bin; если посреди кадра больше 7 мс нет новых рисований, читает стек рисующего потока (TaskThread с наибольшим временем процессора) и печатает адреса возврата по модулям */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <time.h>
typedef uint32_t u; static struct { u a, b; char n[40]; } R[400]; static int nr, mem;
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec*1e3 + t.tv_nsec/1e6; }
static void maps(int pid) { char p[64], l[600]; sprintf(p, "/proc/%d/maps", pid); FILE *f = fopen(p, "r"); u last = 0; char ln[40] = ""; while (f && fgets(l, 600, f)) { unsigned long a, b; char m[8], *s = strrchr(l, '/'); if (sscanf(l, "%lx-%lx %7s", &a, &b, m) != 3 || b > 0xffffffffUL) continue; if (s) { s[strcspn(s, "\n")] = 0; snprintf(ln, 40, "%s", s + 1); last = b; } else if (a != last) ln[0] = 0; else last = b; if (m[2] == 'x' && ln[0] && nr < 400) { R[nr].a = a; R[nr].b = b; strcpy(R[nr++].n, ln); } } if (f) fclose(f); }
static int who(u x) { for (int i = 0; i < nr; i++) if (x >= R[i].a && x < R[i].b) return i; return -1; }
static int call(u x) { unsigned char c[7]; if (pread(mem, c, 7, x - 7) != 7) return 0; return c[2] == 0xE8 || (c[1] == 0xFF && (c[2] & 0x38) == 0x10) || (c[5] == 0xFF && (c[6] & 0xF8) == 0xD0) || (c[4] == 0xFF && (c[5] & 0xF8) == 0x50) || (c[0] == 0xFF && (c[1] & 0xF8) == 0x90) || (c[4] == 0xFF && (c[5] & 0x38) == 0x10); }
int main(int n, char **v) { int pid = atoi(v[1]), fd = open(v[2], O_RDONLY), hits = 0; volatile u *b = mmap(0, 18092032, PROT_READ, MAP_SHARED, fd, 0); char p[80], l[400]; maps(pid); sprintf(p, "/proc/%d/mem", pid); mem = open(p, O_RDONLY); if (b == MAP_FAILED || mem < 0) { perror("нет доступа"); return 1; }
    volatile u *D = b + 1024 + 4096*64; double t0 = now(), tl = now(), end = t0 + atof(v[3])*1e3; u seq = b[5], pf = 0; int done = 0; u ix = 0; static char out[2000]; struct timespec ms = { 0, 1000000 };
    while (now() < end && hits < 400) { nanosleep(&ms, 0); int mv = 0; while (D[((seq + 1) & 262143)*8] == seq + 1) seq++, mv = 1; if (b[5] > seq + 200000) seq = b[5]; if (mv) { if (done && D[(seq & 262143)*8 + 1] == pf && now() - tl >= (n > 5 ? atof(v[5]) : 7) && (ix > 2 || now() - tl > 25)) {      /* до первого рисования игра просто ждёт своей очереди: 60 к/с */ hits++; printf("пауза %.0f мс, %s\n", now() - tl, out); fflush(stdout); } tl = now(); done = 0; continue; }
        if (done || now() - tl < 7 || D[(seq & 262143)*8 + 1] != b[4] + 1 || seq == b[5]) continue; done = 1; static u S[16384], W[3072]; unsigned long sp = 0; sprintf(p, "/proc/%d/task/%d/syscall", pid, n > 4 ? atoi(v[4]) : pid); FILE *f = fopen(p, "r"); l[0] = 0; if (f) { if (!fgets(l, 400, f)) l[0] = 0; fclose(f); } char *q = strrchr(l, ' '); if (q) { *q = 0; char *z = strrchr(l, ' '); if (z) sp = strtoul(z, 0, 16); }
        pf = b[4] + 1; ix = seq - b[5]; int o = snprintf(out, sizeof out, "кадр %u, после №%u, ядро %.9s:", pf, seq - b[5], l); u esp = 0; if (sp) { ssize_t g = pread(mem, S, sizeof S, sp); for (int i = 1; i < g/4 - 1; i++) if (S[i] == 0x002b0023 && S[i+1] == 0x002b002b) { esp = S[i-1]; break; } } int k = 0, pr = -1; if (esp) { ssize_t g = pread(mem, W, sizeof W, esp); for (int i = 0; i < g/4 && k < 14; i++) { int r = who(W[i]); if (r >= 0 && call(W[i])) { o += snprintf(out + o, sizeof out - o, " %s+%x", R[r].n, W[i] - R[r].a); k++; pr = r; } } } (void)pr; }
    printf("пауз поймано %d\n", hits); return 0; }
