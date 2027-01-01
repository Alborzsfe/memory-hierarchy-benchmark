# Observations from the included run

Actual collection: 2027-01-01, AMD EPYC 9V74 exposed in a shared cloud environment; GCC 14.2, 9 visible logical CPUs. The cache topology query failed, so no cache-level sizes are asserted.

| Chasing span | Idle median ns/load | With 64 MiB worker array | Background logical GB/s (median) |
|---|---:|---:|---:|
| 1 MiB | 20.88 | 87.18 | 9.57 |
| 16 MiB | 306.42 | 301.83 | 13.49 |
| 64 MiB | 342.85 | 352.69 | 11.84 |

Small working-set latency (4 KiB) had a 3.07 ns/load median, compared with 342.85 ns/load for 64 MiB. Copy throughput at 64 MiB per array had an 11.84 GB/s median. Both curves vary substantially in this environment, particularly the smaller sizes. At 1 MiB the worker case was substantially slower in the median; at 16 MiB the median was slightly lower, and the ranges overlap heavily. These observations motivate controlled follow-up, not a claim that the worker universally increases latency or that any curve feature is a particular cache boundary.

155 trials across 31 configurations (14 sizes × two independent tests, and three extra pressure configurations), five repetitions each. All included observations are actual output; no synthetic timing values, removed outliers or forced curve fitting.
