# 第三次实验：RISC-V 复数指令与 GEMM 性能实验步骤

默认当前目录是 gem5 根目录：

```bash
cd <gem5根目录>
```

实验目录：

```text
configs/complex_gemm_lab/
```

## 1. 实验文件和环境

从github上下载实验文件，解压到实验目录

确认文件存在：

```bash
ls configs/complex_gemm_lab
```

应至少看到：

```text
gemm_complex.cpp
riscv_minor_l1d.py
extract_stats.py
TEACHING.md
LAB_INSTRUCTIONS.md
实验三报告提交模板.doc
```

需要带 libc 的 RISC-V Linux 交叉编译器：

```bash
sudo apt install gcc-riscv64-linux-gnu
```

如果你修改了 `src/arch/riscv/isa/decoder.isa`，需要重新生成 RISC-V gem5：

```bash
sudo scons build/RISCV/gem5.opt -j$(nproc)
```

## 2. 修改 RISC-V decoder

本实验需要在 gem5 的 RISC-V decoder 中加入两条 custom 指令：

| 指令 | opcode | funct3 | funct7 | 语义 |
|---|---:|---:|---:|---|
| `cadd16` | `0x2b` | `6` | `6` | 复数加法 |
| `cmul16` | `0x2b` | `6` | `7` | 复数乘法 |

修改文件：

```text
src/arch/riscv/isa/decoder.isa
```

找到外层结构：

```text
decode QUADRANT default Unknown::unknown() {
    ...
    0x3: decode OPCODE5 {
        ...
    }
}
```

RISC-V 标准 32-bit 指令最低两位是 `11`，所以 gem5 会进入 `QUADRANT=0x3`。本实验使用的完整 opcode 是 `0x2b`，二进制是 `0101011`，去掉最低两位后得到：

```text
OPCODE5 = opcode[6:2] = 01010 = 0x0a
```

因此需要在 `0x3: decode OPCODE5 { ... }` 中添加 `0x0a: decode FUNCT3`。建议插在已有的 `0x0b: decode FUNCT3` 之前。

需要添加的完整代码如下：

```c++
        0x0a: decode FUNCT3 {
            format ROp {
                0x6: decode FUNCT7 {
                    0x06: cadd16({{
                        int16_t ar = static_cast<int16_t>(Rs1_uw & 0xffff);
                        int16_t ai = static_cast<int16_t>(Rs1_uw >> 16);
                        int16_t br = static_cast<int16_t>(Rs2_uw & 0xffff);
                        int16_t bi = static_cast<int16_t>(Rs2_uw >> 16);
                        uint32_t real =
                            static_cast<uint16_t>(ar + br);
                        uint32_t imag =
                            static_cast<uint16_t>(ai + bi);
                        Rd = (imag << 16) | real;
                    }});
                    0x07: cmul16({{
                        int16_t ar = static_cast<int16_t>(Rs1_uw & 0xffff);
                        int16_t ai = static_cast<int16_t>(Rs1_uw >> 16);
                        int16_t br = static_cast<int16_t>(Rs2_uw & 0xffff);
                        int16_t bi = static_cast<int16_t>(Rs2_uw >> 16);
                        int32_t real = ar * br - ai * bi;
                        int32_t imag = ar * bi + ai * br;
                        uint32_t real_bits =
                            static_cast<uint16_t>(real);
                        uint32_t imag_bits =
                            static_cast<uint16_t>(imag);
                        Rd = (imag_bits << 16) | real_bits;
                    }}, IntMultOp);
                }
            }
        }
```

修改后重新生成 RISC-V gem5：

```bash
sudo scons build/RISCV/gem5.opt -j$(nproc)
```

## 3. 实验一测试文件

实验一先用一个最小程序确认复数加法和乘法指令功能。是否使用自定义指令由运行参数指定。

新建文件：

```text
configs/complex_gemm_lab/complex_inst_test.c
```

写入以下代码：

```c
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
```

编译：

```bash
mkdir -p configs/complex_gemm_lab/bin

riscv64-linux-gnu-gcc \
  -O2 -static -march=rv64gc -mabi=lp64d \
  configs/complex_gemm_lab/complex_inst_test.c \
  -o configs/complex_gemm_lab/bin/complex_inst_test
```

## 4. 通用运行方式

gem5 运行命令模板：

```bash
./build/RISCV/gem5.opt \
  -d <输出目录> \
  configs/complex_gemm_lab/riscv_minor_l1d.py \
  --binary <RISC-V二进制> \
  --program-args '<程序运行参数>' \
  --l1d-size <Cache大小> \
  --l1d-assoc <相联度> \
  --cacheline-size 64
```

运行结束后，gem5 会在 `<输出目录>/stats.txt` 写入统计结果。

## 5. 实验一：RISC-V 复数指令扩展

先运行 software 版本，检查普通 C 语言复数加法和乘法：

```bash
./build/RISCV/gem5.opt \
  -d configs/complex_gemm_lab/results_exp1_inst_software \
  configs/complex_gemm_lab/riscv_minor_l1d.py \
  --binary configs/complex_gemm_lab/bin/complex_inst_test \
  --program-args 'software' \
  --l1d-size 32KiB \
  --l1d-assoc 4 \
  --cacheline-size 64
```

再运行 custom 版本，检查自定义指令：

```bash
./build/RISCV/gem5.opt \
  -d configs/complex_gemm_lab/results_exp1_inst_custom \
  configs/complex_gemm_lab/riscv_minor_l1d.py \
  --binary configs/complex_gemm_lab/bin/complex_inst_test \
  --program-args 'custom' \
  --l1d-size 32KiB \
  --l1d-assoc 4 \
  --cacheline-size 64
```

你应当看到：

```text
a = 1 + 2i
b = 3 + 4i
a + b = 4 + 6i
a * b = -5 + 10i
```

实验一只验证复数加法和乘法指令是否正确，不做 GEMM 性能对比。

## 6. 实验二：Cache 结构和 GEMM order

实验二开始使用 GEMM benchmark。先编译 `gemm_complex.cpp`：

```bash
riscv64-linux-gnu-gcc \
  -O2 -x c -std=gnu11 -static \
  -march=rv64gc -mabi=lp64d \
  configs/complex_gemm_lab/gemm_complex.cpp \
  -o configs/complex_gemm_lab/bin/gemm_complex
```

`gemm_complex.cpp` 保留了原来的文件名，但源码是 C 风格代码，因此这里用 `-x c` 指定按 C 源码编译。

运行时，`gemm_complex` 会打印当前模式，例如：

```text
mode: kernel=custom order=mkn M=32 N=1024 K=32 tile_n=16
```

### 6.1 改变 Cache 大小

固定：

```text
M=16, N=960, K=32
order=mnk
kernel=custom
assoc=4
```

需要运行的 Cache 大小：

```text
1KiB, 2KiB, 4KiB, 8KiB, 16KiB, 32KiB, 64KiB, 128KiB, 256KiB
```

命令模板，把 `<SIZE>` 替换成上面的大小：

```bash
./build/RISCV/gem5.opt \
  -d configs/complex_gemm_lab/results_exp2_size_<SIZE> \
  configs/complex_gemm_lab/riscv_minor_l1d.py \
  --binary configs/complex_gemm_lab/bin/gemm_complex \
  --program-args '--m 16 --n 960 --k 32 --order mnk --kernel custom' \
  --l1d-size <SIZE> \
  --l1d-assoc 4 \
  --cacheline-size 64
```

示例：

```bash
./build/RISCV/gem5.opt \
  -d configs/complex_gemm_lab/results_exp2_size_8KiB \
  configs/complex_gemm_lab/riscv_minor_l1d.py \
  --binary configs/complex_gemm_lab/bin/gemm_complex \
  --program-args '--m 16 --n 960 --k 32 --order mnk --kernel custom' \
  --l1d-size 8KiB \
  --l1d-assoc 4 \
  --cacheline-size 64
```

提取某个点：

```bash
python3 configs/complex_gemm_lab/extract_stats.py \
  configs/complex_gemm_lab/results_exp2_size_8KiB/stats.txt
```

记录表：

| L1D size | simTicks | miss rate | replacements |
|---|---:|---:|---:|
| 1KiB |  |  |  |
| 2KiB |  |  |  |
| 4KiB |  |  |  |
| 8KiB |  |  |  |
| 16KiB |  |  |  |
| 32KiB |  |  |  |
| 64KiB |  |  |  |
| 128KiB |  |  |  |
| 256KiB |  |  |  |

报告需要回答：性能拐点出现在哪个 Cache 大小附近，为什么继续增大 Cache 后收益递减。

### 6.2 固定 Cache 大小，改变 set 数

固定：

```text
M=16, N=960, K=32
order=mnk
kernel=custom
L1D=8KiB
line size=64B
```

运行：

| assoc | set count |
|---:|---:|
| 1 | 128 |
| 2 | 64 |
| 4 | 32 |
| 8 | 16 |
| 16 | 8 |
| 32 | 4 |

命令模板，把 `<ASSOC>` 替换成表中的值：

```bash
./build/RISCV/gem5.opt \
  -d configs/complex_gemm_lab/results_exp2_assoc_<ASSOC> \
  configs/complex_gemm_lab/riscv_minor_l1d.py \
  --binary configs/complex_gemm_lab/bin/gemm_complex \
  --program-args '--m 16 --n 960 --k 32 --order mnk --kernel custom' \
  --l1d-size 8KiB \
  --l1d-assoc <ASSOC> \
  --cacheline-size 64
```

记录表：

| assoc | set count | simTicks | miss rate | replacements |
|---:|---:|---:|---:|---:|
| 1 | 128 |  |  |  |
| 2 | 64 |  |  |  |
| 4 | 32 |  |  |  |
| 8 | 16 |  |  |  |
| 16 | 8 |  |  |  |
| 32 | 4 |  |  |  |

报告需要回答：为什么固定总容量时，way 变多但 set 数变少，性能可能反而变差。

### 6.3 三种 order 在三种 shape 下的适用边界

固定：

```text
kernel=custom
L1D=8KiB
assoc=4
```

需要测试 9 个点：

| shape 名称 | M | N | K | order |
|---|---:|---:|---:|---|
| `mnk_friendly` | 64 | 4 | 512 | `mnk/mkn/kmn` |
| `mkn_friendly` | 32 | 1024 | 32 | `mnk/mkn/kmn` |
| `kmn_friendly` | 128 | 16 | 8 | `mnk/mkn/kmn` |

命令模板，把 `<M>`、`<N>`、`<K>`、`<ORDER>` 替换成表中的值：

```bash
./build/RISCV/gem5.opt \
  -d configs/complex_gemm_lab/results_exp2_<M>_<N>_<K>_<ORDER> \
  configs/complex_gemm_lab/riscv_minor_l1d.py \
  --binary configs/complex_gemm_lab/bin/gemm_complex \
  --program-args '--m <M> --n <N> --k <K> --order <ORDER> --kernel custom' \
  --l1d-size 8KiB \
  --l1d-assoc 4 \
  --cacheline-size 64
```

示例：

```bash
./build/RISCV/gem5.opt \
  -d configs/complex_gemm_lab/results_exp2_mkn_friendly_mkn \
  configs/complex_gemm_lab/riscv_minor_l1d.py \
  --binary configs/complex_gemm_lab/bin/gemm_complex \
  --program-args '--m 32 --n 1024 --k 32 --order mkn --kernel custom' \
  --l1d-size 8KiB \
  --l1d-assoc 4 \
  --cacheline-size 64
```

记录表：

| shape | order | simTicks | miss rate | 最快 order |
|---|---|---:|---:|---|
| `mnk_friendly` | `mnk` |  |  |  |
| `mnk_friendly` | `mkn` |  |  |  |
| `mnk_friendly` | `kmn` |  |  |  |
| `mkn_friendly` | `mnk` |  |  |  |
| `mkn_friendly` | `mkn` |  |  |  |
| `mkn_friendly` | `kmn` |  |  |  |
| `kmn_friendly` | `mnk` |  |  |  |
| `kmn_friendly` | `mkn` |  |  |  |
| `kmn_friendly` | `kmn` |  |  |  |

报告需要回答：每种 shape 下哪个 order 最快，是否符合你的理论预测。

## 7. 实验三：AI 处理器 roofline 实验

实验三不运行 gem5 CPU 仿真，而是写一个 Python 分析脚本。

使用 Llama3-8B FFN 中的 Gate/Up GEMM：

```text
A: M x K
B: K x N
C: M x N
K = 4096
N = 28672
element = FP16/BF16 = 2B
```

硬件参数：

```text
FLOPS = 364e12
BW_MEM = 1.58e12
```

遍历：

```text
M = 1, 2, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048
```

新建脚本：

```text
configs/complex_gemm_lab/roofline_gateup.py
```

脚本应根据 `TEACHING.md` 中给出的 `calc_row(m)` 函数补全完整程序，并计算：

```text
flops = 2 * M * N * K
data_volume = 2 * N * K + 2 * M * N
compute_time = flops / FLOPS
access_time = data_volume / BW_MEM
kernel_time = compute_time + access_time
arithmetic_intensity = flops / data_volume
achieved_tflops = flops / kernel_time / 1e12
```

程序需要遍历上面的M列表，并绘制出roofline曲线图

记录表：

| M | arithmetic intensity | compute time/us | access time/us | achieved TFLOPS | bound | 对应阶段 |
|---:|---:|---:|---:|---:|---|---|
| 1 |  |  |  |  |  | Decode |
| 2 |  |  |  |  |  |  |
| 4 |  |  |  |  |  |  |
| 8 |  |  |  |  |  | Middle |
| 16 |  |  |  |  |  | Middle |
| 32 |  |  |  |  |  |  |
| 64 |  |  |  |  |  |  |
| 128 |  |  |  |  |  |  |
| 256 |  |  |  |  |  |  |
| 512 |  |  |  |  |  | Prefill |
| 1024 |  |  |  |  |  | Prefill |
| 2048 |  |  |  |  |  | Prefill |

报告需要回答：

- Decode 为什么容易 memory bound。
- Prefill 为什么更容易 compute bound。
- arithmetic intensity 为什么会随着 `M` 增大而上升。

最终报告中需要包含一张 roofline 图。横轴是 arithmetic intensity，纵轴是 achieved TFLOPS，并标出 Decode、Middle、Prefill 对应的点。如果环境里没有画图库，可以先用 CSV 表格画到电子表格软件中。

## 8. 最终提交内容

提交一份实验记录，至少包含：

1. 实验一 software/custom 两种模式下的单次复数加法、乘法输出。
2. 实验二 Cache size 表格和原因分析。
3. 实验二 set count 表格和冲突 miss 分析。
4. 实验二 9 个 shape/order 点的表格和分析。
5. 实验三 roofline 表格，并说明 Decode、Middle、Prefill 的瓶颈差异。
