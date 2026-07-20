# Benchmarks

The benchmark archive is organized by implementation language:

```text
benchmarks/
├── python/
│   ├── csv/
│   ├── plots/
│   └── scripts/
└── cpp20/
    ├── csv/
    ├── plots/
    └── scripts/
```

- `csv/` contains the canonical raw benchmark CSV and captured console output.
- `scripts/` contains plotting scripts and, for Python, a benchmark wrapper.
- `plots/` contains generated figures and summary tables.

The four experiments are:

1. vertex-count scaling at fixed density;
2. density scaling at fixed vertex count;
3. priority-queue implementation comparison;
4. randomized dense stress graphs.

Do not overwrite the canonical CSV files when running new experiments. Use filenames such as:

```text
benchmark_results_python_new.csv
benchmark_results_cpp20_new.csv
```

Exact installation, build, benchmark, and plotting commands are documented in [`../docs/RUNNING_BENCHMARKS.md`](../docs/RUNNING_BENCHMARKS.md).
