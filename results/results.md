# Project 4 results (medians)

## System

- **CPU:** Intel(R) Core(TM) i7-8700K CPU @ 3.70GHz
- **Logical cores:** 12
- **Max threads used:** 12
- **OS:** Windows-11-10.0.26300-SP0
- **Compiler:** gcc (Rev4, Built by MSYS2 project) 16.2.0
- **Flags:** -std=c17 -O2 -ffp-contract=off -fopenmp

## A. Threads (strong scaling)

| Workload | Threads | Outputs | Seq (s) | Tasks (s) | Speedup | Seq var/s | Tasks var/s | Check |
|---|---:|---:|---:|---:|---:|---:|---:|---|
| 2 x 1920x1080, 24 var | 1 | 48 | 0.478 | 0.487 | 0.98 | 100.3 | 98.6 | OK |
| 2 x 1920x1080, 24 var | 2 | 48 | 0.509 | 0.249 | 2.05 | 94.3 | 193.1 | OK |
| 2 x 1920x1080, 24 var | 4 | 48 | 0.477 | 0.153 | 3.13 | 100.5 | 314.6 | OK |
| 2 x 1920x1080, 24 var | 6 | 48 | 0.454 | 0.110 | 4.15 | 105.6 | 437.9 | OK |
| 2 x 1920x1080, 24 var | 8 | 48 | 0.449 | 0.094 | 4.76 | 106.9 | 509.3 | OK |
| 2 x 1920x1080, 24 var | 10 | 48 | 0.452 | 0.085 | 5.30 | 106.1 | 562.0 | OK |
| 2 x 1920x1080, 24 var | 12 | 48 | 0.445 | 0.084 | 5.28 | 108.0 | 570.3 | OK |

## B. Variants per source

| Workload | Threads | Outputs | Seq (s) | Tasks (s) | Speedup | Seq var/s | Tasks var/s | Check |
|---|---:|---:|---:|---:|---:|---:|---:|---|
| 2 x 1920x1080, 12 var | 12 | 24 | 0.228 | 0.044 | 5.19 | 105.4 | 547.1 | OK |
| 2 x 1920x1080, 24 var | 12 | 48 | 0.438 | 0.077 | 5.71 | 109.6 | 626.6 | OK |
| 2 x 1920x1080, 36 var | 12 | 72 | 0.664 | 0.112 | 5.95 | 108.4 | 645.2 | OK |
| 2 x 1920x1080, 48 var | 12 | 96 | 0.948 | 0.154 | 6.14 | 101.3 | 621.9 | OK |
| 2 x 1920x1080, 60 var | 12 | 120 | 1.145 | 0.181 | 6.34 | 104.8 | 664.8 | OK |

## C. Source resolution

| Workload | Threads | Outputs | Seq (s) | Tasks (s) | Speedup | Seq var/s | Tasks var/s | Check |
|---|---:|---:|---:|---:|---:|---:|---:|---|
| 2 x 640x480 | 12 | 24 | 0.220 | 0.046 | 4.77 | 109.3 | 521.3 | OK |
| 2 x 1024x768 (large.png) | 12 | 24 | 0.303 | 0.063 | 4.84 | 79.2 | 383.1 | OK |
| 2 x 1280x720 | 12 | 24 | 0.223 | 0.043 | 5.13 | 107.6 | 552.5 | OK |
| 2 x 1920x1080 | 12 | 24 | 0.240 | 0.051 | 4.70 | 100.1 | 470.5 | OK |
| 2 x 2560x1440 | 12 | 24 | 0.223 | 0.047 | 4.74 | 107.8 | 510.8 | OK |
| 2 x 3840x2160 | 12 | 24 | 0.242 | 0.054 | 4.47 | 99.0 | 442.6 | OK |

## D. Creative Space sample set

| Workload | Threads | Outputs | Seq (s) | Tasks (s) | Speedup | Seq var/s | Tasks var/s | Check |
|---|---:|---:|---:|---:|---:|---:|---:|---|
| 8 Creative Space samples | 12 | 96 | 3.789 | 1.013 | 3.74 | 25.3 | 94.8 | OK |

Each value is the median of 7 repetitions; the timer runs from before the first source is loaded until every variant is saved (task creation and taskwait included; verification, manifest writing and printing excluded).
