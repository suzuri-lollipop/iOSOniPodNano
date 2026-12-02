/*
 * NAND recovery payload for iPod nano 7G (S5L8740), executed from U-Boot DFU.
 * Writes scan/erase report to 0x0b900000 (alt 1).
 *   -DENABLE_ERASE=0 : read-only scan
 *   -DENABLE_ERASE=1 : erase target bands listed in N31R_TARGETS_HDR
 */

#include <stdint.h>

#ifndef ENABLE_ERASE
#define ENABLE_ERASE 0
#endif

#if ENABLE_ERASE && defined(N31R_TARGETS_HDR)
#include N31R_TARGETS_HDR
#endif

#define N31_FMC_PHYS          0x38a00000u
#define N31_PWR_PHYS          0x39700000u
#define N31_CLKCON_PHYS       0x3c500000u
#define N31_USEC_PHYS         0x3c700000u
#define N31_GPIO_PHYS         0x3cf00000u

#define REG32(base, off)      (*(volatile uint32_t *)((base) + (off)))
#define FMC(o)                REG32(N31_FMC_PHYS, (o))
#define PWR(o)                REG32(N31_PWR_PHYS, (o))
#define CLK(o)                REG32(N31_CLKCON_PHYS, (o))
#define GPIO(o)               REG32(N31_GPIO_PHYS, (o))
#define USEC                  REG32(N31_USEC_PHYS, 0x84u)

#define FMC_WAIT_US           100000u
#define FMC_ERASE_WAIT_US     500000u
#define FMC_POLL_BIT          0x00800000u
#define FMC_STAT_POLL_CLR     0x01800000u
#define FMC_RUN_TM            0x20010000u
#define FMC_TM_READ_DMA       0x21010800u
#define FMC_TM_WRITE          0x01033800u
#define FMC_TM_STATUS         0x21011800u
#define FMC_SLOW_TM           0x000ff000u
#define FMC_CS_PROBE          0x20010001u
#define CLK_G4C_MASK          0x00545000u
#define CLK_G68_MASK          0x00002800u
#define PWR_FMC_DOM           0x00000040u

#define PPN_FEAT_POWER_STATE  0x0180u
#define PPN_FEAT_ERR_CLEAR    0x3380u
#define PPN_CMD_ERASE         0x67u
#define PPN_CMD_ERASE_LAST    0x6au
#define PPN_CMD_ERASE_EXEC    0xd7u
#define PPN_ST_READY          0x40u
#define PPN_ST_ERASE_CHK_MASK 0x55u
#define PPN_CTRL_IDLE_MASK    0x62u

#define META_TYPE_DATA        0x01u
#define META_TYPE_INDEX       0x1cu
#define META_TYPE_CKPT        0x1fu

#define N31R_REPORT_ADDR      0x0b900000u
#define N31R_MAGIC            0x5231334eu /* "N31R" */
#define N31R_VERSION          1u
#define N31R_MAX_BLOCKS       4096u
#define N31R_MAX_TARGETS      32u

#define N31R_STATE_OK         0x000u
#define N31R_STATE_NO_NAND    0xe01u
#define N31R_STATE_BAD_PROTO  0xe02u
#define N31R_STATE_NO_CKPT    0xe03u
#define N31R_STATE_MISMATCH   0xe04u
#define N31R_STATE_ERASE_ERR  0xe05u

#define N31R_RC_OK            0u
#define N31R_RC_ERASED        1u
#define N31R_RC_ERR           2u

#define N31R_BLK_IOS_BANKS    (1u << 0)
#define N31R_BLK_ANY_CKPT     (1u << 1)
#define N31R_BLK_OVERSZ_IDX   (1u << 2)

struct n31r_blk_rec {
    uint32_t p0_m0, p0_m1, p0_m2, p0_m3;
    uint32_t lp_m0, lp_m1, lp_m2, lp_m3;
    uint8_t  p0_rc;
    uint8_t  lp_rc;
    uint8_t  flags;
    uint8_t  reserved;
};

struct n31r_hdr {
    uint32_t magic;
    uint32_t version;
    uint32_t mode;
    uint32_t state;
    uint32_t id_lo[2];
    uint32_t id_hi[2];
    uint32_t proto_ver;
    uint32_t num_ces;
    uint8_t  ce_map[4];
    uint32_t dies_per_ce;
    uint32_t num_banks;
    uint32_t die_blocks;
    uint32_t pages_per_block;
    uint32_t page_bits;
    uint32_t block_bits;
    uint32_t die_shift;
    uint32_t sects_per_page;
    uint32_t max_index_pages;
    uint32_t max_ckpt_blk;
    uint32_t max_ckpt_seq_lo;
    uint32_t max_ckpt_seq_hi;
    uint32_t elapsed_us;
    uint32_t target_count;
    uint32_t erased_count;
    uint32_t post_ckpt_m0;
    uint32_t target_bands[N31R_MAX_TARGETS];
    uint32_t target_status[N31R_MAX_TARGETS];
};

struct n31r_report {
    struct n31r_hdr     hdr;
    struct n31r_blk_rec blks[N31R_MAX_BLOCKS];
};

static uint8_t g_sect_buf[4096] __attribute__((aligned(32)));

void *memset(void *dst, int c, unsigned long n)
{
    uint8_t *p = (uint8_t *)dst;
    while (n--) *p++ = (uint8_t)c;
    return dst;
}

static inline void dsb(void) { __asm__ volatile("dsb sy" ::: "memory"); }

static void ndelay_us(uint32_t us)
{
    uint32_t t0 = USEC, spin = 0;
    while ((uint32_t)(USEC - t0) < us && ++spin < us * 128u + 1024u)
        __asm__ volatile("" ::: "memory");
}

static int wait_any32(volatile uint32_t *reg, uint32_t mask, uint32_t timeout_us)
{
    uint32_t t0 = USEC;
    for (uint32_t n = 0; ; n++) {
        if ((*reg & mask) != 0u) return 0;
        if ((uint32_t)(USEC - t0) >= timeout_us || n >= timeout_us * 64u) return -1;
    }
}

static int wait_eq32(volatile uint32_t *reg, uint32_t mask, uint32_t val, uint32_t timeout_us)
{
    uint32_t t0 = USEC;
    for (uint32_t n = 0; ; n++) {
        if ((*reg & mask) == val) return 0;
        if ((uint32_t)(USEC - t0) >= timeout_us || n >= timeout_us * 64u) return -1;
    }
}

static int fmc_wt(uint32_t m)
{
    int r = wait_any32(&FMC(0x48u), m, FMC_WAIT_US);
    if (r != 0 && m != FMC_POLL_BIT) return -1;
    if (m == FMC_POLL_BIT) FMC(0x04u) = 0x20u;
    FMC(0x48u) = m;
    dsb();
    return r;
}

static int fmc_cmd(uint32_t c)
{
    FMC(0x08u) = c;
    dsb();
    return fmc_wt(2u);
}

static int fmc_addr_lo(unsigned n, uint32_t a0)
{
    FMC(0x0cu) = a0;
    FMC(0x2cu) = n - 1u;
    FMC(0x04u) = 1u;
    dsb();
    return fmc_wt(4u);
}

static int fmc_addr_full(unsigned n, uint32_t a0, uint32_t a1)
{
    FMC(0x10u) = a1;
    return fmc_addr_lo(n, a0);
}

static int fmc_data_in(uint32_t *buf, unsigned len)
{
    FMC(0x30u) = len - 1u;
    FMC(0x14u) = 1u;
    FMC(0x24u) = 0u;
    FMC(0x04u) = 0x22u;
    dsb();
    int r = fmc_wt(8u);
    if (r != 0) return r;
    FMC(0x30u) = 3u;
    FMC(0x14u) = 0x100u;
    FMC(0x00u) &= 0xfefffbffu;
    FMC(0x28u) = 0u;
    FMC(0x04u) = 0x1e0u;
    dsb();
    for (unsigned i = 0, stall = 0; i < (len >> 2); ) {
        uint32_t w = FMC(0x80u);
        if ((FMC(0x28u) & 0xffu) == ((i * 4u + 4u) & 0xffu)) {
            buf[i++] = w;
            stall = 0;
        } else if (++stall > 8192u) {
            r = -1;
            break;
        }
    }
    FMC(0x48u) = 0x00100000u;
    FMC(0x04u) = 0x20u;
    dsb();
    return r;
}

static inline void fmc_sel(unsigned ce, uint32_t tm)
{
    FMC(0x00u) = tm | ((1u << ce) << 1) | 1u;
    dsb();
}

static inline void fmc_desel(void)
{
    FMC(0x00u) = 1u;
    dsb();
}

#if ENABLE_ERASE
static inline void fmc_desel_wr(void)
{
    FMC(0x00u) = (FMC_TM_WRITE & ~0x01000000u) | 1u;
    dsb();
}
#endif

static void fmc_quiesce(void)
{
    fmc_desel();
    FMC(0x04u) = 0x20u;
    FMC(0x48u) = 0xffffffffu;
    FMC(0x14u) = 0u;
    FMC(0x24u) = 0u;
    FMC(0x28u) = 0u;
    dsb();
    ndelay_us(1000u);
}

static uint32_t fmc_ctl_init(void)
{
    FMC(0x00u) = 1u;
    FMC(0xc00u) = 8u;
    dsb();
    uint32_t t0 = USEC, v;
    for (uint32_t n = 0; (v = FMC(0xc08u)) != 0u; n++) {
        if (v == 4u) FMC(0xc00u) = 2u;
        if ((uint32_t)(USEC - t0) >= FMC_WAIT_US || n >= FMC_WAIT_US * 64u) return 1u;
    }
    if (FMC(0xc6cu) != 0x10u) {
        FMC(0xc60u) = 1u;
        int r = wait_eq32(&FMC(0xc64u), ~0u, 1u, FMC_WAIT_US);
        FMC(0xc60u) = 0u;
        if (r != 0) return 2u;
    }
    FMC(0xc00u) = 0x00080000u;
    FMC(0x04u)  = 0x00000800u;
    dsb();
    if (wait_any32(&FMC(0x04u), 0x40000000u, FMC_WAIT_US) != 0) return 3u;
    FMC(0x04u)  = 0x80000000u;
    FMC(0x81cu) = 1u;
    dsb();
    return 0u;
}

static uint32_t fmc_latch(void)
{
    FMC(0x00u) = FMC_CS_PROBE;
    dsb();
    return FMC(0x00u);
}

static uint32_t fmc_power_wake(void)
{
    if ((PWR(0x14u) & PWR_FMC_DOM) == 0u) return 0u;
    uint32_t r = 1u;
    PWR(0x1cu) = 0x00140065u;
    PWR(0x100u) &= ~PWR_FMC_DOM;
    PWR(0x0cu) = PWR_FMC_DOM;
    dsb();
    if (wait_eq32(&PWR(0x14u), PWR_FMC_DOM, 0u, FMC_WAIT_US) != 0) r = 2u;
    ndelay_us(1000u);
    PWR(0x100u) |= PWR_FMC_DOM;
    dsb();
    return r;
}

static void fmc_nand_pins(void)
{
    GPIO(0xc0u)  = (GPIO(0xc0u)  & 0x0fu)       | 0x22222220u;
    GPIO(0xe0u)  = 0x22222222u;
    GPIO(0xf4u) |= 0xfeu;
    GPIO(0x100u) = (GPIO(0x100u) & 0xff0000f0u) | 0x00333302u;
    GPIO(0x114u) |= 1u;
    dsb();
}

static void fmc_recover(void)
{
    (void)fmc_ctl_init();
    if (fmc_latch() == FMC_CS_PROBE) return;
    CLK(0x1cu) = (CLK(0x1cu) & 0xffffu) | 0x10050000u;
    dsb();
    ndelay_us(100u);
    if (fmc_latch() == FMC_CS_PROBE) return;
    if (fmc_power_wake() == 1u) ndelay_us(2000u);
    if (fmc_latch() == FMC_CS_PROBE) return;
    CLK(0x4cu) &= ~CLK_G4C_MASK;
    CLK(0x68u) &= ~CLK_G68_MASK;
    dsb();
    ndelay_us(100u);
    (void)fmc_latch();
}

static uint8_t g_last_feat_st = 0xffu;

static int fmc_ppn_set_feature(unsigned ce, uint16_t feat, uint32_t val)
{
    g_last_feat_st = 0xffu;
    fmc_sel(ce, FMC_SLOW_TM);
    int r = fmc_cmd(0xefu);
    if (!r) r = fmc_addr_lo(2u, feat);
    if (!r) {
        FMC(0x00u) |= (1u << 25);
        FMC(0x00u) &= 0xfefffbffu;
        FMC(0x14u) = 1u;
        FMC(0x24u) = 0u;
        FMC(0x04u) = 0x2e0u;
        FMC(0x80u) = val;
        FMC(0x48u) = 0x00100000u;
        FMC(0x04u) = 0x20u;
        FMC(0x00u) &= ~(1u << 25);
        FMC(0x30u) = 3u;
        FMC(0x14u) = 0x100u;
        FMC(0x04u) = 0x000100e4u;
        dsb();
        r = fmc_wt(8u);
    }
    if (!r) r = fmc_cmd(0xe7u);
    if (!r) r = fmc_cmd(0x77u);
    if (!r) r = fmc_cmd(0x7du);
    if (!r) {
        FMC(0x48u) = FMC_POLL_BIT;
        FMC(0x04u) = 0xeau;
        dsb();
        if (wait_any32(&FMC(0x48u), FMC_POLL_BIT, 100000u) != 0) r = -1;
        FMC(0x04u) = 0x20u;
        FMC(0x48u) = FMC_POLL_BIT;
        g_last_feat_st = (uint8_t)(FMC(0x4cu) & 0xffu);
        FMC(0x48u) = 0x01000000u;
        dsb();
    }
    if (!r) r = fmc_cmd(0x77u);
    if (r != 0) fmc_quiesce();
    else fmc_desel();
    return r;
}

static void fmc_ppn_clear_err(unsigned ce)
{
    fmc_quiesce();
    fmc_sel(ce, FMC_TM_STATUS);
    (void)fmc_cmd(0x77u);
    fmc_desel();
    (void)fmc_ctl_init();
    FMC(0x38u) = 7u;
    dsb();
}

static void ppn_wake_all_ces(const struct n31r_hdr *h)
{
    /* Reset all CEs before enabling active power state on each CE */
    for (unsigned ci = 0; ci < h->num_ces; ci++) {
        unsigned ce = h->ce_map[ci];
        fmc_sel(ce, FMC_SLOW_TM);
        ndelay_us(10u);
        (void)fmc_cmd(0xffu);
        fmc_desel();
    }
    ndelay_us(50000u);
    for (unsigned ci = 0; ci < h->num_ces; ci++) {
        (void)fmc_ppn_set_feature(h->ce_map[ci], PPN_FEAT_POWER_STATE, 2u);
    }
}

static int fmc_probe_ce(unsigned ce, uint32_t *out_lo, uint32_t *out_hi, uint32_t *out_pv)
{
    uint32_t p[2] = { 0, 0 };
    fmc_sel(ce, FMC_RUN_TM);
    if (!fmc_cmd(0x90u) && !fmc_addr_lo(1u, 0u))
        (void)fmc_data_in(p, 8u);
    fmc_desel();
    if ((p[0] & 0xffffffu) != 0x4e5050u) {
        for (unsigned t = 0; t < 2u; t++) {
            uint32_t tm = (t == 1u) ? FMC_RUN_TM : FMC_SLOW_TM;
            if (t == 0u) {
                fmc_sel(ce, tm);
                ndelay_us(10u);
                (void)fmc_cmd(0xffu);
                ndelay_us(50000u);
            }
            p[0] = p[1] = 0;
            fmc_sel(ce, tm);
            if (!fmc_cmd(0x90u) && !fmc_addr_lo(1u, 0u))
                (void)fmc_data_in(p, 8u);
            fmc_desel();
            if ((p[0] & 0xffffffu) == 0x4e5050u)
                break;
        }
    }
    if ((p[0] & 0xffffffu) != 0x4e5050u) return -1;
    *out_lo = p[0];
    *out_hi = p[1];
    *out_pv = ((p[0] >> 24) << 16) | ((p[1] & 0xffu) << 8) | ((p[1] >> 8) & 0xffu);
    return 0;
}

static int fmc_poll_status_timeout(uint8_t *out_st, uint32_t timeout_us)
{
    FMC(0x48u) = FMC_POLL_BIT;
    FMC(0x04u) = 0x00cau;
    dsb();
    int r = wait_any32(&FMC(0x48u), FMC_POLL_BIT, timeout_us);
    uint8_t st = (uint8_t)(FMC(0x4cu) & 0xffu);
    FMC(0x04u) = 0x00030020u;
    FMC(0x48u) = FMC_STAT_POLL_CLR;
    dsb();
    if (out_st) *out_st = st;
    return r;
}

static void fmc_ppn_epilogue(void)
{
    if (!fmc_cmd(0x77u) && !fmc_cmd(0x79u)) {
        for (unsigned tries = 0; tries < 256u; tries++) {
            uint8_t st = 0;
            if (fmc_poll_status_timeout(&st, FMC_WAIT_US) != 0) break;
            if ((st & PPN_CTRL_IDLE_MASK) == PPN_CTRL_IDLE_MASK) break;
            ndelay_us(2u);
        }
    }
    FMC(0x00u) = FMC_CS_PROBE;
    dsb();
}

static int fmc_pio_read_meta(unsigned ce, uint32_t row, uint32_t out_meta[4], uint8_t *out_st)
{
    FMC(0x38u) = 7u;
    fmc_sel(ce, FMC_TM_READ_DMA);
    FMC(0x48u) = 0x0ff00ffeu;
    FMC(0x81cu) = 1u;
    dsb();

    int r = fmc_cmd(0x0au);
    if (!r) r = fmc_addr_full(8u, 0x00001010u, row);
    if (!r) r = fmc_cmd(0x37u);
    if (!r) r = fmc_cmd(0x77u);
    if (!r) r = fmc_cmd(0x7du);

    uint8_t st = 0;
    if (!r) r = fmc_poll_status_timeout(&st, FMC_WAIT_US);
    if (out_st) *out_st = st;
    int st_fail = (!r && (st & 0x10u)) ? 1 : 0;
    if (!r && !st_fail) r = fmc_cmd(0x7au);

    if (!r && !st_fail) {
        r = fmc_data_in(out_meta, 16u);
        uint32_t *dst = (uint32_t *)(void *)g_sect_buf;
        for (unsigned k = 0; !r && k < 4u; k++)
            r = fmc_data_in(dst + 256u * k, 1024u);
    }
    fmc_ppn_epilogue();
    if (r != 0 || st_fail)
        fmc_ppn_clear_err(ce);
    if (r != 0) return -1;
    return st_fail ? -2 : 0;
}

static inline uint64_t meta_seq(uint32_t m0, uint32_t m1)
{
    return ((uint64_t)m1 << 16) | ((uint64_t)(m0 >> 16) & 0xffffULL);
}

static inline int is_erased_meta(const uint32_t m[4])
{
    return m[0] == 0xffffffffu && m[1] == 0xffffffffu &&
           m[2] == 0xffffffffu && m[3] == 0xffffffffu;
}

#if ENABLE_ERASE
static int fmc_ppn_wait_idle(unsigned ce)
{
    fmc_sel(ce, FMC_TM_STATUS);
    FMC(0x48u) = 0x0ff00ffeu;
    dsb();
    int r = fmc_cmd(0x77u);
    if (!r) r = fmc_cmd(0x79u);
    uint8_t st = 0;
    for (unsigned tries = 0; !r && tries < 1024u; tries++) {
        if (fmc_poll_status_timeout(&st, FMC_WAIT_US) != 0) { r = -1; break; }
        if ((st & PPN_CTRL_IDLE_MASK) == PPN_CTRL_IDLE_MASK) break;
        ndelay_us(10u);
    }
    fmc_desel();
    if (r != 0 || (st & 0x10u)) fmc_ppn_clear_err(ce);
    return r;
}

static int erase_band_all_banks(const struct n31r_hdr *h, uint32_t band)
{
    if (band < 1u || band >= h->die_blocks) return -1;

    /* Pre-erase all-bank 0x1F checkpoint guard */
    for (unsigned ci = 0; ci < h->num_ces; ci++) {
        unsigned ce = h->ce_map[ci];
        for (unsigned die = 0; die < h->dies_per_ce; die++) {
            uint32_t row = (die << h->die_shift) | (band << h->page_bits);
            uint32_t chk[4] = { 0, 0, 0, 0 };
            uint8_t st = 0;
            if (fmc_pio_read_meta(ce, row, chk, &st) == 0 && !is_erased_meta(chk)) {
                if ((chk[0] & 0xffu) == META_TYPE_CKPT)
                    return -3; /* NEVER erase a checkpoint band! */
            }
        }
    }

    int err = 0;
    for (unsigned die_base = 0; die_base < h->dies_per_ce && err == 0; die_base += 4u) {
        unsigned batch = h->dies_per_ce - die_base;
        if (batch > 4u) batch = 4u;

        for (unsigned ci = 0; ci < h->num_ces; ci++) {
            unsigned ce = h->ce_map[ci];
            (void)fmc_ppn_wait_idle(ce);
            for (unsigned k = 0; k < batch; k++) {
                uint32_t row = ((die_base + k) << h->die_shift) | (band << h->page_bits);
                fmc_sel(ce, FMC_TM_WRITE);
                FMC(0x48u) = 0x0ff00ffeu;
                dsb();
                int r = fmc_cmd((k + 1u == batch) ? PPN_CMD_ERASE_LAST : PPN_CMD_ERASE);
                if (!r) r = fmc_addr_lo(4u, row);
                if (!r) r = fmc_cmd(PPN_CMD_ERASE_EXEC);
                fmc_desel_wr();
                if (r != 0) {
                    fmc_quiesce();
                    return -1;
                }
            }
        }

        for (unsigned ci = 0; ci < h->num_ces; ci++) {
            unsigned ce = h->ce_map[ci];
            fmc_sel(ce, FMC_TM_STATUS);
            FMC(0x48u) = 0x0ff00ffeu;
            dsb();
            int ce_err = 0;
            for (unsigned k = 0; k < batch; k++) {
                uint8_t st = 0;
                if (fmc_cmd(0x77u) != 0 || fmc_cmd(0x7du) != 0 ||
                    fmc_poll_status_timeout(&st, FMC_ERASE_WAIT_US) != 0) {
                    ce_err = -1;
                    break;
                }
                if ((st & PPN_ST_ERASE_CHK_MASK) != PPN_ST_READY)
                    ce_err = -2;
            }
            (void)fmc_cmd(0x77u);
            fmc_desel_wr();
            if (ce_err == -2) fmc_ppn_clear_err(ce);
            if (ce_err != 0) err = ce_err;
        }
    }
    fmc_desel();
    return err;
}
#endif

static int is_adjacent_same_band(unsigned ce0, uint32_t row_a, uint32_t row_b)
{
    uint32_t ma[4] = {0}, mb[4] = {0};
    uint8_t st = 0;
    if (fmc_pio_read_meta(ce0, row_a, ma, &st) != 0 || is_erased_meta(ma))
        return 0;
    if (fmc_pio_read_meta(ce0, row_b, mb, &st) != 0 || is_erased_meta(mb))
        return 0;
    if ((ma[0] & 0xffu) != META_TYPE_DATA || (mb[0] & 0xffu) != META_TYPE_DATA)
        return 0;
    uint64_t sa = meta_seq(ma[0], ma[1]);
    uint64_t sb = meta_seq(mb[0], mb[1]);
    return (sb > sa && (sb - sa) <= 128ULL) ? 1 : 0;
}

static uint32_t detect_pages_per_block(unsigned ce0)
{
    unsigned cont_128 = 0, cont_256 = 0;
    /* Probe sequence continuity across 128-page and 256-page boundaries */
    for (unsigned k = 1u; k <= 48u; k++) {
        if (is_adjacent_same_band(ce0, k * 256u + 127u, k * 256u + 128u))
            cont_128++;
        if (is_adjacent_same_band(ce0, k * 512u + 255u, k * 512u + 256u))
            cont_256++;
        if (cont_128 >= 4u && cont_256 >= 4u)
            return 512u;
    }
    if (cont_256 >= 2u) return 512u;
    if (cont_128 >= 2u) return 256u;
    return 128u;
}

static uint32_t ceil_log2_u32(uint32_t v)
{
    uint32_t b = 0;
    uint32_t p = 1u;
    while (p < v && b < 16u) { p <<= 1; b++; }
    return b;
}

void recovery_main(void)
{
    struct n31r_report *rep = (struct n31r_report *)(uintptr_t)N31R_REPORT_ADDR;
    uint32_t *clr = (uint32_t *)(void *)rep;
    for (unsigned i = 0; i < (uint32_t)(sizeof(*rep) / 4u); i++)
        clr[i] = 0u;

    uint32_t t_start = USEC;
    struct n31r_hdr *h = &rep->hdr;
    h->magic   = N31R_MAGIC;
    h->version = N31R_VERSION;
    h->mode    = ENABLE_ERASE ? 1u : 0u;
    h->state   = N31R_STATE_OK;

    /* 1. Wake and initialize FMC */
    if (fmc_latch() != FMC_CS_PROBE) {
        fmc_recover();
        fmc_nand_pins();
    }
    (void)fmc_ctl_init();
    FMC(0x38u) = 7u;
    dsb();

    /* 2. Probe active CEs */
    for (unsigned pass = 0; pass < 2u && h->num_ces == 0u; pass++) {
        if (pass == 1u) fmc_nand_pins();
        for (unsigned ce = 0; ce < 8u && h->num_ces < 4u; ce++) {
            uint32_t lo = 0, hi = 0, pv = 0;
            if (fmc_probe_ce(ce, &lo, &hi, &pv) == 0) {
                unsigned idx = h->num_ces;
                h->ce_map[idx] = (uint8_t)ce;
                if (idx < 2u) {
                    h->id_lo[idx] = lo;
                    h->id_hi[idx] = hi;
                }
                if (h->proto_ver == 0u) h->proto_ver = pv;
                h->num_ces++;
            }
        }
    }

    if (h->num_ces == 0u) {
        h->state = N31R_STATE_NO_NAND;
        h->elapsed_us = USEC - t_start;
        return;
    }

    uint32_t maj = (h->proto_ver >> 16) & 0xffu;
    uint32_t min = (h->proto_ver >> 8) & 0xffu;
    if (!(maj > 1u || (maj == 1u && min >= 5u))) {
        h->state = N31R_STATE_BAD_PROTO;
        h->elapsed_us = USEC - t_start;
        return;
    }

    /* Wake all dies on discovered CEs */
    ppn_wake_all_ces(h);

    /* Detect pages_per_block */
    h->pages_per_block = detect_pages_per_block(h->ce_map[0]);
    h->page_bits = ceil_log2_u32(h->pages_per_block);

    /* Scan block page 0 on CE0 die 0 to find die_blocks and latest checkpoint */
    uint64_t max_ckpt_seq = 0;
    uint32_t max_ckpt_blk = 0;
    uint32_t die_blocks = N31R_MAX_BLOCKS;
    unsigned consec_err = 0;

    for (uint32_t b = 0; b < N31R_MAX_BLOCKS; b++) {
        uint32_t m[4] = { 0, 0, 0, 0 };
        uint8_t st = 0;
        int rc = fmc_pio_read_meta(h->ce_map[0], b << h->page_bits, m, &st);
        if (rc != 0 && b >= 1024u) {
            consec_err++;
            if (consec_err >= 4u) {
                die_blocks = b - consec_err + 1u;
                break;
            }
        } else {
            consec_err = 0;
        }

        struct n31r_blk_rec *rec = &rep->blks[b];
        rec->p0_m0 = m[0];
        rec->p0_m1 = m[1];
        rec->p0_m2 = m[2];
        rec->p0_m3 = m[3];
        if (rc != 0) {
            rec->p0_rc = N31R_RC_ERR;
        } else if (is_erased_meta(m)) {
            rec->p0_rc = N31R_RC_ERASED;
        } else {
            rec->p0_rc = N31R_RC_OK;
            uint8_t tag = (uint8_t)(m[0] & 0xffu);
            if (tag == META_TYPE_CKPT) {
                rec->flags |= N31R_BLK_ANY_CKPT;
                uint64_t seq = meta_seq(m[0], m[1]);
                if (seq > max_ckpt_seq) {
                    max_ckpt_seq = seq;
                    max_ckpt_blk = b;
                }
            }
        }
    }

    h->die_blocks = die_blocks;
    h->block_bits = ceil_log2_u32(die_blocks);
    if (h->block_bits < 11u) h->block_bits = 11u;
    h->die_shift = h->page_bits + h->block_bits;

    /* Re-wake CEs after boundary probe */
    ppn_wake_all_ces(h);

    /* Detect dies_per_ce across sample data bands */
    uint32_t sample_blks[16];
    unsigned n_samples = 0;
    for (uint32_t b = 4u; b < die_blocks && n_samples < 16u; b++) {
        if (rep->blks[b].p0_rc == N31R_RC_OK &&
            (rep->blks[b].p0_m0 & 0xffu) == META_TYPE_DATA &&
            (rep->blks[b].p0_m0 != 0u || rep->blks[b].p0_m1 != 0u)) {
            sample_blks[n_samples++] = b;
        }
    }

    uint32_t best_dies = 1u;
    uint32_t best_shift = h->die_shift;
    for (uint32_t cand_shift = h->die_shift; cand_shift <= h->die_shift + 1u; cand_shift++) {
        uint32_t max_d_for_shift = 1u;
        for (unsigned si = 0; si < n_samples; si++) {
            uint32_t sb = sample_blks[si];
            uint32_t d_ok = 1u;
            for (uint32_t d = 1u; d < 8u; d++) {
                uint32_t m[4] = { 0, 0, 0, 0 };
                uint8_t st = 0;
                uint32_t row = (d << cand_shift) | (sb << h->page_bits);
                if (fmc_pio_read_meta(h->ce_map[0], row, m, &st) == 0 &&
                    !is_erased_meta(m) && (m[0] & 0xffu) == META_TYPE_DATA &&
                    (m[0] != 0u || m[1] != 0u)) {
                    uint64_t s0 = meta_seq(rep->blks[sb].p0_m0, rep->blks[sb].p0_m1);
                    uint64_t sd = meta_seq(m[0], m[1]);
                    if (sd > s0 && (sd - s0) <= 64ULL) {
                        d_ok = d + 1u;
                    } else {
                        break;
                    }
                } else {
                    break;
                }
            }
            if (d_ok > max_d_for_shift)
                max_d_for_shift = d_ok;
            if (max_d_for_shift >= 8u)
                break;
        }
        if (max_d_for_shift > best_dies) {
            best_dies = max_d_for_shift;
            best_shift = cand_shift;
            break;
        }
    }
    h->die_shift   = best_shift;
    h->block_bits  = best_shift - h->page_bits;
    h->dies_per_ce = best_dies;
    h->num_banks   = h->num_ces * h->dies_per_ce;

    /* Detect sects_per_page (4 for 16K, 2 for 8K) from bank sequence stride */
    h->sects_per_page = 4u;
    if (n_samples > 0u && h->num_banks >= 2u) {
        unsigned b1_ce  = (h->dies_per_ce >= 2u) ? h->ce_map[0] : h->ce_map[1];
        unsigned b1_die = (h->dies_per_ce >= 2u) ? 1u : 0u;
        unsigned votes_2 = 0, votes_4 = 0;
        for (unsigned si = 0; si < n_samples; si++) {
            uint32_t sb = sample_blks[si];
            uint64_t s0 = meta_seq(rep->blks[sb].p0_m0, rep->blks[sb].p0_m1);
            uint32_t m1[4] = { 0, 0, 0, 0 };
            uint8_t st = 0;
            uint32_t r1 = (b1_die << h->die_shift) | (sb << h->page_bits);
            if (fmc_pio_read_meta(b1_ce, r1, m1, &st) == 0 && !is_erased_meta(m1) &&
                (m1[0] & 0xffu) == META_TYPE_DATA) {
                uint64_t s1 = meta_seq(m1[0], m1[1]);
                if (s1 > s0 && (s1 - s0) == 2ULL) votes_2++;
                else if (s1 > s0 && (s1 - s0) == 4ULL) votes_4++;
            }
        }
        if (votes_2 > votes_4)
            h->sects_per_page = 2u;
    }

    uint32_t band_slots = h->pages_per_block * h->num_banks * h->sects_per_page;
    uint32_t page_bytes = h->sects_per_page * 4096u;
    h->max_index_pages  = (((band_slots * 16u) + page_bytes - 1u) / page_bytes) + 1u;
    h->max_ckpt_blk     = max_ckpt_blk;
    h->max_ckpt_seq_lo  = (uint32_t)(max_ckpt_seq & 0xffffffffULL);
    h->max_ckpt_seq_hi  = (uint32_t)(max_ckpt_seq >> 32);

    if (max_ckpt_seq == 0ULL) {
        h->state = N31R_STATE_NO_CKPT;
        h->elapsed_us = USEC - t_start;
        return;
    }

    /* Inspect post-checkpoint bands across all banks */
    uint32_t last_pg = h->pages_per_block - 1u;

    for (uint32_t b = 1u; b < die_blocks; b++) {
        struct n31r_blk_rec *rec = &rep->blks[b];
        if (rec->p0_rc != N31R_RC_OK)
            continue;
        uint8_t tag0 = (uint8_t)(rec->p0_m0 & 0xffu);
        uint64_t seq0 = meta_seq(rec->p0_m0, rec->p0_m1);
        if (tag0 == META_TYPE_CKPT || seq0 <= max_ckpt_seq)
            continue;

        /* Check closing index metadata from highest bank downward */
        rec->lp_rc = N31R_RC_ERASED;
        rec->lp_m0 = rec->lp_m1 = rec->lp_m2 = rec->lp_m3 = 0xffffffffu;
        int got_lp = 0;
        for (int ci = (int)h->num_ces - 1; ci >= 0; ci--) {
            unsigned ce = h->ce_map[ci];
            for (int die = (int)h->dies_per_ce - 1; die >= 0; die--) {
                uint32_t lp_row = ((uint32_t)die << h->die_shift) | (b << h->page_bits) | last_pg;
                uint32_t lm[4] = { 0, 0, 0, 0 };
                uint8_t st = 0;
                int lrc = fmc_pio_read_meta(ce, lp_row, lm, &st);
                if (lrc == 0 && !is_erased_meta(lm)) {
                    if (!got_lp) {
                        rec->lp_m0 = lm[0];
                        rec->lp_m1 = lm[1];
                        rec->lp_m2 = lm[2];
                        rec->lp_m3 = lm[3];
                        rec->lp_rc = N31R_RC_OK;
                        got_lp = 1;
                    }
                    if ((lm[0] & 0xffu) == META_TYPE_INDEX) {
                        uint32_t idx_slots = ((lm[0] >> 8) & 0xffu) >> 1;
                        uint32_t idx_pages = idx_slots / h->sects_per_page;
                        if (idx_pages > h->max_index_pages)
                            rec->flags |= N31R_BLK_OVERSZ_IDX;
                    }
                }
            }
        }

        /* Check page 0 metadata across active banks */
        int all_ios = 1;
        unsigned good_banks = 0;
        uint64_t base_seq = 0;
        for (unsigned ci = 0; ci < h->num_ces; ci++) {
            unsigned ce = h->ce_map[ci];
            for (unsigned die = 0; die < h->dies_per_ce; die++) {
                uint32_t row = (die << h->die_shift) | (b << h->page_bits);
                uint32_t bm[4] = { 0, 0, 0, 0 };
                uint8_t bst = 0;
                if (fmc_pio_read_meta(ce, row, bm, &bst) != 0 || is_erased_meta(bm)) {
                    continue;
                }
                uint8_t btag = (uint8_t)(bm[0] & 0xffu);
                uint8_t bflg = (uint8_t)((bm[0] >> 8) & 0xffu);
                if (btag == META_TYPE_CKPT)
                    rec->flags |= N31R_BLK_ANY_CKPT;
                if (btag != META_TYPE_DATA || bflg != 0x00u || bm[3] != bm[1])
                    all_ios = 0;
                uint64_t bseq = meta_seq(bm[0], bm[1]);
                if (good_banks == 0u) base_seq = bseq;
                else if (bseq != base_seq + (uint64_t)(good_banks * h->sects_per_page))
                    all_ios = 0;
                good_banks++;
            }
        }
        unsigned min_banks = (h->num_banks >= 2u) ? 2u : 1u;
        if (all_ios && good_banks >= min_banks && !(rec->flags & N31R_BLK_ANY_CKPT))
            rec->flags |= N31R_BLK_IOS_BANKS;
    }

#if ENABLE_ERASE && defined(N31R_TARGET_COUNT)
    h->target_count = N31R_TARGET_COUNT;
    for (unsigned i = 0; i < N31R_TARGET_COUNT && i < N31R_MAX_TARGETS; i++) {
        uint32_t band   = k_n31r_targets[i].band;
        uint32_t exp_m0 = k_n31r_targets[i].exp_m0;
        uint32_t exp_m1 = k_n31r_targets[i].exp_m1;
        h->target_bands[i] = band;

        if (band < 1u || band >= die_blocks) {
            h->target_status[i] = 2u;
            h->state = N31R_STATE_MISMATCH;
            break;
        }
        struct n31r_blk_rec *rec = &rep->blks[band];
        if (rec->flags & N31R_BLK_ANY_CKPT) {
            h->target_status[i] = 3u;
            h->state = N31R_STATE_MISMATCH;
            break;
        }
        if (rec->p0_rc != N31R_RC_OK || rec->p0_m0 != exp_m0 || rec->p0_m1 != exp_m1) {
            h->target_status[i] = 2u;
            h->state = N31R_STATE_MISMATCH;
            break;
        }
        int erc = erase_band_all_banks(h, band);
        if (erc == -3) {
            h->target_status[i] = 3u;
            h->state = N31R_STATE_MISMATCH;
            break;
        }
        if (erc != 0) {
            h->target_status[i] = 4u;
            h->state = N31R_STATE_ERASE_ERR;
            break;
        }
        /* Post-erase blank verification across all banks */
        int all_blank = 1;
        for (unsigned ci = 0; ci < h->num_ces; ci++) {
            for (unsigned die = 0; die < h->dies_per_ce; die++) {
                uint32_t row = (die << h->die_shift) | (band << h->page_bits);
                uint32_t vm[4] = { 0, 0, 0, 0 };
                uint8_t vst = 0;
                if (fmc_pio_read_meta(h->ce_map[ci], row, vm, &vst) != 0 || !is_erased_meta(vm))
                    all_blank = 0;
            }
        }
        if (!all_blank) {
            h->target_status[i] = 5u;
            h->state = N31R_STATE_ERASE_ERR;
            break;
        }
        h->target_status[i] = 1u;
        h->erased_count++;
    }
#endif

    /* 8. Final checkpoint integrity check */
    {
        uint32_t cm[4] = { 0, 0, 0, 0 };
        uint8_t cst = 0;
        if (fmc_pio_read_meta(h->ce_map[0], max_ckpt_blk << h->page_bits, cm, &cst) == 0)
            h->post_ckpt_m0 = cm[0];
    }

    h->elapsed_us = USEC - t_start;
}
