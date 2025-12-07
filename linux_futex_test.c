#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/syscall.h>
#include <sys/time.h>
#include <time.h>
#include <errno.h>
#include <pthread.h>
#include <string.h>
#include <inttypes.h>
#ifndef SYS_futex
#if defined(__x86_64__)
#define SYS_futex 202
#elif defined(__i386__)
#define SYS_futex 240
#elif defined(__aarch64__)
#define SYS_futex 98
#else
#error "Unsupported architecture for manual syscall check"
#endif
#endif
// Define common futex ops if missing
#ifndef FUTEX_WAIT
#define FUTEX_WAIT 0
#endif
#ifndef FUTEX_WAKE
#define FUTEX_WAKE 1
#endif
#ifndef FUTEX_WAIT_BITSET
#define FUTEX_WAIT_BITSET 9
#endif
#ifndef FUTEX_PRIVATE_FLAG
#define FUTEX_PRIVATE_FLAG 128
#endif
#ifndef FUTEX_CLOCK_REALTIME
#define FUTEX_CLOCK_REALTIME 256
#endif
#ifndef FUTEX_BITSET_MATCH_ANY
#define FUTEX_BITSET_MATCH_ANY 0xffffffff
#endif
int futex_call(int *uaddr, int op, int val, const struct timespec *timeout, int *uaddr2, int val3) {
    return syscall(SYS_futex, uaddr, op, val, timeout, uaddr2, val3);
}
int g_futex_word = 0;
void *waker_thread(void *arg) {
    usleep(100000); // 100ms
    printf("[Thread] Waking futex...\n");
    g_futex_word = 1;
    int ret = futex_call(&g_futex_word, FUTEX_WAKE, 1, NULL, NULL, 0);
    printf("[Thread] Wake result: %d (errno: %d)\n", ret, errno);
    return NULL;
}
int main() {
    printf("Testing SYS_futex=%d\n", SYS_futex);
    // Test 1: Basic WAIT
    pthread_t th;
    g_futex_word = 0;
    pthread_create(&th, NULL, waker_thread, NULL);
    printf("[Main] Waiting on futex (val=0)...\n");
    int ret = futex_call(&g_futex_word, FUTEX_WAIT, 0, NULL, NULL, 0);
    printf("[Main] Wait result: %d (errno: %d)\n", ret, errno);
    
    pthread_join(th, NULL);
    // Test 2: Timeout WAIT
    g_futex_word = 0;
    struct timespec ts;
    ts.tv_sec = 0;
    ts.tv_nsec = 100000000; // 100ms
    
    printf("[Main] Waiting with relative timeout (100ms)...\n");
    ret = futex_call(&g_futex_word, FUTEX_WAIT, 0, &ts, NULL, 0);
    printf("[Main] Wait timeout result: %d (errno: %d, expected ETIMEDOUT=%d)\n", ret, errno, ETIMEDOUT);
    // Test 3: Private Flag (should be ignored/accepted)
    printf("[Main] Testing FUTEX_WAIT | FUTEX_PRIVATE_FLAG...\n");
    ret = futex_call(&g_futex_word, FUTEX_WAIT | FUTEX_PRIVATE_FLAG, 0, &ts, NULL, 0);
    printf("[Main] Private wait result: %d (errno: %d)\n", ret, errno);
    // Test 4: Clock Realtime Flag (NetBSD should support with BITSET)
    printf("[Main] Testing FUTEX_WAIT_BITSET | FUTEX_CLOCK_REALTIME...\n");
    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_nsec += 100000000; // +100ms absolute
    ret = futex_call(&g_futex_word, FUTEX_WAIT_BITSET | FUTEX_CLOCK_REALTIME, 0, &ts, NULL, FUTEX_BITSET_MATCH_ANY);
    printf("[Main] Realtime wait result: %d (errno: %d)\n", ret, errno);
    return 0;
}
