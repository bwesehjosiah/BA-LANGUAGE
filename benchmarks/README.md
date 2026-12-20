# BAL performance benchmarks

This directory contains reproducible workloads for profiling BAL. They are not
claims that BAL is faster than Python.

## Numeric loop

- `numeric_loop.bal` and `numeric_loop.py` perform the same 100,000-iteration
  integer accumulation and print the same expected result: `4999950000`.
- Run `sh benchmarks/run.sh` from the repository root.
- The script builds BAL with the selected C compiler, records elapsed wall time
  for BAL and (when installed) Python 3, and checks both outputs.

For useful comparisons, run on the same device, with the same power mode, and
repeat several times. Compare medians rather than a single run. The BAL native
compiler build time is reported separately and is not included in program time.

The first workload is deliberately narrow. On the connected Android Termux device, a three-run snapshot (2026-12-20) produced median execution times of about 0.416 s for BAL and 0.179 s for Python 3. This shows the current BAL AST interpreter is about 2.3x slower on this specific numeric-loop workload; it is evidence for optimization work, not a general language ranking. Device load, runtime versions and thermal state affect results.

Future benchmark groups should cover function calls, collections, string processing,
file I/O, module imports and memory pressure before making broad performance claims.
