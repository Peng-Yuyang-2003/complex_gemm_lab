#!/usr/bin/env python3

import argparse
import csv
import re
import sys
from pathlib import Path


STAT_NAMES = [
    "simTicks",
    "simInsts",
    "system.cpu.cpi",
    "system.cpu.ipc",
    "system.cpu.dcache.overallAccesses::total",
    "system.cpu.dcache.overallMisses::total",
    "system.cpu.dcache.overallMissRate::total",
    "system.cpu.dcache.ReadReq.missRate::total",
    "system.cpu.dcache.WriteReq.missRate::total",
    "system.cpu.dcache.replacements",
]


def read_stats(path):
    text = Path(path).read_text()
    values = {}
    for name in STAT_NAMES:
        match = re.search(rf"^{re.escape(name)}\s+([-+0-9.eE]+)", text, re.M)
        values[name] = match.group(1) if match else "NA"
    return values


def case_name(path):
    stats = Path(path)
    if stats.name == "stats.txt":
        return stats.parent.name
    return stats.stem


def main():
    parser = argparse.ArgumentParser(description="Extract lab 3 gem5 stats.")
    parser.add_argument("stats", nargs="+", help="stats.txt files")
    args = parser.parse_args()

    writer = csv.writer(sys.stdout)
    writer.writerow(["case", *STAT_NAMES])
    for path in args.stats:
        values = read_stats(path)
        writer.writerow([case_name(path), *[values[name] for name in STAT_NAMES]])


if __name__ == "__main__":
    main()
