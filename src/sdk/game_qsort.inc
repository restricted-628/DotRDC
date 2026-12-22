/* qsort (newlib 1.x qsort.c, 4.4BSD) */

typedef s32 (*cmp_t_00199BC0)(const void *, const void *);

#define min(a, b) (a) < (b) ? a : b

#define swapcode(TYPE, parmi, parmj, n) {         \
        long i = (n) / sizeof(TYPE);              \
        register TYPE *pi = (TYPE *)(parmi);      \
        register TYPE *pj = (TYPE *)(parmj);      \
        do {                                      \
            register TYPE t = *pi;                \
            *pi++ = *pj;                          \
            *pj++ = t;                            \
        } while (--i > 0);                        \
    }

#ifdef DOTR_DREAMCAST
/* SH-4 must not issue unaligned word loads. Use the address directly,
 * not pointer subtraction from a null pointer. Card slots (es=2) use bytes. */
#define SWAPINIT(a, es) swaptype = ((u32)(a) % sizeof(long) || (es) % sizeof(long)) ? 2 : \
    (es) == sizeof(long) ? 0 : 1;
#else
#define SWAPINIT(a, es) swaptype = ((char *)a - (char *)0) % sizeof(long) || \
    es % sizeof(long) ? 2 : es == sizeof(long) ? 0 : 1;
#endif

/* qsort's swap of `n` bytes at `a` and `b`. */
static inline void swapfunc_00199BC0(char *a, char *b, int n, int swaptype) {
    if (swaptype <= 1)
        swapcode(long, a, b, n)
    else
        swapcode(char, a, b, n)
}

#define swap(a, b)                          \
    if (swaptype == 0) {                    \
        long t = *(long *)(a);              \
        *(long *)(a) = *(long *)(b);        \
        *(long *)(b) = t;                   \
    } else                                  \
        swapfunc_00199BC0(a, b, es, swaptype)

#define vecswap(a, b, n) if ((n) > 0) swapfunc_00199BC0(a, b, n, swaptype)

/* qsort's median of three. */
static inline char *med3_00199BC0(char *a, char *b, char *c, cmp_t_00199BC0 cmp) {
    return cmp(a, b) < 0 ?
           (cmp(b, c) < 0 ? b : (cmp(a, c) < 0 ? c : a))
           : (cmp(b, c) > 0 ? b : (cmp(a, c) < 0 ? a : c));
}

/* newlib qsort: sorts `n` items of `es` bytes at `arg0` with comparison `arg3`. */
void func_00199BC0(s32 arg0, u32 n, u32 es, void (*arg3)(void)) {
    cmp_t_00199BC0 cmp = (cmp_t_00199BC0)arg3;
    void *a = (void *)arg0;
    char *pa, *pb, *pc, *pd, *pl, *pm, *pn;
    int d, r, swaptype, swap_cnt;

loop:
    SWAPINIT(a, es);
    swap_cnt = 0;
    if (n < 7) {
        for (pm = (char *)a + es; pm < (char *)a + n * es; pm += es)
            for (pl = pm; pl > (char *)a && cmp(pl - es, pl) > 0; pl -= es)
                swap(pl, pl - es);
        return;
    }
    pm = (char *)a + (n / 2) * es;
    if (n > 7) {
        pl = a;
        pn = (char *)a + (n - 1) * es;
        if (n > 40) {
            d = (n / 8) * es;
            pl = med3_00199BC0(pl, pl + d, pl + 2 * d, cmp);
            pm = med3_00199BC0(pm - d, pm, pm + d, cmp);
            pn = med3_00199BC0(pn - 2 * d, pn - d, pn, cmp);
        }
        pm = med3_00199BC0(pl, pm, pn, cmp);
    }
    swap(a, pm);
    pa = pb = (char *)a + es;

    pc = pd = (char *)a + (n - 1) * es;
    for (;;) {
        while (pb <= pc && (r = cmp(pb, a)) <= 0) {
            if (r == 0) {
                swap_cnt = 1;
                swap(pa, pb);
                pa += es;
            }
            pb += es;
        }
        while (pb <= pc && (r = cmp(pc, a)) >= 0) {
            if (r == 0) {
                swap_cnt = 1;
                swap(pc, pd);
                pd -= es;
            }
            pc -= es;
        }
        if (pb > pc)
            break;
        swap(pb, pc);
        swap_cnt = 1;
        pb += es;
        pc -= es;
    }
    if (swap_cnt == 0) {
        for (pm = (char *)a + es; pm < (char *)a + n * es; pm += es)
            for (pl = pm; pl > (char *)a && cmp(pl - es, pl) > 0; pl -= es)
                swap(pl, pl - es);
        return;
    }

    pn = (char *)a + n * es;
    r = min(pa - (char *)a, pb - pa);
    vecswap(a, pb - r, r);
    r = min(pd - pc, pn - pd - es);
    vecswap(pb, pn - r, r);
    if ((r = pb - pa) > es)
        func_00199BC0((s32)a, r / es, es, (void (*)(void))cmp);
    if ((r = pd - pc) > es) {
        a = pn - r;
        n = r / es;
        goto loop;
    }
}

#undef min
#undef swapcode
#undef SWAPINIT
#undef swap
#undef vecswap
