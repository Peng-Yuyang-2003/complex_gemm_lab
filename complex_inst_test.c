#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    int16_t real;
    int16_t imag;
} Complex16;

static uint32_t
pack_complex(int16_t real, int16_t imag)
{
    return (uint32_t)(uint16_t)real | ((uint32_t)(uint16_t)imag << 16);
}

static Complex16
unpack_complex(uint32_t value)
{
    Complex16 out;
    out.real = (int16_t)(value & 0xffff);
    out.imag = (int16_t)(value >> 16);
    return out;
}

static uint32_t
software_complex_add(uint32_t a, uint32_t b)
{
    Complex16 x = unpack_complex(a);
    Complex16 y = unpack_complex(b);
    return pack_complex((int16_t)(x.real + y.real),
                        (int16_t)(x.imag + y.imag));
}

static uint32_t
software_complex_mul(uint32_t a, uint32_t b)
{
    Complex16 x = unpack_complex(a);
    Complex16 y = unpack_complex(b);
    int32_t real = (int32_t)x.real * y.real - (int32_t)x.imag * y.imag;
    int32_t imag = (int32_t)x.real * y.imag + (int32_t)x.imag * y.real;
    return pack_complex((int16_t)real, (int16_t)imag);
}

static uint32_t
custom_complex_add(uint32_t a, uint32_t b)
{
    uint32_t res;
    asm volatile(".insn r 0x2b, 6, 6, %0, %1, %2"
                 : "=r"(res)
                 : "r"(a), "r"(b));
    return res;
}

static uint32_t
custom_complex_mul(uint32_t a, uint32_t b)
{
    uint32_t res;
    asm volatile(".insn r 0x2b, 6, 7, %0, %1, %2"
                 : "=r"(res)
                 : "r"(a), "r"(b));
    return res;
}

static uint32_t
complex_add(uint32_t a, uint32_t b, int use_custom)
{
    return use_custom ? custom_complex_add(a, b)
                      : software_complex_add(a, b);
}

static uint32_t
complex_mul(uint32_t a, uint32_t b, int use_custom)
{
    return use_custom ? custom_complex_mul(a, b)
                      : software_complex_mul(a, b);
}

static void
print_complex(const char *name, uint32_t value)
{
    Complex16 x = unpack_complex(value);
    printf("%s = %d + %di (0x%08x)\n", name, x.real, x.imag, value);
}

int
main(int argc, char **argv)
{
    int use_custom = 0;
    if (argc >= 2 && strcmp(argv[1], "custom") == 0) {
        use_custom = 1;
    } else if (argc >= 2 && strcmp(argv[1], "software") == 0) {
        use_custom = 0;
    } else {
        printf("usage: %s software|custom\n", argv[0]);
        return 1;
    }

    uint32_t a = pack_complex(1, 2);
    uint32_t b = pack_complex(3, 4);
    uint32_t sum = complex_add(a, b, use_custom);
    uint32_t product = complex_mul(a, b, use_custom);

    print_complex("a", a);
    print_complex("b", b);
    print_complex("a + b", sum);
    print_complex("a * b", product);

    return 0;
}
