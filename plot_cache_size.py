import matplotlib.pyplot as plt

sizes = ["1KiB", "2KiB", "4KiB", "8KiB", "16KiB", "32KiB", "64KiB", "128KiB", "256KiB"]
size_vals = [1, 2, 4, 8, 16, 32, 64, 128, 256]
simticks = [34.542, 34.532, 34.495, 13.463, 7.789, 7.791, 7.792, 6.285, 5.818]
miss_rates = [48.96, 48.93, 48.88, 15.06, 3.60, 3.60, 3.59, 1.28, 0.64]

fig, ax1 = plt.subplots(figsize=(8, 5))

ax1.plot(size_vals, simticks, 'bo-', label='simTicks (B)')
ax1.set_xscale('log', base=2)
ax1.set_xlabel('L1D Cache Size')
ax1.set_ylabel('simTicks (billions)', color='b')
ax1.tick_params(axis='y', labelcolor='b')
ax1.set_xticks(size_vals)
ax1.set_xticklabels(sizes)

ax2 = ax1.twinx()
ax2.plot(size_vals, miss_rates, 'rs--', label='DCache Miss Rate (%)')
ax2.set_ylabel('DCache Miss Rate (%)', color='r')
ax2.tick_params(axis='y', labelcolor='r')

fig.suptitle('Cache Size vs Performance (M=16, N=960, K=32, order=mnk, kernel=custom)')
fig.tight_layout()
fig.savefig('configs/complex_gemm_lab/cache_size_vs_performance.png', dpi=150)
print("Saved to configs/complex_gemm_lab/cache_size_vs_performance.png")
