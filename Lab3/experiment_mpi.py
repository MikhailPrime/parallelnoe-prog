import argparse
import csv
import os
from pathlib import Path
import platform
import re
import socket
import statistics
import subprocess
import sys

DEFAULT_SIZES = [200, 400, 800, 1200, 1600, 2000]
DEFAULT_PROCESSES = [1, 2, 4, 8]

parser = argparse.ArgumentParser(
    description="MPI experiments for square matrix multiplication"
)
parser.add_argument("--exe", default="./mpi_matrix", help="MPI executable")
parser.add_argument("--launcher", default="mpirun", help="MPI launcher")
parser.add_argument(
    "--machinefile", default=None,
    help="PBS node file; when specified, Intel MPI options -r ssh -machinefile are used",
)
parser.add_argument("--sizes", type=int, nargs="+", default=DEFAULT_SIZES)
parser.add_argument("--processes", type=int, nargs="+", default=DEFAULT_PROCESSES)
parser.add_argument("--repeats", type=int, default=3)
args = parser.parse_args()

if args.repeats < 1 or any(n < 1 for n in args.sizes):
    parser.error("Matrix sizes and repeat count must be positive")
if any(p < 1 for p in args.processes):
    parser.error("MPI process counts must be positive")
process_counts = sorted(set(args.processes))
if 1 not in process_counts:
    parser.error("Include process count 1: it is used as the speedup baseline")

allocated_processes = os.environ.get("SLURM_NTASKS") or os.environ.get("PBS_NP")
if allocated_processes:
    try:
        allocated_processes = int(allocated_processes)
        if max(process_counts) > allocated_processes:
            parser.error(
                "Requested MPI process count exceeds allocated tasks=" + str(allocated_processes)
            )
    except ValueError:
        pass

machinefile = args.machinefile
if machinefile and not Path(machinefile).is_file():
    parser.error("PBS machine file does not exist: " + machinefile)

results_dir = Path("results")
results_dir.mkdir(exist_ok=True)
csv_path = results_dir / "mpi_results.csv"

fieldnames = [
    "N", "processes", "mean_time_sec", "min_time_sec",
    "speedup", "efficiency_percent", "repeats", "verified", "checksum",
]
all_rows = []


def save_csv():
    with csv_path.open("w", newline="", encoding="utf-8") as output:
        writer = csv.DictWriter(output, fieldnames=fieldnames)
        writer.writeheader()
        writer.writerows(all_rows)


def build_command(processes, save_result):
    command = [args.launcher]
    if machinefile:
        # The cluster's official Intel MPI example uses these exact options.
        command.extend(["-r", "ssh", "-machinefile", machinefile])
    command.extend(["-np", str(processes), args.exe])
    if save_result:
        command.extend(["--output", "result.txt"])
    else:
        command.append("--no-save")
    return command


def run_once(n, processes, repeat, save_result):
    command = build_command(processes, save_result)
    print(
        "Запуск: N={}, MPI-процессов={}, повтор {}/{}".format(
            n, processes, repeat, args.repeats
        ),
        flush=True,
    )
    completed = subprocess.run(command, universal_newlines=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if completed.returncode != 0:
        if completed.stdout:
            print(completed.stdout, end="")
        if completed.stderr:
            print(completed.stderr, file=sys.stderr, end="")
        raise RuntimeError("MPI command failed: " + " ".join(command))

    if completed.stdout:
        print(completed.stdout, end="")
    if completed.stderr:
        # Preserve MPI runtime diagnostics in the batch job log.
        print(completed.stderr, file=sys.stderr, end="")

    match = re.search(
        r"time_sec=([0-9]+(?:\.[0-9]+)?(?:[eE][+-]?\d+)?)\s+"
        r"N=(\d+)\s+processes=(\d+)\s+checksum=([0-9a-fA-F]{16})",
        completed.stdout,
    )
    if match is None:
        raise RuntimeError("Could not parse timing/checksum from MPI output")

    elapsed = float(match.group(1))
    reported_n = int(match.group(2))
    reported_processes = int(match.group(3))
    checksum = match.group(4).lower()
    if reported_n != n or reported_processes != processes:
        raise RuntimeError("MPI program reported unexpected N or process count")
    return elapsed, checksum


for size_index, n in enumerate(args.sizes):
    subprocess.run([sys.executable, "generate.py", str(n), "--seed", "42"], check=True)

    reference_checksum = None
    baseline_mean = None
    for process_index, process_count in enumerate(process_counts):
        times = []
        checksums = []
        for repeat in range(1, args.repeats + 1):
            is_last_run = (
                size_index == len(args.sizes) - 1
                and process_index == len(process_counts) - 1
                and repeat == args.repeats
            )
            elapsed, checksum = run_once(
                n, process_count, repeat, save_result=is_last_run
            )
            times.append(elapsed)
            checksums.append(checksum)

            if process_count == 1 and repeat == 1:
                reference_checksum = checksum
            elif reference_checksum is None or checksum != reference_checksum:
                raise RuntimeError(
                    "Verification failed for N={}, processes={}: checksum {} differs "
                    "from the one-process reference {}".format(
                        n, process_count, checksum, reference_checksum
                    )
                )

            print(
                "Время: {:.6f} с; checksum={}; проверка PASS".format(elapsed, checksum),
                flush=True,
            )

        mean_time = statistics.mean(times)
        if process_count == 1:
            baseline_mean = mean_time
        if baseline_mean is None:
            raise RuntimeError("One-process baseline was not calculated")

        speedup = baseline_mean / mean_time if mean_time > 0 else 0.0
        efficiency = speedup / process_count * 100.0
        row = {
            "N": n,
            "processes": process_count,
            "mean_time_sec": "{:.9f}".format(mean_time),
            "min_time_sec": "{:.9f}".format(min(times)),
            "speedup": "{:.6f}".format(speedup),
            "efficiency_percent": "{:.3f}".format(efficiency),
            "repeats": args.repeats,
            "verified": "PASS" if len(set(checksums)) == 1 else "FAIL",
            "checksum": checksums[-1],
        }
        all_rows.append(row)
        save_csv()
        print(
            "Сохранено: N={}, процессов={}, среднее={:.6f} с, ускорение={:.3f}x, "
            "эффективность={:.1f}%".format(
                n, process_count, mean_time, speedup, efficiency
            ),
            flush=True,
        )

info_path = results_dir / "mpi_run_info.txt"
with info_path.open("w", encoding="utf-8") as info:
    info.write("MPI matrix multiplication experiment\n")
    info.write("Host: {}\n".format(socket.gethostname()))
    info.write("Platform: {}\n".format(platform.platform()))
    info.write("Python: {}\n".format(platform.python_version()))
    info.write("SLURM_JOB_ID: {}\n".format(os.environ.get("SLURM_JOB_ID", "unknown")))
    info.write("SLURM_NTASKS: {}\n".format(os.environ.get("SLURM_NTASKS", "unknown")))
    info.write("PBS_NP: {}\n".format(os.environ.get("PBS_NP", "unknown")))
    info.write("PBS_NODEFILE: {}\n".format(os.environ.get("PBS_NODEFILE", "unknown")))
    info.write("Sizes: {}\n".format(", ".join(str(x) for x in args.sizes)))
    info.write("MPI process counts: {}\n".format(", ".join(str(x) for x in process_counts)))
    info.write("Repeats per configuration: {}\n".format(args.repeats))
    info.write(
        "Timing includes matrix broadcast, row distribution, computation and result gathering; "
        "file input/output is excluded.\n"
    )
    info.write(
        "Correctness was checked by comparing the 64-bit result checksum against the "
        "one-process MPI run for each matrix size.\n"
    )

print("\nЭксперименты MPI завершены.")
print("Таблица: {}".format(csv_path))
print("Информация о запуске: {}".format(info_path))
print("Результат последнего запуска: result.txt (N={}, MPI-процессов={})".format(
    args.sizes[-1], process_counts[-1]
))
