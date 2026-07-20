# Running the FastHeapDict Benchmarks

All commands in this document assume the current directory is the repository root unless a section explicitly says otherwise.

The committed files named `benchmark_results_python.csv` and `benchmark_results_cpp20.csv` are the reference measurements used by the manuscript. Use a different filename for a new run.

## 1. Python environment

Create and activate an isolated environment:

```bash
cd python
python -m venv .venv
source .venv/bin/activate
python -m pip install --upgrade pip
python -m pip install ".[test,benchmark]"
cd ..
```

Windows PowerShell activation:

```powershell
cd python
python -m venv .venv
.\.venv\Scripts\Activate.ps1
python -m pip install --upgrade pip
python -m pip install ".[test,benchmark]"
cd ..
```

Verify the package and tests:

```bash
python -c "from fastheapdict import FastHeapDict; print(FastHeapDict.__name__)"
python -m pytest python/tests
```

### Python smoke test

```bash
python -m fastheapdict \
  --self-test \
  --experiments 1 \
  --node-values "100" \
  --trials 1 \
  --csv benchmark_smoke_python.csv
```

### Full Python benchmark suite

```bash
python -m fastheapdict \
  --self-test \
  --experiments all \
  --trials 3 \
  --pq-trials 5 \
  --random-trials 3 \
  --pq-density-ratio 0.10 \
  --node-density-ratio 0.25 \
  --node-values "500,1000,1500,2000,2500,3000" \
  --density-n 1500 \
  --density-values "1.0,0.75,0.50,0.35,0.25,0.15,0.10,0.075,0.05,0.03" \
  --pq-n 1500 \
  --random-n 1500 \
  --random-density-ratio 0.25 \
  --random-graph-seeds "11,22,33,44,55" \
  --csv benchmarks/python/csv/benchmark_results_python_new.csv \
  2>&1 | tee benchmarks/python/csv/benchmark_output_python_new.txt
```

The equivalent installed command is:

```bash
fastheapdict-benchmark --help
```

The wrapper script is also available:

```bash
python benchmarks/python/scripts/run_benchmarks.py --help
```

It requires the package and benchmark dependencies to be installed first.

## 2. C++20 build

Portable Release build:

```bash
cmake -S cpp20 -B cpp20/build -DCMAKE_BUILD_TYPE=Release
cmake --build cpp20/build -j
ctest --test-dir cpp20/build --output-on-failure
```

Native benchmark build:

```bash
cmake -S cpp20 -B cpp20/build-native \
  -DCMAKE_BUILD_TYPE=Release \
  -DFASTHEAPDICT_NATIVE_OPTIMIZATION=ON
cmake --build cpp20/build-native -j
ctest --test-dir cpp20/build-native --output-on-failure
```

### C++20 smoke test

```bash
./cpp20/build/FastHeapDict \
  --self-test \
  --experiments 1 \
  --node-values "100" \
  --trials 1 \
  --csv benchmark_smoke_cpp20.csv \
  --output benchmark_smoke_cpp20.txt
```

### Full C++20 benchmark suite

```bash
./cpp20/build-native/FastHeapDict \
  --self-test \
  --experiments all \
  --trials 3 \
  --pq-trials 5 \
  --random-trials 3 \
  --pq-density-ratio 0.10 \
  --node-density-ratio 0.25 \
  --node-values "500,1000,1500,2000,2500,3000" \
  --density-n 1500 \
  --density-values "1.0,0.75,0.50,0.35,0.25,0.15,0.10,0.075,0.05,0.03" \
  --pq-n 1500 \
  --random-n 1500 \
  --random-density-ratio 0.25 \
  --random-graph-seeds "11,22,33,44,55" \
  --csv benchmarks/cpp20/csv/benchmark_results_cpp20_new.csv \
  --output benchmarks/cpp20/csv/benchmark_output_cpp20_new.txt
```

The executable creates missing parent directories for the CSV and text output paths.

## 3. Plotting Python results

Install plotting dependencies through the Python benchmark extra, then run:

```bash
python benchmarks/python/scripts/plot_benchmark_results.py \
  --csv benchmarks/python/csv/benchmark_results_python.csv \
  --outdir benchmarks/python/plots
```

To plot a new run, replace the CSV path and preferably use a separate output directory.

## 4. Plotting C++20 results

```bash
python benchmarks/cpp20/scripts/plot_benchmark_results_cpp20.py \
  --csv benchmarks/cpp20/csv/benchmark_results_cpp20.csv \
  --outdir benchmarks/cpp20/plots
```

## 5. Command-line options

Both implementations support the same core benchmark controls:

- `--self-test` runs correctness checks before experiments.
- `--experiments all|1,2,3,4` selects experiments.
- `--trials` controls Experiments 1 and 2 repetitions.
- `--pq-trials` controls Experiment 3 repetitions.
- `--random-trials` controls Experiment 4 repetitions.
- `--node-values` sets vertex counts for Experiment 1.
- `--node-density-ratio` sets Experiment 1 density.
- `--density-n` and `--density-values` configure Experiment 2.
- `--pq-n` and `--pq-density-ratio` configure Experiment 3.
- `--random-n`, `--random-density-ratio`, and `--random-graph-seeds` configure Experiment 4.
- `--csv` selects the CSV destination.
- C++ additionally supports `--output` for captured text output; Python text output can be captured with `tee` as shown above.

Use `python -m fastheapdict --help` and `./cpp20/build/FastHeapDict --help` for the authoritative option list.
