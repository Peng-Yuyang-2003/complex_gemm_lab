import csv
import matplotlib.pyplot as plt

K = 4096
N = 28672
ELEMENT_BYTES = 2
FLOPS = 364e12
BW_MEM = 1.58e12
M_VALUES = [1, 2, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048]

def calc_row(m):
    flops = 2 * m * N * K
    data_volume = ELEMENT_BYTES * N * K + ELEMENT_BYTES * m * N
    compute_time = flops / FLOPS
    access_time = data_volume / BW_MEM
    kernel_time = compute_time + access_time
    arithmetic_intensity = flops / data_volume
    achieved_tflops = flops / kernel_time / 1e12
    roofline_tflops = min(FLOPS, arithmetic_intensity * BW_MEM) / 1e12

    if m == 1:
        stage = "Decode"
    elif m >= 512:
        stage = "Prefill"
    else:
        stage = "Middle"

    return {
        "M": m,
        "stage": stage,
        "flops": flops,
        "data_volume_bytes": data_volume,
        "arithmetic_intensity": arithmetic_intensity,
        "compute_time_us": compute_time * 1e6,
        "access_time_us": access_time * 1e6,
        "kernel_time_us": kernel_time * 1e6,
        "achieved_tflops": achieved_tflops,
        "roofline_tflops": roofline_tflops,
        "bound": "memory" if access_time > compute_time else "compute",
    }

rows = [calc_row(m) for m in M_VALUES]

csv_path = "configs/complex_gemm_lab/roofline_gateup.csv"
csv_columns = ["M", "stage", "arithmetic_intensity", "compute_time_us",
               "access_time_us", "kernel_time_us", "achieved_tflops", "bound"]
with open(csv_path, "w", newline="") as f:
    w = csv.DictWriter(f, fieldnames=csv_columns, extrasaction="ignore")
    w.writeheader()
    w.writerows(rows)
print(f"CSV saved to {csv_path}")

print(f"{'M':>5} {'stage':<10} {'AI':>10} {'comp_t/us':>10} {'acc_t/us':>10} "
      f"{'ker_t/us':>10} {'ach TFLOPS':>11} {'bound':>10}")
print("-" * 80)
for r in rows:
    print(f"{r['M']:>5} {r['stage']:<10} {r['arithmetic_intensity']:>10.2f} "
          f"{r['compute_time_us']:>10.3f} {r['access_time_us']:>10.3f} "
          f"{r['kernel_time_us']:>10.3f} {r['achieved_tflops']:>11.3f} "
          f"{r['bound']:>10}")

fig, ax = plt.subplots(figsize=(9, 6))

ai_vals = [r["arithmetic_intensity"] for r in rows]
tflops_vals = [r["achieved_tflops"] for r in rows]
stages = [r["stage"] for r in rows]

ai_range = [min(ai_vals) * 0.5, max(ai_vals) * 2]
ax.plot(ai_range, [FLOPS / 1e12] * 2, "k-", linewidth=2, label=f"Peak compute = {FLOPS/1e12:.0f} TFLOPS")
ax.plot(ai_range, [BW_MEM * ai / 1e12 for ai in ai_range], "k--", linewidth=2,
        label=f"Memory BW = {BW_MEM/1e12:.2f} TB/s")

colors = {"Decode": "red", "Middle": "orange", "Prefill": "green"}
for stage in ["Decode", "Middle", "Prefill"]:
    xs = [ai_vals[i] for i in range(len(rows)) if stages[i] == stage]
    ys = [tflops_vals[i] for i in range(len(rows)) if stages[i] == stage]
    ax.scatter(xs, ys, c=colors[stage], s=60, label=stage, zorder=5)
    for x, y, m in zip(xs, ys, [r["M"] for r in rows if r["stage"] == stage]):
        ax.annotate(f"M={m}", (x, y), textcoords="offset points", xytext=(5, 5), fontsize=8)

ax.set_xscale("log", base=10)
ax.set_yscale("log", base=10)
ax.set_xlabel("Arithmetic Intensity (FLOPs/Byte)")
ax.set_ylabel("Achieved TFLOPS")
ax.set_title("Roofline Model: Llama3-8B Gate/Up GEMM on Ascend 910B4")
ax.legend()
ax.grid(True, which="both", linestyle="--", alpha=0.4)
ax.set_xlim(ai_range)

fig.tight_layout()
fig_path = "configs/complex_gemm_lab/roofline_gateup.png"
fig.savefig(fig_path, dpi=150)
print(f"Figure saved to {fig_path}")
