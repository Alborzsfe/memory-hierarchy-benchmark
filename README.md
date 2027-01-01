# Memory hierarchy microbenchmarks

A small C/Python experiment to examine how memory access latency and sequential copy throughput vary with the working set and competing traffic. It is an independent educational implementation, not a reproduction of BSC's Mess benchmark.

## Run

On x86-64 or ARM64 Linux with GCC/Clang, GNU make, pthreads, and Python 3:

```sh
make test
python3 run.py --out my_results
```

Optional matplotlib produces a plot; without it CSV files are still generated. No hardware counters or administrator access are required. Example quick run:

```sh
./memprobe latency 1024 3 1000000 64
./memprobe copy 1024 3 128
./memprobe latency 1024 3 1000000 64 64
python3 run.py --sizes 4,64,1024 --repeats 3 --steps 100000 --pressure-mib 0 --out quick
```

The last numeric argument to the latency executable enables one simultaneous copy worker and specifies **the size of each of its two arrays in MiB**. Omitting it means no worker. For the sweep, use `python3 run.py --help` for configurable span, stride, repetitions, dependent loads, logical copy target and worker settings.

## Measurement design

- **Dependent latency:** the ring comprises one randomly permuted cycle of indices into a contiguous allocation, one index every stride bytes. Each load determines the next address; ordinary independent-request parallelism is reduced. The permutation has a fixed seed and is distinct for each size. We verify the cycle covers each node once, warm it once, time an integer number of dependent loads (at least a complete ring), validate the final index, and consume it in a volatile scalar. The reported metric is elapsed monotonic wall-clock ns divided by actual load count. Loop/address calculation, cache/TLB behavior, OS preemption and virtualized timing all contribute.
- **Copy throughput:** one sequential pass from a source to a separate destination of equal size, repeated until the configured logical data volume (at least one pass). A noinline function and a compiler memory barrier keep the repeated writes from being optimized away. Each timed trial ends with a full byte comparison. Reported traffic counts useful read bytes + written bytes; the number is decimal GB/s (bytes/ns), **not measured DRAM traffic**. The total working set is two arrays.
- **Competing traffic:** a second pthread repeatedly copies 64 MiB per array by default, after initialization. Its measurement interval brackets the entire timed dependent walk; if it does not, the run rejects that trial rather than publishing an invalid overlap. Its reported throughput uses its own full runtime, including a short start-up interval and a final copy. No CPU pinning is used. This is a two-thread experiment, not a calibrated bandwidth-latency curve.
- **Statistics:** five repetitions per configuration by default; keep the raw observations and report median, sample standard deviation, min/max. Do not extrapolate one host's timing to other hardware.

`results/raw.csv` contains elapsed ns, operations, logical bytes, and per-trial metric (ns/load for latency, GB/s for copy); `summary.csv` labels units, `environment.json` records the actual observed platform and sweep configuration. One point on the plot is a median; error bars are full observed min/max (not confidence intervals).

## Limitations

This is a shared cloud VM/container experiment. Cache topology may not be visible and the exposed processor description is not proof of dedicated bare-metal resources. Hardware frequency, NUMA placement, page size, host contention and scheduler placement are uncontrolled. The working-set span is not literal cache-line utilization (especially with non-default stride). Timing a random dependent walk is not a direct measurement of DRAM-only latency. Loop overhead is not subtracted. A compiler may turn the copy loop into a library implementation and change vectorization across environments. Bandwidth counted from logical bytes can exceed physical DRAM bandwidth when cache hits dominate; store allocation/writeback traffic can differ from logical bytes. No power, PEBS, hardware counters, HPC-machine experiments, or fitted Mess curves were measured.

## Research connection and further work

The BSC Memory Systems group investigates the interaction of memory traffic and observed latency. This project asks a deliberately smaller question and separates the two common measurement patterns. A next step would be measuring traffic at multiple read/write ratios and independently verified thread placements, adding PMU measurements on a supported machine, and comparing against a well-specified simulator after calibrating its assumptions.

- [A Mess of Memory System Benchmarking, Simulation and Application Profiling](https://arxiv.org/abs/2405.10170)
- [Different Perspectives of Memory System Simulation](https://arxiv.org/abs/2610.15873)
- [BSC Memory Systems](https://memory.bsc.es/)

See `DEFENSE.md` for oral-exam practice. The results are an experiment artifact, not a claim of independent student authorship, prior internship activity or original scientific novelty.
