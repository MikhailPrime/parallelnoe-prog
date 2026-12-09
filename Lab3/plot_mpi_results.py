import csv
from pathlib import Path
import statistics

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

BASE_DIR = Path(__file__).resolve().parent
RESULTS_DIR = BASE_DIR / "results"
CSV_PATH = RESULTS_DIR / "mpi_results.csv"
README_PATH = BASE_DIR / "README.md"
START_MARKER = "<!-- MPI_RESULTS_START -->"
END_MARKER = "<!-- MPI_RESULTS_END -->"

if not CSV_PATH.is_file():
    raise SystemExit("Не найден {}. Сначала скачайте результаты с кластера.".format(CSV_PATH))

with CSV_PATH.open(newline="", encoding="utf-8") as source:
    rows = list(csv.DictReader(source))
if not rows:
    raise SystemExit("Файл mpi_results.csv пуст")
if any(row["verified"] != "PASS" for row in rows):
    raise SystemExit("В CSV есть строки без успешной проверки; отчёт не обновлён")

for row in rows:
    for key in ("N", "processes", "mean_time_sec", "speedup", "efficiency_percent"):
        row[key] = float(row[key]) if key not in ("N", "processes") else int(row[key])

sizes = sorted(set(row["N"] for row in rows))
processes = sorted(set(row["processes"] for row in rows))


def make_plot(filename, title, x_label, y_label, x_values, series_key, series_values):
    plt.figure(figsize=(8.5, 5.2))
    for label, series in series_values:
        plt.plot(x_values, series, marker="o", label=label)
    plt.title(title)
    plt.xlabel(x_label)
    plt.ylabel(y_label)
    # Показываем только реально измеренные значения по оси X
    # (например, 1, 2, 4 и 8 MPI-процессов).
    plt.xticks(x_values)
    plt.grid(True, alpha=0.3)
    plt.legend()
    plt.tight_layout()
    plt.savefig(RESULTS_DIR / filename, dpi=160)
    plt.close()

# 1) Execution time depending on process count, one curve per matrix size.
time_series = []
for n in sizes:
    selected = sorted((r for r in rows if r["N"] == n), key=lambda r: r["processes"])
    time_series.append(("N={}".format(n), [r["mean_time_sec"] for r in selected]))
make_plot(
    "time_by_processes.png", "MPI: время выполнения от числа процессов",
    "Количество MPI-процессов", "Среднее время, с", processes, "mean_time_sec", time_series
)

# 2) Speedup depending on process count.
speedup_series = []
for n in sizes:
    selected = sorted((r for r in rows if r["N"] == n), key=lambda r: r["processes"])
    speedup_series.append(("N={}".format(n), [r["speedup"] for r in selected]))
make_plot(
    "speedup.png", "MPI: ускорение относительно одного процесса",
    "Количество MPI-процессов", "Ускорение, раз", processes, "speedup", speedup_series
)

# 3) Parallel efficiency depending on process count.
efficiency_series = []
for n in sizes:
    selected = sorted((r for r in rows if r["N"] == n), key=lambda r: r["processes"])
    efficiency_series.append(("N={}".format(n), [r["efficiency_percent"] for r in selected]))
make_plot(
    "efficiency.png", "MPI: эффективность распараллеливания",
    "Количество MPI-процессов", "Эффективность, %", processes, "efficiency_percent", efficiency_series
)

# 4) Execution time depending on matrix size, one curve per process count.
size_series = []
for p in processes:
    selected = sorted((r for r in rows if r["processes"] == p), key=lambda r: r["N"])
    size_series.append(("{} процессов".format(p), [r["mean_time_sec"] for r in selected]))
make_plot(
    "time_by_size.png", "MPI: время выполнения от размера матрицы",
    "Размер матрицы N", "Среднее время, с", sizes, "mean_time_sec", size_series
)

header = (
    "| N | MPI-процессы | Среднее время, с | Минимальное время, с | "
    "Ускорение | Эффективность, % | Повторы | Проверка |\n"
    "|---:|---:|---:|---:|---:|---:|---:|:---:|\n"
)
table_rows = "".join(
    "| {} | {} | {:.6f} | {:.6f} | {:.3f} | {:.1f} | {} | {} |\n".format(
        row["N"], row["processes"], row["mean_time_sec"],
        float(next(raw["min_time_sec"] for raw in rows if int(raw["N"]) == row["N"] and int(raw["processes"]) == row["processes"])),
        row["speedup"], row["efficiency_percent"],
        next(raw["repeats"] for raw in rows if int(raw["N"]) == row["N"] and int(raw["processes"]) == row["processes"]),
        "PASS",
    )
    for row in sorted(rows, key=lambda r: (r["N"], r["processes"]))
)

best = max(rows, key=lambda row: row["speedup"])
conditions = (
    "**Методика измерений:** время включает рассылку матриц (`MPI_Bcast`, `MPI_Scatterv`), "
    "параллельное умножение и сбор результата (`MPI_Gatherv`); чтение и запись файлов "
    "в измеряемое время не входят. Для каждого размера базой ускорения служит запуск "
    "этой же MPI-программы с одним процессом. Корректность проверялась сравнением "
    "64-битной контрольной суммы результата с контрольной суммой однопроцессного запуска.\n\n"
)
conclusion = (
    "\n**Наибольшее измеренное ускорение:** {:.3f} раза при N={} и {} MPI-процессах. "
    "Сравнивать эффективность следует отдельно для каждого размера матрицы: "
    "накладные расходы обмена данными особенно заметны на небольших задачах.\n"
).format(best["speedup"], best["N"], best["processes"])

block = (
    conditions + "### Результаты экспериментов\n\n" + header + table_rows
    + "\n### Графики\n\n"
    + "**Время в зависимости от числа MPI-процессов:**\n\n"
    + "![Время от числа процессов](results/time_by_processes.png)\n\n"
    + "**Ускорение:**\n\n![Ускорение](results/speedup.png)\n\n"
    + "**Эффективность:**\n\n![Эффективность](results/efficiency.png)\n\n"
    + "**Время в зависимости от размера матрицы:**\n\n"
    + "![Время от размера матрицы](results/time_by_size.png)\n"
    + conclusion
)

if not README_PATH.is_file():
    raise SystemExit("Не найден README.md")
readme = README_PATH.read_text(encoding="utf-8")
if START_MARKER not in readme or END_MARKER not in readme:
    raise SystemExit("В README.md не найдены маркеры результатов MPI")
start = readme.index(START_MARKER) + len(START_MARKER)
end = readme.index(END_MARKER)
readme = readme[:start] + "\n\n" + block + "\n" + readme[end:]
README_PATH.write_text(readme, encoding="utf-8")

print("Графики сохранены в {}".format(RESULTS_DIR))
print("README.md обновлён")
print(
    "Максимальное ускорение: {:.3f}x (N={}, MPI-процессов={})".format(
        best["speedup"], best["N"], best["processes"]
    )
)
