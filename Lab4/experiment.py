import argparse
import csv
import os
from pathlib import Path
import re
import statistics
import subprocess
import sys

DEFAULT_SIZES = [200, 400, 800, 1200, 1600, 2000]
DEFAULT_BLOCKS = ["8x8", "16x16", "32x32"]
ROOT = Path(__file__).resolve().parent
RESULTS_DIR = ROOT / "results"


def parse_blocks(values):
    blocks = []
    for value in values:
        match = re.fullmatch(r"(\d+)x(\d+)", value.lower())
        if match is None:
            raise argparse.ArgumentTypeError(
                f"Invalid block configuration '{value}'. Use format 16x16."
            )
        block_x, block_y = map(int, match.groups())
        if block_x < 1 or block_y < 1:
            raise argparse.ArgumentTypeError("Block dimensions must be positive")
        blocks.append((block_x, block_y))
    return blocks


def parse_output(output):
    fields = {}
    for key in (
        "kernel_time_sec", "total_time_sec", "N", "block_x", "block_y",
        "grid_x", "grid_y", "operations", "memory_bytes"
    ):
        match = re.search(rf"{key}=([^\s]+)", output)
        if match is None:
            raise RuntimeError("Cannot parse program output:\n" + output)
        fields[key] = match.group(1)
    return fields


def run_program(executable, block_x, block_y):
    command = [
        str(executable),
        "--block-x", str(block_x),
        "--block-y", str(block_y),
    ]
    process = subprocess.run(
        command, cwd=ROOT, capture_output=True, text=True, check=True
    )
    return parse_output(process.stdout)


def save_csv(rows):
    RESULTS_DIR.mkdir(exist_ok=True)
    path = RESULTS_DIR / "cuda_results.csv"
    fields = [
        "N", "block_x", "block_y", "grid_x", "grid_y",
        "average_kernel_time_sec", "std_kernel_time_sec",
        "average_total_time_sec", "repeats", "operations",
        "memory_bytes", "verified",
    ]
    with path.open("w", newline="", encoding="utf-8") as file:
        writer = csv.DictWriter(file, fieldnames=fields)
        writer.writeheader()
        writer.writerows(rows)
    return path


def build_plots(rows):
    # Use a project-local Matplotlib cache to avoid shared-cache lock issues on clusters.
    os.environ.setdefault("MPLCONFIGDIR", str(RESULTS_DIR / ".mplconfig"))
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    for time_key, filename, title, ylabel in [
        (
            "average_kernel_time_sec", "kernel_time.png",
            "CUDA kernel execution time", "Kernel time, s"
        ),
        (
            "average_total_time_sec", "total_time.png",
            "Total CUDA calculation time", "Total time, s"
        ),
    ]:
        plt.figure(figsize=(8, 4.8))
        configurations = sorted({(int(row["block_x"]), int(row["block_y"])) for row in rows})
        for block_x, block_y in configurations:
            config_rows = sorted(
                [
                    row for row in rows
                    if int(row["block_x"]) == block_x and int(row["block_y"]) == block_y
                ],
                key=lambda row: int(row["N"]),
            )
            plt.plot(
                [int(row["N"]) for row in config_rows],
                [float(row[time_key]) for row in config_rows],
                marker="o",
                label=f"{block_x}x{block_y}",
            )
        plt.title(title)
        plt.xlabel("Matrix size N")
        plt.ylabel(ylabel)
        plt.grid(True, alpha=0.3)
        plt.legend(title="Block")
        plt.tight_layout()
        plt.savefig(RESULTS_DIR / filename, dpi=160)
        plt.close()


def main():
    parser = argparse.ArgumentParser(
        description="Experiments with CUDA matrix multiplication and block sizes"
    )
    parser.add_argument(
        "--exe",
        default="matrix.exe" if os.name == "nt" else "./matrix",
        help="path to the compiled CUDA program",
    )
    parser.add_argument("--sizes", type=int, nargs="+", default=DEFAULT_SIZES)
    parser.add_argument("--blocks", nargs="+", default=DEFAULT_BLOCKS)
    parser.add_argument("--repeats", type=int, default=3)
    args = parser.parse_args()

    if args.repeats < 1 or any(size < 1 for size in args.sizes):
        parser.error("Matrix sizes and repeats must be positive")
    try:
        blocks = parse_blocks(args.blocks)
    except argparse.ArgumentTypeError as error:
        parser.error(str(error))

    executable = Path(args.exe)
    if not executable.is_absolute():
        executable = (ROOT / executable).resolve()
    if not executable.exists():
        parser.error(f"Executable not found: {executable}. Compile main.cu first.")

    RESULTS_DIR.mkdir(exist_ok=True)
    rows = []

    for n in args.sizes:
        subprocess.run(
            [sys.executable, str(ROOT / "generate.py"), str(n)],
            cwd=ROOT,
            check=True,
        )

        for block_x, block_y in blocks:
            print(f"\nN={n}, block={block_x}x{block_y}", flush=True)

            # A preliminary launch warms up the GPU and is not averaged.
            warmup = run_program(executable, block_x, block_y)
            print(
                "Warm-up: kernel=" + warmup["kernel_time_sec"] + " s; "
                "grid=" + warmup["grid_x"] + "x" + warmup["grid_y"],
                flush=True,
            )

            kernel_times = []
            total_times = []
            last_result = None
            for repeat in range(1, args.repeats + 1):
                result = run_program(executable, block_x, block_y)
                last_result = result
                kernel_times.append(float(result["kernel_time_sec"]))
                total_times.append(float(result["total_time_sec"]))
                print(
                    f"Run {repeat}/{args.repeats}: "
                    f"kernel={result['kernel_time_sec']} s, "
                    f"total={result['total_time_sec']} s, "
                    f"grid={result['grid_x']}x{result['grid_y']}",
                    flush=True,
                )

            subprocess.run(
                [sys.executable, str(ROOT / "check.py")],
                cwd=ROOT,
                check=True,
            )

            rows.append(
                {
                    "N": n,
                    "block_x": block_x,
                    "block_y": block_y,
                    "grid_x": last_result["grid_x"],
                    "grid_y": last_result["grid_y"],
                    "average_kernel_time_sec": f"{statistics.mean(kernel_times):.9f}",
                    "std_kernel_time_sec": f"{statistics.pstdev(kernel_times):.9f}",
                    "average_total_time_sec": f"{statistics.mean(total_times):.9f}",
                    "repeats": args.repeats,
                    "operations": last_result["operations"],
                    "memory_bytes": last_result["memory_bytes"],
                    "verified": "PASS",
                }
            )
            csv_path = save_csv(rows)
            build_plots(rows)
            print(f"Saved intermediate results: {csv_path}", flush=True)

    print("\nAll experiments completed.")
    print("Results: results/cuda_results.csv")
    print("Plots: results/kernel_time.png, results/total_time.png")


if __name__ == "__main__":
    main()
