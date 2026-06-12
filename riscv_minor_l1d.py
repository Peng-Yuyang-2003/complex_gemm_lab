#!/usr/bin/env python3

import argparse
import shlex

import m5
from m5.objects import *


class L1DCache(Cache):
    tag_latency = 2
    data_latency = 2
    response_latency = 2
    mshrs = 8
    tgts_per_mshr = 16

    def __init__(self, size, assoc, write_buffers):
        super().__init__()
        self.size = size
        self.assoc = assoc
        self.write_buffers = write_buffers


class L1ICache(Cache):
    tag_latency = 1
    data_latency = 1
    response_latency = 1
    mshrs = 4
    tgts_per_mshr = 8

    def __init__(self, size, assoc):
        super().__init__()
        self.size = size
        self.assoc = assoc


def parse_args():
    parser = argparse.ArgumentParser(
        description="RISC-V MinorCPU system with fixed L1I and variable L1D."
    )
    parser.add_argument("--binary", required=True, help="RISC-V SE binary")
    parser.add_argument(
        "--program-args",
        default="",
        help="Arguments passed to the simulated program",
    )
    parser.add_argument("--l1d-size", default="4KiB", help="L1D size")
    parser.add_argument("--l1d-assoc", type=int, default=2, help="L1D assoc")
    parser.add_argument(
        "--l1d-write-buffers",
        type=int,
        default=8,
        help="L1D write queue entries. Use 1 as the minimal-buffer baseline.",
    )
    parser.add_argument(
        "--no-icache",
        action="store_true",
        help="Connect instruction fetch directly to memory.",
    )
    parser.add_argument("--icache-size", default="16KiB", help="Fixed L1I size")
    parser.add_argument("--icache-assoc", type=int, default=2, help="Fixed L1I assoc")
    parser.add_argument(
        "--cacheline-size", type=int, default=64, help="Cache line size"
    )
    parser.add_argument("--cpu-clock", default="1GHz", help="CPU clock")
    parser.add_argument("--mem-size", default="512MiB", help="Memory size")
    return parser.parse_args()


def build_system(args):
    system = System()
    system.clk_domain = SrcClockDomain()
    system.clk_domain.clock = args.cpu_clock
    system.clk_domain.voltage_domain = VoltageDomain()
    system.mem_mode = "timing"
    system.mem_ranges = [AddrRange(args.mem_size)]
    system.cache_line_size = args.cacheline_size

    system.cpu = RiscvMinorCPU()
    system.membus = SystemXBar()

    if args.no_icache:
        system.cpu.icache_port = system.membus.cpu_side_ports
    else:
        # Keep the I-cache fixed across sweeps so the measured variable is L1D.
        system.cpu.icache = L1ICache(args.icache_size, args.icache_assoc)
        system.cpu.icache.cpu_side = system.cpu.icache_port
        system.cpu.icache.mem_side = system.membus.cpu_side_ports

    system.cpu.dcache = L1DCache(
        args.l1d_size, args.l1d_assoc, args.l1d_write_buffers
    )
    system.cpu.dcache.cpu_side = system.cpu.dcache_port
    system.cpu.dcache.mem_side = system.membus.cpu_side_ports

    system.cpu.createInterruptController()

    system.mem_ctrl = MemCtrl()
    system.mem_ctrl.dram = DDR3_1600_8x8()
    system.mem_ctrl.dram.range = system.mem_ranges[0]
    system.mem_ctrl.port = system.membus.mem_side_ports
    system.system_port = system.membus.cpu_side_ports

    process = Process()
    process.cmd = [args.binary] + shlex.split(args.program_args)
    system.workload = SEWorkload.init_compatible(args.binary)
    system.cpu.workload = process
    system.cpu.createThreads()
    return system


def main():
    args = parse_args()
    root = Root(full_system=False, system=build_system(args))
    m5.instantiate()
    print(
        "Beginning simulation: "
        f"binary={args.binary}, l1d={args.l1d_size}, "
        f"assoc={args.l1d_assoc}, write_buffers={args.l1d_write_buffers}"
    )
    exit_event = m5.simulate()
    print(f"Exiting @ tick {m5.curTick()} because {exit_event.getCause()}")


main()
