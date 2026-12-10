/*
 * solver.c - Cache Lab Bonus: reverse-engineer the mystery cache.
 *
 * 思路：
 *   1. 块大小：首个跨越块边界的偏移就是 2^b（模板给的方法）。
 *   2. 组数/相联度：用步长 2^j 个块填 cache，测"最多能同时驻留多少块" C(j)。
 *      j <  s 时块分散到 2^(s-j) 个组，C(j) = E * 2^(s-j)；
 *      j >= s 时全部落在同一组，C(j) = E。
 *      所以 C(j) 首次不再减半的位置就是 s，此时 C(s) = E。
 *   3. 写分配：store 后 load 同一地址是否命中。
 *   4. 替换策略：填满一组、命中一次、再填一块，看被换出的是"最久未用"还是"最早调入"。
 */
#include "solver.h"

/* 步长 stride 字节，n 块能否同时驻留（全部命中） */
static int fits(int n, unsigned stride)
{
    int i;
    if (n <= 0) return 1;
    cache_flush();
    for (i = 0; i < n; i++) cache_load((unsigned)i * stride);
    for (i = 0; i < n; i++)
        if (!cache_load((unsigned)i * stride)) return 0;
    return 1;
}

/* 该步长下的最大驻留块数 */
static int capacity(unsigned stride, int cap)
{
    int lo = 0, hi = cap;
    while (lo < hi) {
        int mid = (lo + hi + 1) / 2;
        if (fits(mid, stride)) lo = mid; else hi = mid - 1;
    }
    return lo;
}

void solve(void)
{
    int b = 0, s = 1, E = 1, policy = POLICY_LRU, wa;
    int j, C[12];
    unsigned B;

    /* ---------- 1. 块大小 ---------- */
    cache_flush();
    cache_load(0);
    while (b < 31 && cache_load(1u << b)) b++;
    B = 1u << b;

    /* ---------- 2. 容量曲线 -> s, E ---------- */
    for (j = 1; j <= 10; j++) {
        unsigned stride = (unsigned)((1u << j)) * B;
        int cap = (int)(0x7fffffff / stride);
        if (cap > 4096) cap = 4096;
        C[j] = capacity(stride, cap);
    }
    for (j = 1; j <= 9; j++) {
        if (C[j] == C[j + 1]) { s = j; E = C[j]; break; }
    }
    if (E < 1) E = 1;

    /* ---------- 3. 写分配 ---------- */
    cache_flush();
    cache_store(0);
    wa = cache_load(0) != 0;

    /* ---------- 4. 替换策略 ---------- */
    if (E > 1) {
        unsigned stride = (unsigned)(1u << s) * B;
        int hit0 = 0, hit1 = 0, i;
        for (i = 0; i < 32; i++) {
            int k;
            /* 试验 A：填满一组 -> 命中第 0 块 -> 再填一块 -> 只查第 0 块 */
            cache_flush();
            for (k = 0; k < E; k++) cache_load((unsigned)k * stride);
            cache_load(0);
            cache_load((unsigned)E * stride);
            if (cache_load(0)) hit0++;
            /* 试验 B：同样流程，但只查第 1 块 */
            cache_flush();
            for (k = 0; k < E; k++) cache_load((unsigned)k * stride);
            cache_load(0);
            cache_load((unsigned)E * stride);
            if (cache_load(stride)) hit1++;
        }
        /* LRU 换出最久未用的第 1 块，第 0 块因为是命中过所以留下；
           FIFO 不理会命中，直接换出最早调入的第 0 块 */
        if (hit0 > 24 && hit1 < 8) policy = POLICY_LRU;
        else if (hit1 > 24 && hit0 < 8) policy = POLICY_FIFO;
        else policy = POLICY_RANDOM;
    }

    report(b, s, E, policy, wa);
}
