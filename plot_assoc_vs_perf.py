import matplotlib.pyplot as plt

assoc = [1, 2, 4, 8, 16, 32]
sets = [128, 64, 32, 16, 8, 4]
simticks = [10.305, 11.156, 13.463, 17.915, 25.334, 33.283]
miss_rates = [9.60, 11.14, 15.06, 22.57, 34.87, 47.86]

fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(12, 5))

ax1.plot(assoc, simticks, 'bo-')
ax1.set_xlabel('Associativity (ways)')
ax1.set_ylabel('simTicks (billions)')
ax1.set_xticks(assoc)
ax1.set_title('simTicks vs Associativity')
ax1.grid(True, linestyle='--', alpha=0.5)

ax2_twin = ax2.twiny()
ax2.plot(sets, simticks, 'bo-')
ax2_twin.plot(assoc, miss_rates, 'rs--')
ax2.set_xlabel('Set Count')
ax2.set_ylabel('simTicks (billions)', color='b')
ax2_twin.set_ylabel('DCache Miss Rate (%)', color='r')
ax2_twin.set_xticks(assoc)
ax2_twin.set_xticklabels(assoc)
ax2.set_xticks(sets)
ax2.set_xticklabels(sets)
ax2.set_title('Fixed 8KiB: Set Count vs Performance')
ax2.grid(True, linestyle='--', alpha=0.3)
ax2.tick_params(axis='y', labelcolor='b')
ax2_twin.tick_params(axis='y', labelcolor='r')

fig.suptitle('L1D=8KiB, M=16, N=960, K=32, order=mnk, kernel=custom', fontsize=11)
fig.tight_layout()
fig.savefig('configs/complex_gemm_lab/assoc_sets_vs_performance.png', dpi=150)
print("Saved to configs/complex_gemm_lab/assoc_sets_vs_performance.png")
