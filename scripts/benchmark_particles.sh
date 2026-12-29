#!/usr/bin/env bash
set -euo pipefail

project_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$project_dir"

compiler="${CXX:-c++}"
threads="${OMP_NUM_THREADS:-4}"
iterations="${BENCH_ITERATIONS:-1000}"
repeats="${BENCH_REPEATS:-5}"
counts_csv="${PARTICLE_COUNTS:-1000,5000,10000,50000}"
IFS=',' read -r -a counts <<< "$counts_csv"

openmp_flags=(-fopenmp)
if [[ "$(uname -s)" == Darwin ]] && "$compiler" --version | head -1 | grep -q 'Apple clang'; then
    if ! command -v brew >/dev/null 2>&1 || ! omp_prefix="$(brew --prefix libomp 2>/dev/null)" || [[ ! -f "$omp_prefix/include/omp.h" ]]; then
        echo "Error: Apple Clang requires libomp. Install it or set CXX to an OpenMP-capable compiler." >&2
        exit 1
    fi
    openmp_flags=(-Xpreprocessor -fopenmp "-I$omp_prefix/include" "-L$omp_prefix/lib" -lomp)
fi

mkdir -p build
echo "Building particle update benchmark with $compiler..."
"$compiler" -std=c++17 -O2 -Iinclude benchmarks/particle_update.cpp "${openmp_flags[@]}" -o build/particle_update_benchmark

export OMP_NUM_THREADS="$threads"
echo "Running particle counts: $counts_csv"
echo "OpenMP thread configurations: 1 through $threads; iterations: $iterations; repeats: $repeats"
echo "Times cover the shared ballistic particle update only; output is CSV."
./build/particle_update_benchmark "$iterations" "$repeats" "${counts[@]}"
