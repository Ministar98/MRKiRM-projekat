# Performance Analysis

## 1. Objective

The purpose of performance testing is to evaluate the Fast Downloader
under different network configurations and determine the effect of
parallel TCP connections, protocol version, file size and server
rate-limiting mode on download performance.

The tests cover IPv4 and IPv6 clients communicating with the dual-stack
TCP server.

## 2. Benchmark Methodology

The automated benchmark suite evaluates the following configurations:

| Parameter | Values |
|---|---|
| Protocol | IPv4, IPv6 |
| Rate limiting | Unlimited, Per-Connection, Global |
| File size | 1 MiB, 5 MiB, 10 MiB |
| Parallel connections | 1, 2, 4, 8, 16 |
| Repetitions | 3 |
| Configured rate | 100 KiB/s |

A total of 270 benchmark executions were performed.

Each benchmark verifies successful completion, downloaded file integrity,
exit status, temporary file cleanup and timing information.

## 3. Test Results

| Metric | Result |
|---|---:|
| Expected executions | 270 |
| Executed | 270 |
| Passed | 270 |
| Failed | 0 |
| Completion | Successful |
| Total duration | 156.70 minutes |
| Measurement groups | 90 |

## 4. Parallel Download Performance

Parallel downloading provides substantial performance improvements
when the server applies a per-connection rate limit.

For a 10 MiB file using IPv4:

| Connections | Mean time (s) | Speedup | Efficiency |
|---:|---:|---:|---:|
| 1 | 103.80 | 1.00x | 100.00% |
| 2 | 51.93 | 2.00x | 99.95% |
| 4 | 26.10 | 3.98x | 99.42% |
| 8 | 13.26 | 7.83x | 97.83% |
| 16 | 7.26 | 14.31x | 89.41% |

IPv6 produced comparable results. For the same file size and
configuration, 16 connections achieved a speedup of approximately 14.36x
with 89.76% efficiency.

The results demonstrate that parallel downloading can effectively
increase aggregate throughput when each connection has an independent
rate limit.

## 5. Rate Limiting Comparison

### Unlimited

The unlimited mode already provides high throughput using a single
connection. Increasing the connection count generally does not improve
download time and can increase overhead, particularly for smaller files.

### Per-Connection

Each connection receives its configured rate allowance. Multiple
parallel connections can therefore increase the aggregate transfer rate.

The 10 MiB test achieved approximately 14.3x speedup with 16 connections.

### Global

The global rate limit applies to the total transfer rather than
individually to each connection.

For a 10 MiB file, measured throughput remained approximately
97–99 KiB/s across connection counts from 1 to 16.

Increasing the number of connections did not provide meaningful
throughput improvement because all connections shared the same
aggregate rate limit.

## 6. IPv4 and IPv6 Comparison

The measured results for IPv4 and IPv6 were similar across file sizes,
rate-limiting modes and connection counts.

No significant systematic performance advantage of one protocol
over the other was observed in this benchmark.

## 7. Performance Metrics

The analysis script calculates:

- Mean download time
- Minimum and maximum download time
- Download time standard deviation
- Mean throughput
- Throughput standard deviation
- Speedup
- Parallel efficiency

Speedup is calculated relative to the single-connection configuration
for the same protocol, file size and rate-limiting mode.

Parallel efficiency is calculated as:

Efficiency = Speedup / Number of Connections * 100%

## 8. Reproducing the Benchmarks

Run the benchmark suite from the project root:

```cmd
powershell -NoProfile -ExecutionPolicy Bypass -File Benchmarks\RunPerformanceBenchmarks.ps1