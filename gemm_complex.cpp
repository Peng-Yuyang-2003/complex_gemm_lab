#include <stdint.h>
#include <stdio.h>
#include <string.h>

#ifndef MAX_M
#define MAX_M 128
#endif

#ifndef MAX_N
#define MAX_N 1024
#endif

#ifndef MAX_K
#define MAX_K 512
#endif

typedef enum {
    ORDER_MNK,
    ORDER_MKN,
    ORDER_NMK,
    ORDER_BLOCKED_N,
    ORDER_KMN,
} Order;

typedef struct {
    int m;
    int n;
    int k;
    int tile_n;
    Order order;
    int use_custom;
} Config;

static uint32_t A_matrix[MAX_M * MAX_K];
static uint32_t B_matrix[MAX_K * MAX_N];
static uint32_t C_matrix[MAX_M * MAX_N];

#define A_AT(cfg, m, k) (A_matrix[(m) * (cfg)->k + (k)])
#define B_AT(cfg, k, n) (B_matrix[(k) * (cfg)->n + (n)])
#define C_AT(cfg, m, n) (C_matrix[(m) * (cfg)->n + (n)])

static int
parse_uint_arg(const char *s, int *out)
{
    int value = 0;
    int i = 0;
    if (s[0] == '\0') {
        return 0;
    }
    while (s[i] != '\0') {
        if (s[i] < '0' || s[i] > '9') {
            return 0;
        }
        value = value * 10 + (s[i] - '0');
        ++i;
    }
    *out = value;
    return 1;
}

static const char *
order_name(Order order)
{
    switch (order) {
      case ORDER_MNK:
        return "mnk";
      case ORDER_MKN:
        return "mkn";
      case ORDER_NMK:
        return "nmk";
      case ORDER_BLOCKED_N:
        return "blocked_n";
      case ORDER_KMN:
        return "kmn";
    }
    return "unknown";
}

static int
parse_order(const char *s, Order *order)
{
    if (strcmp(s, "mnk") == 0) {
        *order = ORDER_MNK;
    } else if (strcmp(s, "mkn") == 0) {
        *order = ORDER_MKN;
    } else if (strcmp(s, "nmk") == 0) {
        *order = ORDER_NMK;
    } else if (strcmp(s, "blocked_n") == 0) {
        *order = ORDER_BLOCKED_N;
    } else if (strcmp(s, "kmn") == 0) {
        *order = ORDER_KMN;
    } else {
        return 0;
    }
    return 1;
}

static void
print_usage(void)
{
    puts("usage: gemm_complex [--m M] [--n N] [--k K] "
         "[--order mnk|mkn|nmk|blocked_n|kmn] "
         "[--kernel custom|software] [--tile-n N]");
}

static int
parse_args(int argc, char **argv, Config *cfg)
{
    cfg->m = 32;
    cfg->n = 1024;
    cfg->k = 32;
    cfg->tile_n = 16;
    cfg->order = ORDER_MKN;
    cfg->use_custom = 1;

    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--help") == 0) {
            print_usage();
            return 0;
        } else if (strcmp(argv[i], "--m") == 0 && i + 1 < argc) {
            if (!parse_uint_arg(argv[++i], &cfg->m)) {
                return 0;
            }
        } else if (strcmp(argv[i], "--n") == 0 && i + 1 < argc) {
            if (!parse_uint_arg(argv[++i], &cfg->n)) {
                return 0;
            }
        } else if (strcmp(argv[i], "--k") == 0 && i + 1 < argc) {
            if (!parse_uint_arg(argv[++i], &cfg->k)) {
                return 0;
            }
        } else if (strcmp(argv[i], "--tile-n") == 0 && i + 1 < argc) {
            if (!parse_uint_arg(argv[++i], &cfg->tile_n)) {
                return 0;
            }
        } else if (strcmp(argv[i], "--order") == 0 && i + 1 < argc) {
            if (!parse_order(argv[++i], &cfg->order)) {
                return 0;
            }
        } else if (strcmp(argv[i], "--kernel") == 0 && i + 1 < argc) {
            ++i;
            if (strcmp(argv[i], "custom") == 0) {
                cfg->use_custom = 1;
            } else if (strcmp(argv[i], "software") == 0) {
                cfg->use_custom = 0;
            } else {
                return 0;
            }
        } else {
            return 0;
        }
    }

    return cfg->m > 0 && cfg->m <= MAX_M &&
           cfg->n > 0 && cfg->n <= MAX_N &&
           cfg->k > 0 && cfg->k <= MAX_K &&
           cfg->tile_n > 0;
}

static void
print_mode(const Config *cfg)
{
    printf("mode: kernel=%s order=%s M=%d N=%d K=%d tile_n=%d\n",
           cfg->use_custom ? "custom" : "software",
           order_name(cfg->order),
           cfg->m,
           cfg->n,
           cfg->k,
           cfg->tile_n);
}

static inline uint32_t
pack_complex(int16_t real, int16_t imag)
{
    return ((uint32_t)(uint16_t)imag << 16) | (uint16_t)real;
}

static inline uint32_t
custom_complex_add(uint32_t a, uint32_t b)
{
    uint32_t res;
    asm volatile(".insn r 0x2b, 6, 6, %0, %1, %2"
                 : "=r"(res)
                 : "r"(a), "r"(b));
    return res;
}

static inline uint32_t
custom_complex_mul(uint32_t a, uint32_t b)
{
    uint32_t res;
    asm volatile(".insn r 0x2b, 6, 7, %0, %1, %2"
                 : "=r"(res)
                 : "r"(a), "r"(b));
    return res;
}

static inline uint32_t
software_complex_add(uint32_t a, uint32_t b)
{
    int16_t ar = (int16_t)(a & 0xffff);
    int16_t ai = (int16_t)(a >> 16);
    int16_t br = (int16_t)(b & 0xffff);
    int16_t bi = (int16_t)(b >> 16);
    return pack_complex((int16_t)(ar + br), (int16_t)(ai + bi));
}

static inline uint32_t
software_complex_mul(uint32_t a, uint32_t b)
{
    int16_t ar = (int16_t)(a & 0xffff);
    int16_t ai = (int16_t)(a >> 16);
    int16_t br = (int16_t)(b & 0xffff);
    int16_t bi = (int16_t)(b >> 16);
    int32_t real = (int32_t)ar * br - (int32_t)ai * bi;
    int32_t imag = (int32_t)ar * bi + (int32_t)ai * br;
    return pack_complex((int16_t)real, (int16_t)imag);
}

static void
init_matrices(const Config *cfg)
{
    for (int m = 0; m < cfg->m; ++m) {
        for (int k = 0; k < cfg->k; ++k) {
            int16_t real = (int16_t)((m + 3 * k) % 7 - 3);
            int16_t imag = (int16_t)((2 * m + k) % 5 - 2);
            A_AT(cfg, m, k) = pack_complex(real, imag);
        }
    }

    for (int k = 0; k < cfg->k; ++k) {
        for (int n = 0; n < cfg->n; ++n) {
            int16_t real = (int16_t)((k + n) % 9 - 4);
            int16_t imag = (int16_t)((3 * k + 2 * n) % 7 - 3);
            B_AT(cfg, k, n) = pack_complex(real, imag);
        }
    }

    for (int m = 0; m < cfg->m; ++m) {
        for (int n = 0; n < cfg->n; ++n) {
            C_AT(cfg, m, n) = 0;
        }
    }
}

static uint32_t
checksum(const Config *cfg)
{
    uint32_t sum = 0;
    for (int m = 0; m < cfg->m; ++m) {
        for (int n = 0; n < cfg->n; ++n) {
            sum ^= C_AT(cfg, m, n) + (uint32_t)((m + 1) * 131 + (n + 7));
            sum = (sum << 5) | (sum >> 27);
        }
    }
    return sum;
}

#define DECLARE_GEMM(SUFFIX, C_ADD_FN, C_MUL_FN) \
static void \
gemm_mnk_##SUFFIX(const Config *cfg) \
{ \
    for (int m = 0; m < cfg->m; ++m) { \
        for (int n = 0; n < cfg->n; ++n) { \
            for (int k = 0; k < cfg->k; ++k) { \
                uint32_t temp = C_MUL_FN(A_AT(cfg, m, k), B_AT(cfg, k, n)); \
                C_AT(cfg, m, n) = C_ADD_FN(C_AT(cfg, m, n), temp); \
            } \
        } \
    } \
} \
\
static void \
gemm_mkn_##SUFFIX(const Config *cfg) \
{ \
    for (int m = 0; m < cfg->m; ++m) { \
        for (int k = 0; k < cfg->k; ++k) { \
            uint32_t a = A_AT(cfg, m, k); \
            for (int n = 0; n < cfg->n; ++n) { \
                uint32_t temp = C_MUL_FN(a, B_AT(cfg, k, n)); \
                C_AT(cfg, m, n) = C_ADD_FN(C_AT(cfg, m, n), temp); \
            } \
        } \
    } \
} \
\
static void \
gemm_nmk_##SUFFIX(const Config *cfg) \
{ \
    for (int n = 0; n < cfg->n; ++n) { \
        for (int m = 0; m < cfg->m; ++m) { \
            for (int k = 0; k < cfg->k; ++k) { \
                uint32_t temp = C_MUL_FN(A_AT(cfg, m, k), B_AT(cfg, k, n)); \
                C_AT(cfg, m, n) = C_ADD_FN(C_AT(cfg, m, n), temp); \
            } \
        } \
    } \
} \
\
static void \
gemm_blocked_n_##SUFFIX(const Config *cfg) \
{ \
    for (int m = 0; m < cfg->m; ++m) { \
        for (int nb = 0; nb < cfg->n; nb += cfg->tile_n) { \
            int n_end = nb + cfg->tile_n; \
            if (n_end > cfg->n) { \
                n_end = cfg->n; \
            } \
            for (int k = 0; k < cfg->k; ++k) { \
                uint32_t a = A_AT(cfg, m, k); \
                for (int n = nb; n < n_end; ++n) { \
                    uint32_t temp = C_MUL_FN(a, B_AT(cfg, k, n)); \
                    C_AT(cfg, m, n) = C_ADD_FN(C_AT(cfg, m, n), temp); \
                } \
            } \
        } \
    } \
} \
\
static void \
gemm_kmn_##SUFFIX(const Config *cfg) \
{ \
    for (int k = 0; k < cfg->k; ++k) { \
        for (int m = 0; m < cfg->m; ++m) { \
            uint32_t a = A_AT(cfg, m, k); \
            for (int n = 0; n < cfg->n; ++n) { \
                uint32_t temp = C_MUL_FN(a, B_AT(cfg, k, n)); \
                C_AT(cfg, m, n) = C_ADD_FN(C_AT(cfg, m, n), temp); \
            } \
        } \
    } \
}

DECLARE_GEMM(custom, custom_complex_add, custom_complex_mul)
DECLARE_GEMM(software, software_complex_add, software_complex_mul)

static void
run_gemm_order(const Config *cfg)
{
    if (cfg->use_custom) {
        switch (cfg->order) {
          case ORDER_MNK:
            gemm_mnk_custom(cfg);
            break;
          case ORDER_MKN:
            gemm_mkn_custom(cfg);
            break;
          case ORDER_NMK:
            gemm_nmk_custom(cfg);
            break;
          case ORDER_BLOCKED_N:
            gemm_blocked_n_custom(cfg);
            break;
          case ORDER_KMN:
            gemm_kmn_custom(cfg);
            break;
        }
    } else {
        switch (cfg->order) {
          case ORDER_MNK:
            gemm_mnk_software(cfg);
            break;
          case ORDER_MKN:
            gemm_mkn_software(cfg);
            break;
          case ORDER_NMK:
            gemm_nmk_software(cfg);
            break;
          case ORDER_BLOCKED_N:
            gemm_blocked_n_software(cfg);
            break;
          case ORDER_KMN:
            gemm_kmn_software(cfg);
            break;
        }
    }
}

int
main(int argc, char **argv)
{
    Config cfg;
    if (!parse_args(argc, argv, &cfg)) {
        print_usage();
        return 1;
    }

    puts("start simulation.");
    print_mode(&cfg);
    init_matrices(&cfg);
    run_gemm_order(&cfg);

    uint32_t result = checksum(&cfg);
    printf("checksum=0x%08x\n", result);
    return 0;
}
