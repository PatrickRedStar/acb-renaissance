/* psamp PID СЕКУНД ФАЙЛ [ЧАСТОТА] — выборка процессора: время, поток, адрес кода для всех потоков процесса, плюс переключения потоков главного. Запуск от root. Записи: u64 время(REALTIME нс), u32 поток, u32 вид(0 выборка), u64 адрес */
#define _GNU_SOURCE
#include <linux/perf_event.h>
#include <sys/syscall.h>
#include <sys/mman.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
#include <poll.h>
#define PG 256
int main(int c, char **a) {
    int pid = atoi(a[1]), sec = atoi(a[2]), fq = c > 4 ? atoi(a[4]) : 1500, nc = sysconf(_SC_NPROCESSORS_ONLN); FILE *f = fopen(a[3], "wb"); struct perf_event_mmap_page *m[256]; struct pollfd p[256]; long ps = 4096, n = 0, lost = 0;
    for (int i = 0; i < nc; i++) { struct perf_event_attr e; memset(&e, 0, sizeof e); e.size = sizeof e; e.type = PERF_TYPE_SOFTWARE; e.config = PERF_COUNT_SW_CPU_CLOCK; e.freq = 1; e.sample_freq = fq; e.sample_type = PERF_SAMPLE_IP | PERF_SAMPLE_TID | PERF_SAMPLE_TIME; e.use_clockid = 1; e.clockid = CLOCK_REALTIME; e.wakeup_events = 200;
        int fd = syscall(SYS_perf_event_open, &e, -1, i, -1, 0); if (fd < 0) { perror("perf_event_open"); return 1; } m[i] = mmap(0, (PG + 1)*ps, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0); if (m[i] == MAP_FAILED) { perror("mmap"); return 1; } p[i].fd = fd; p[i].events = POLLIN; }
    time_t t0 = time(0); while (time(0) - t0 < sec) { poll(p, nc, 100); for (int i = 0; i < nc; i++) { uint64_t h = __atomic_load_n(&m[i]->data_head, __ATOMIC_ACQUIRE), t = m[i]->data_tail; char *d = (char *)m[i] + ps; uint64_t sz = PG*ps; while (t < h) { char b[64]; struct perf_event_header hd; for (unsigned k = 0; k < sizeof hd; k++) ((char *)&hd)[k] = d[(t + k) % sz]; if (hd.type == PERF_RECORD_SAMPLE && hd.size <= 64) { for (int k = 0; k < hd.size; k++) b[k] = d[(t + k) % sz]; uint64_t ip = *(uint64_t *)(b + 8), tm = *(uint64_t *)(b + 24); uint32_t P = *(uint32_t *)(b + 16), T = *(uint32_t *)(b + 20); if ((int)P == pid) { uint32_t o[2] = { T, 0 }; fwrite(&tm, 8, 1, f); fwrite(o, 8, 1, f); fwrite(&ip, 8, 1, f); n++; } } else if (hd.type == PERF_RECORD_LOST) lost++; t += hd.size; } __atomic_store_n(&m[i]->data_tail, t, __ATOMIC_RELEASE); } }
    fclose(f); printf("выборок %ld, потерь %ld\n", n, lost); return 0; }
