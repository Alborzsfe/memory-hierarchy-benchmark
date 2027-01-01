# Understanding and defending the experiment

1. Draw the ring for eight nodes, e.g. 0 → 4 → 2 → 6 → 1 → 7 → 5 → 3 → 0. Explain why every node is visited once, and why a random permutation differs from random numbers generated independently on every iteration.
2. Trace `i=a[i]` by hand for five loads. Explain why the next address depends on the preceding result. Compare with reading a sequential array and the resulting scope for prefetching.
3. Show the effect of increasing the span from 4 KiB to 64 MiB with a constant stride. Can a larger span be slower even if you cannot establish exactly which cache it exceeded? Explain TLB misses and uncontrolled host effects. Don't label a cache boundary unless independently measured.
4. For a copy of 16 MiB from source to destination, explain why the metric counts 32 MiB logically. What traffic might be missed (write allocation/writeback)? Why is a cached copy not a DRAM bandwidth measurement?
5. Explain the difference between MiB (2^20 bytes) and decimal GB/s. A copy of 2 MiB logical bytes in 1 ms is approximately 2.097 GB/s.
6. Find a configuration with a wide min/max range in the shipped CSV. Give a plausible explanation and design a follow-up to test it, rather than deleting the outlier arbitrarily.
7. In the pressure experiment, why can the background streaming worker increase latency? Why is a near-zero or negative observed difference not definitive proof that contention is absent?
8. Explain how `verify_ring`, known final index, and `memcmp` catch different errors. What does the compiler barrier do, and what does it not do?
9. Independently reproduce two benchmark runs, graph the medians and ranges, and keep a short log of hardware, commands and any differences. Change exactly one parameter, such as stride, and predict the outcome before measuring.
10. Design a follow-up about the memory system in an RV32I processor: which metrics are measured by a software trace, and which would need an actual cycle-accurate model or hardware?

The goal is that you can explain and reproduce the code and data without relying on a memorized README. Treat the benchmark as a starting point for your own experiments, not evidence of experience until you actually perform them.
