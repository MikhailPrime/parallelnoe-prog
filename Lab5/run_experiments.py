#!/usr/bin/env python3
"""Build and run Stanford CS149 Program 2 for vector widths 2, 4, 8 and 16."""
from __future__ import annotations
import csv
import os
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent
RESULTS = ROOT / "results"
RESULTS.mkdir(exist_ok=True)
WIDTHS = (2, 4, 8, 16)
TEST_SIZES = (3, 17, 10000)


def run(command: list[str], *, cwd: Path = ROOT) -> str:
    completed = subprocess.run(command, cwd=cwd, text=True, stdout=subprocess.PIPE,
                               stderr=subprocess.STDOUT, check=False)
    if completed.returncode != 0:
        print(completed.stdout)
        raise RuntimeError(f"Command failed with exit code {completed.returncode}: {' '.join(command)}")
    return completed.stdout


def build(width: int) -> Path:
    if os.name == "nt":
        exe = ROOT / f"myexp_w{width}.exe"
        command = ["cl", "/nologo", "/EHsc", "/O2", "/std:c++17", f"/DVECTOR_WIDTH={width}",
                   "main.cpp", "CS149intrin.cpp", "logger.cpp", f"/Fe:{exe.name}"]
    else:
        exe = ROOT / f"myexp_w{width}"
        command = [os.environ.get("CXX", "g++"), "-std=c++17", "-O2", "-Wall", "-Wextra",
                   "-pedantic", f"-DVECTOR_WIDTH={width}", "main.cpp", "CS149intrin.cpp", "logger.cpp", "-o", exe.name]
    print(f"Building VECTOR_WIDTH={width} ...")
    run(command)
    if not exe.exists():
        raise FileNotFoundError(f"Build did not create {exe.name}")
    return exe


def parse_stats(output: str) -> dict[str, str]:
    patterns = {
        "vector_width": r"Vector Width:\s*(\d+)",
        "total_vector_instructions": r"Total Vector Instructions:\s*(\d+)",
        "vector_utilization_percent": r"Vector Utilization:\s*([0-9.]+)%",
        "utilized_vector_lanes": r"Utilized Vector Lanes:\s*(\d+)",
        "total_vector_lanes": r"Total Vector Lanes:\s*(\d+)",
    }
    result: dict[str, str] = {}
    for key, pattern in patterns.items():
        match = re.search(pattern, output)
        if not match:
            raise ValueError(f"Could not parse {key} from program output:\n{output}")
        result[key] = match.group(1)
    if "Passed!!!" not in output:
        raise ValueError(f"Correctness check did not pass:\n{output}")
    return result


def main() -> int:
    records = []
    for width in WIDTHS:
        exe = build(width)
        for size in TEST_SIZES:
            print(f"Running VECTOR_WIDTH={width}, N={size} ...")
            output = run([str(exe), "-s", str(size)])
            stats = parse_stats(output)
            raw_path = RESULTS / f"width_{width}_size_{size}.txt"
            raw_path.write_text(output, encoding="utf-8")
            records.append({
                "N": size,
                "VECTOR_WIDTH": width,
                "vector_instructions": int(stats["total_vector_instructions"]),
                "vector_utilization_percent": float(stats["vector_utilization_percent"]),
                "utilized_vector_lanes": int(stats["utilized_vector_lanes"]),
                "total_vector_lanes": int(stats["total_vector_lanes"]),
                "correctness": "PASS",
            })

    csv_path = RESULTS / "vector_utilization.csv"
    with csv_path.open("w", newline="", encoding="utf-8") as file:
        writer = csv.DictWriter(file, fieldnames=list(records[0].keys()))
        writer.writeheader()
        writer.writerows(records)

    print("\nVector utilization for required N=10000:")
    print("VECTOR_WIDTH | Vector Utilization | Vector Instructions | Correctness")
    print("-------------+--------------------+---------------------+------------")
    for item in records:
        if item["N"] == 10000:
            print(f"{item['VECTOR_WIDTH']:12d} | {item['vector_utilization_percent']:18.1f}% | "
                  f"{item['vector_instructions']:19d} | {item['correctness']}")
    print(f"\nCSV saved to: {csv_path}")
    print("All correctness checks passed.")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (RuntimeError, ValueError, FileNotFoundError) as error:
        print(f"ERROR: {error}", file=sys.stderr)
        raise SystemExit(1)
