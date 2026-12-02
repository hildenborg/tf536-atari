/*
 * SDRAMTEST - test the TF536's 64MB SDRAM ($01000000-$04FFFFFF), step 3 of
 * section 13.2 of FIRMWARE_SPEC.md.
 *
 * Runs every test with the 68030 caches off, then on (with bursts), then
 * fills the SDRAM, leaves it idle and checks it again, which tests refresh.
 * Esc stops it. The first errors are listed with the value written, the
 * value read and a second read, so that a bad write can be told from a bad
 * read; the bits that differed are summed up per test.
 *
 * Needs the TF536 Atari ST firmware: it stops unless $05000000 reads $E05x.
 *
 * If the OS already uses the SDRAM as Alt-RAM (EmuTOS finds it as TT-RAM;
 * TOSLOAD adds it with Maddalt), only the largest free Alt-RAM block is
 * tested, claimed with Mxalloc. Otherwise all 64MB are tested, unless the
 * ROM shadow is on, which keeps a copy of the OS in the top 512KB.
 */

#include <stdio.h>
#ifdef __M68K_ATARI_ELF__
#include <tos.h>
typedef int sup_ret_t;
#else
#include <osbind.h>
typedef long sup_ret_t;
#endif

#define MOVEC_VBR_D0  ".word 0x4e7a,0x0801"   /* movec vbr,d0 */
#define MOVEC_CACR_D0 ".word 0x4e7a,0x0002"   /* movec cacr,d0 */
#define MOVEC_D0_CACR ".word 0x4e7b,0x0002"   /* movec d0,cacr */

#define CTRL_REG    0x05000000UL
#define CTRL_KEY    0xE050U
#define CTRL_MASK   0xFFF0U
#define CTRL_EN     0x0001U

#define RAM_BASE    0x01000000UL
#define RAM_SIZE    0x04000000UL        /* 64MB */
#define BLOCK       0x00100000UL        /* 1MB per supervisor call */

#ifndef CACR_ON
#define CACR_ON     0x3111UL            /* EI, IBE, ED, DBE, WA: as EmuTOS sets them */
#endif
#define CACR_CLEAR  0x0808UL            /* CI | CD */

#define IDLE_SECONDS 60
#define MAXLOG      8

#define P_COOKIES (*(volatile unsigned long **)0x5A0UL)
#define HZ200     (*(volatile unsigned long *)0x4BAUL)

/* Supexec() functions take no arguments, so parameters go through these. */
static volatile unsigned long g_addr, g_cpu, g_cacr, g_seed;
static volatile unsigned long g_base = RAM_BASE, g_end = RAM_BASE + RAM_SIZE;
static volatile int g_use_vbr, g_kind, g_check;
static volatile long g_errors;
static volatile unsigned long g_diff;
static struct { unsigned long addr, want, got, again; } g_log[MAXLOG];
static volatile int g_nlog;

enum { T_ADDR, T_NADDR, T_RANDOM, T_LANES, NKINDS };
static const char *const kind_name[NKINDS] = {
    "address", "inverted address", "random", "byte and word writes"
};

/* ---- supervisor helpers ------------------------------------------------ */

static sup_ret_t sup_cookies(void)
{
    volatile unsigned long *jar = P_COOKIES;
    long tf53 = 0;

    g_cpu = 0;
    if (jar != NULL)
        for (; jar[0] != 0; jar += 2) {
            if (jar[0] == 0x5F435055UL)         /* _CPU */
                g_cpu = jar[1];
            if (jar[0] == 0x54463533UL)         /* TF53, set by TOSLOAD */
                tf53 = 1;
        }
    return tf53;
}

/* The end of the OS's fast RAM (ramtop), or 0 if it has none. */
static sup_ret_t sup_ramtop(void)
{
    if (*(volatile unsigned long *)0x5A8UL != 0x1357BD13UL)   /* ramvalid */
        return 0;
    return (long)*(volatile unsigned long *)0x5A4UL;
}

/* Read the word at g_addr; -1 on a bus error. VBR is used only when the _CPU
 * cookie says 68010+, so this is safe on a plain 68000 too. */
static sup_ret_t sup_probe_word(void)
{
    unsigned long vbase = 0;
    long result;

    if (g_use_vbr)
        __asm__ volatile (MOVEC_VBR_D0 "\n\tmove.l %%d0,%0"
                          : "=g" (vbase) : : "d0");
    __asm__ volatile (
        "move.l  %2,%%a1\n\t"
        "move.l  8(%%a1),%%d1\n\t"
        "lea     1f(%%pc),%%a0\n\t"
        "move.l  %%a0,8(%%a1)\n\t"
        "move.l  %%sp,%%a2\n\t"
        "move.l  %1,%%a0\n\t"
        "moveq   #0,%0\n\t"
        "move.w  (%%a0),%0\n\t"
        "nop\n\t"
        "bra.s   2f\n"
        "1:\n\t"
        "move.l  %%a2,%%sp\n\t"
        "moveq   #-1,%0\n"
        "2:\n\t"
        "move.l  %%d1,8(%%a1)\n\t"
        : "=&d" (result)
        : "r" (g_addr), "r" (vbase)
        : "d1", "a0", "a1", "a2", "cc", "memory");
    return result;
}

static sup_ret_t sup_get_cacr(void)
{
    unsigned long c;

    __asm__ volatile (MOVEC_CACR_D0 "\n\tmove.l %%d0,%0" : "=g" (c) : : "d0");
    g_cacr = c;
    return 0;
}

/* Clear both caches, then set CACR to g_cacr. */
static sup_ret_t sup_set_cacr(void)
{
    __asm__ volatile ("move.l %0,%%d0\n\t" MOVEC_D0_CACR "\n\t"
                      "move.l %1,%%d0\n\t" MOVEC_D0_CACR
                      : : "g" (CACR_CLEAR | g_cacr), "g" (g_cacr)
                      : "d0", "memory");
    return 0;
}

static sup_ret_t sup_hz200(void)
{
    return (long)HZ200;
}

/* ---- patterns ---------------------------------------------------------- */

static unsigned long hash(unsigned long a, unsigned long seed)
{
    return (a * 0x9E3779B1UL) ^ (a >> 15) ^ seed;
}

static unsigned long xorshift(unsigned long x)
{
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return x;
}

static unsigned long block_seed(unsigned long addr)
{
    unsigned long s = (addr >> 20) * 0x9E3779B9UL + g_seed;

    return s ? s : 1;
}

static void error(unsigned long a, unsigned long want, unsigned long got)
{
    unsigned long again;

    /* clear the data cache, so that the second read comes from the SDRAM */
    __asm__ volatile (MOVEC_CACR_D0 "\n\tor.w #0x0800,%%d0\n\t" MOVEC_D0_CACR
                      : : : "d0", "memory");
    again = *(volatile unsigned long *)a;

    g_errors++;
    g_diff |= want ^ got;
    if (g_nlog < MAXLOG) {
        g_log[g_nlog].addr = a;
        g_log[g_nlog].want = want;
        g_log[g_nlog].got = got;
        g_log[g_nlog].again = again;
        g_nlog++;
    }
}

/* Fill (g_check 0) or verify (g_check 1) the block at g_addr with pattern
 * g_kind. */
static sup_ret_t sup_block(void)
{
    unsigned long a = g_addr, end = g_addr + BLOCK, v, r = 0;
    unsigned long seed = g_seed;
    int kind = g_kind, check = g_check;
    volatile unsigned long *p;

    if (end > g_end)
        end = g_end;
    if (kind == T_RANDOM)
        r = block_seed(a);

    for (; a < end; a += 4) {
        p = (volatile unsigned long *)a;
        switch (kind) {
        case T_ADDR:   v = a; break;
        case T_NADDR:  v = ~a; break;
        case T_RANDOM: r = xorshift(r); v = r; break;
        default:       v = hash(a, seed); break;
        }
        if (check) {
            unsigned long got = *p;

            if (got != v)
                error(a, v, got);
        } else if (kind == T_LANES) {
            /* overwrite ~v in parts; a lost write leaves ~v showing */
            *p = ~v;
            if (a & 4) {
                *(volatile unsigned char *)a = (unsigned char)(v >> 24);
                *(volatile unsigned char *)(a + 1) = (unsigned char)(v >> 16);
                *(volatile unsigned short *)(a + 2) = (unsigned short)v;
            } else {
                *(volatile unsigned short *)a = (unsigned short)(v >> 16);
                *(volatile unsigned char *)(a + 2) = (unsigned char)(v >> 8);
                *(volatile unsigned char *)(a + 3) = (unsigned char)v;
            }
        } else {
            *p = v;
        }
    }
    return 0;
}

/* Walking ones and zeros on all 32 data lines at the start of each 16MB
 * (of the range tested),
 * with the opposite value written next door so that the bus changes. */
static sup_ret_t sup_databus(void)
{
    unsigned long base, v;
    int i, inv;

    for (base = g_base; base + 8 <= g_end; base += 0x01000000UL)
        for (inv = 0; inv < 2; inv++)
            for (i = 0; i < 32; i++) {
                volatile unsigned long *p = (volatile unsigned long *)base;
                unsigned long got;

                v = 1UL << i;
                if (inv)
                    v = ~v;
                p[0] = v;
                p[1] = ~v;
                got = p[0];
                if (got != v)
                    error(base, v, got);
            }
    return 0;
}

/* ---- user-mode driver -------------------------------------------------- */

static int aborted(void)
{
    while (Cconis())
        if ((Crawcin() & 0xFF) == 0x1B)
            return 1;
    return 0;
}

static void reset_errors(void)
{
    g_errors = 0;
    g_diff = 0;
    g_nlog = 0;
}

static void report(long *total)
{
    int i;

    if (g_errors == 0) {
        printf(" OK\r\n");
        return;
    }
    *total += g_errors;
    printf(" %ld ERRORS, bits $%08lX\r\n", g_errors, g_diff);
    for (i = 0; i < g_nlog; i++)
        printf("  $%08lX wrote %08lX read %08lX again %08lX\r\n",
               g_log[i].addr, g_log[i].want, g_log[i].got, g_log[i].again);
}

/* Fill or verify all of the SDRAM; 0 if Esc was pressed. */
static int sweep(int kind, int check)
{
    unsigned long a;
    int n = 0;

    g_kind = kind;
    g_check = check;
    for (a = g_base; a < g_end; a += BLOCK) {
        g_addr = a;
        sup_block();
        if ((++n & 7) == 0)
            Cconout('.');
        if (aborted())
            return 0;
    }
    return 1;
}

static int run_tests(const char *mode, long *total)
{
    int k;

    printf("\r\nCaches %s\r\n", mode);
    reset_errors();
    printf("data lines           ");
    fflush(stdout);
    sup_databus();
    report(total);
    for (k = 0; k < NKINDS; k++) {
        printf("%-20s ", kind_name[k]);
        fflush(stdout);
        reset_errors();
        g_seed += 0x01234567UL;
        if (!sweep(k, 0) || !sweep(k, 1))
            return 0;
        report(total);
    }
    return 1;
}

static int idle_test(long *total)
{
    unsigned long t0;
    long left, shown = -1;

    printf("\r\nRefresh: fill, %d s idle, check\r\n", IDLE_SECONDS);
    reset_errors();
    g_seed += 0x01234567UL;
    printf("%-20s ", "fill");
    fflush(stdout);
    if (!sweep(T_RANDOM, 0))
        return 0;
    printf("\r\n");
    t0 = (unsigned long)sup_hz200();
    do {
        left = IDLE_SECONDS - (long)(((unsigned long)sup_hz200() - t0) / 200UL);
        if (left != shown) {
            printf("\rwaiting %2ld s ", left);
            fflush(stdout);
            shown = left;
        }
        if (aborted())
            return 0;
    } while (left > 0);
    printf("\r%-20s ", "check");
    fflush(stdout);
    if (!sweep(T_RANDOM, 1))
        return 0;
    report(total);
    return 1;
}

int main(void)
{
    unsigned long old_cacr;
    long total = 0, free_alt;
    unsigned long top, lim;
    void *block = NULL, *old_ssp;
    int done;

    printf("SDRAMTEST: TF536 SDRAM $%08lX-$%08lX\r\n",
           RAM_BASE, RAM_BASE + RAM_SIZE - 1);

    (void)Supexec(sup_cookies);
    g_use_vbr = g_cpu >= 10;
    g_addr = CTRL_REG;
    {
        long ctrl = Supexec(sup_probe_word);

#ifdef HATARI_TEST
        ctrl = CTRL_KEY;        /* emulator test build only: no TF536 there */
#endif
        if (ctrl < 0 || ((unsigned long)ctrl & CTRL_MASK) != CTRL_KEY) {
            printf("No TF536 firmware (read $%04lX at $%08lX)\r\n",
                   (unsigned long)ctrl & 0xFFFFUL, CTRL_REG);
            done = -1;
            goto out;
        }
        /* Mode 1: Alt-RAM only. TOS without Mxalloc returns EINVFN. */
        free_alt = (long)Mxalloc(-1L, 1);
        if (free_alt > 0) {
            block = (void *)Mxalloc(free_alt, 1);
            if (block == NULL || (long)block < 0) {
                printf("Mxalloc of %ld bytes failed\r\n", free_alt);
                done = -1;
                goto out;
            }
            g_base = ((unsigned long)block + 3) & ~3UL;
            g_end = ((unsigned long)block + free_alt) & ~3UL;
            top = (unsigned long)Supexec(sup_ramtop);
            if (top > RAM_BASE + RAM_SIZE || g_end > RAM_BASE + RAM_SIZE)
                printf("WARNING: the OS's fast RAM goes past the SDRAM, up to\r\n"
                       "$%08lX. Above $0500FFFF the TF536 passes accesses to\r\n"
                       "the motherboard (ST-RAM), so the OS can overwrite itself.\r\n",
                       (top > g_end ? top : g_end) - 1);
            /* never test outside the SDRAM, nor the shadow copy */
            lim = ((unsigned long)ctrl & CTRL_EN) ? 0x04F80000UL
                                                  : RAM_BASE + RAM_SIZE;
            if (g_end > lim)
                g_end = lim;
            if (g_base < RAM_BASE || g_base + BLOCK > g_end) {
                printf("No free SDRAM to test ($%08lX-$%08lX free).\r\n",
                       (unsigned long)block,
                       (unsigned long)block + free_alt - 1);
                done = -1;
                goto out;
            }
            printf("The OS uses the SDRAM as Alt-RAM: testing its free\r\n"
                   "%ld KB, $%08lX-$%08lX.\r\n",
                   (long)((g_end - g_base) / 1024), g_base, g_end - 1);
        } else if ((unsigned long)ctrl & CTRL_EN) {
            printf("The ROM shadow is on, so the SDRAM holds the OS.\r\n"
                   "Power off and on, then run this before TOSLOAD.\r\n");
            done = -1;
            goto out;
        }
    }
    printf("Esc stops it. Takes a few minutes.\r\n");

    /* From here on everything runs in supervisor mode: the 68030 tags its
     * data cache lines with the function code, so data written in user mode
     * and read in supervisor mode can come from a stale line. */
    old_ssp = (void *)Super(0L);
    sup_get_cacr();
    old_cacr = g_cacr;
    g_seed = (unsigned long)sup_hz200();

    g_cacr = 0;
    sup_set_cacr();
    done = run_tests("off", &total);
    if (done) {
        g_cacr = CACR_ON;
        sup_set_cacr();
        sup_get_cacr();
        if (g_cacr != CACR_ON)
            printf("\r\n(CACR reads $%08lX, not $%08lX)", g_cacr, CACR_ON);
        done = run_tests("on, with bursts", &total);
    }
    if (done) {
        g_cacr = 0;             /* no cached copy can hide a lost value */
        sup_set_cacr();
        done = idle_test(&total);
    }

    g_cacr = old_cacr;
    sup_set_cacr();
    Super(old_ssp);

    if (!done)
        printf("\r\nStopped.");
    printf("\r\n%s: %ld errors\r\n",
           done ? (total ? "FAILED" : "PASSED") : "Incomplete", total);

out:
    if (block != NULL && (long)block > 0)
        Mfree(block);
    printf("Press a key.\r\n");
    while (Cconis())
        (void)Crawcin();
    (void)Crawcin();
    return done == 1 && total == 0 ? 0 : 1;
}
