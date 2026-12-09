#!/bin/bash
#SBATCH --job-name=lab3_mpi_matrix
#SBATCH --partition=batch
#SBATCH --nodes=1
#SBATCH --ntasks=8
#SBATCH --cpus-per-task=1
#SBATCH --time=00:45:00
#SBATCH --mem=4G
#SBATCH --output=mpi-%j.out
set -euo pipefail
module purge
module load intel/mpi5
export I_MPI_HYDRA_BOOTSTRAP=slurm
export I_MPI_PIN=1
export I_MPI_PIN_DOMAIN=core
export OMP_NUM_THREADS=1
mkdir -p results
{ hostname; lscpu; mpirun --version; python3 --version; } > results/cluster_environment.txt 2>&1
test -x ./mpi_matrix
python3 experiment_mpi.py --sizes 200 400 800 1200 1600 2000 --processes 1 2 4 8 --repeats 3
