# Validation Report

This repository was validated from a clean extracted copy before packaging.

## Python

The following checks passed:

- installation from the local `python/` project with test and benchmark extras;
- import and public `FastHeapDict` API operations;
- `pytest`: 3 tests passed;
- `python -m fastheapdict --help`;
- installed `fastheapdict-benchmark --help` entry point;
- randomized self-test suite;
- smoke runs of all four experiments;
- direct execution of `benchmarks/python/scripts/run_benchmarks.py`;
- automatic creation of missing CSV parent directories;
- wheel and source-distribution build;
- installation and API test from the built wheel;
- Python benchmark plotting script against the canonical CSV.

## C++20

The following checks passed:

- clean CMake Release configuration;
- warning-enabled compilation;
- CTest correctness target;
- basic C++ example;
- complete `--help` output;
- randomized self-test suite;
- smoke runs of all four experiments;
- automatic creation of missing CSV and text-output parent directories;
- C++20 benchmark plotting script against the canonical CSV.

## Documentation and repository hygiene

The following checks passed:

- commands in the root, Python, C++20, benchmark, and dedicated running guides match the actual CLIs;
- relative Markdown links resolve inside the repository;
- obsolete course-specific filenames and paths were removed from public documentation;
- generated build directories, caches, bytecode, distributions, and egg metadata were removed before packaging;
- the committed benchmark CSV files were preserved;
- a fresh `SHA256SUMS.txt` was generated for all repository files except the checksum file itself.
- LaTeX `\input` paths, figure paths, and all 20 citation keys resolve; the final manuscript PDF should still be compiled and visually inspected after the approved author block and repository URL are inserted.

## Canonical commands

The authoritative user instructions are:

- `README.md`
- `python/README.md`
- `cpp20/README.md`
- `docs/RUNNING_BENCHMARKS.md`
- `benchmarks/README.md`

New benchmark runs should use new output filenames rather than overwriting the committed reference measurements.

## Packaging corrections from the release-candidate audit

- Python wheel and source distribution include the MIT `LICENSE` file.
- `pyproject.toml` uses the SPDX license expression supported by current setuptools.
- The manuscript contains explicit pending-information notices instead of fictitious author names, affiliations, email addresses, or repository URLs.
