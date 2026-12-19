# Functional and Integration Testing

## 1. Objective

The objective of phase F13 is to verify the functional correctness, integration, reliability, error handling and graphical user interfaces of the Fast Downloader system.

Testing covers the IPv4 client, IPv6 client, dual-stack TCP server, shared application protocol, homophonic cipher, parallel downloading and rate-limiting mechanisms.

## 2. Test Environment

- Operating system: Windows
- Framework: Qt 5.12.11
- Programming language: C++11
- Compiler: MinGW 7.3, 32-bit
- Build configuration: Release
- Server port: TCP 27015
- IPv4 address: 127.0.0.1
- IPv6 address: ::1
- Maximum connections per download: 16
- Maximum active server connections: 64
- Data block size: 4096 bytes
- Integrity verification: SHA-256

All network tests were performed using local loopback interfaces.

## 3. Automated Testing Infrastructure

| Script | Purpose |
|---|---|
| GenerateTestFiles.ps1 | Generate deterministic test files |
| TestHelpers.ps1 | Shared testing utilities |
| RunAllTests.ps1 | Execute regression and integration suites |
| TestEndToEnd.ps1 | Verify complete file downloads |
| TestBoundaryCases.ps1 | Verify boundary conditions and invalid requests |
| TestMixedClients.ps1 | Verify simultaneous IPv4 and IPv6 clients |
| TestRateLimitIntegration.ps1 | Verify rate-limiting behavior |
| TestLongRun.ps1 | Verify continuous operation and resource stability |
| TestCompleteDownloadFailures.ps1 | Verify failed downloads and recovery |

The automated infrastructure captures process exit codes, standard output, standard error, execution time, file integrity and temporary file cleanup.

Test results are exported to CSV files in the build/TestLogs directory.

## 4. Test Data

Test files contain uppercase and lowercase English alphabet characters, except for the intentionally invalid fixture.

| File identifier | Size in bytes |
|---|---:|
| Empty | 0 |
| SingleByte | 1 |
| Tiny | 3 |
| Small | 52 |
| BlockMinusOne | 4095 |
| ExactBlock | 4096 |
| BlockPlusOne | 4097 |
| TwoBlocks | 8192 |
| TwoBlocksPlusOne | 8193 |
| TestFile | 16384 |
| RateStress | 131072 |
| RandomFile | 1000003 |
| OneMiB | 1048576 |
| FiveMiB | 5242880 |
| TenMiB | 10485760 |
| Invalid | 9 |

The Invalid fixture contains unsupported characters and is used for negative testing.

## 5. Regression Testing

The final regression execution completed successfully.

| QtTest suite | Passed | Failed |
|---|---:|---:|
| CipherTests | 12 | 0 |
| ProtocolTests | 24 | 0 |
| FileManagerTests | 18 | 0 |
| SegmentPlannerTests | 16 | 0 |
| RateLimiterTests | 14 | 0 |
| GlobalRateLimiterTests | 12 | 0 |
| SegmentWriterTests | 12 | 0 |
| DownloadManagerTests | 13 | 0 |
| Total | 121 | 0 |

QtTest totals include initialization and cleanup entries.

Additional regression scenarios cover protocol validation, concurrent connections, connection limits, request timeouts, stalled transfers, closing timeouts, abrupt disconnections, malformed server responses and complete download failures.

Final regression results:

- Test groups: 38
- Passed: 38
- Failed: 0
- Execution time: 314.49 seconds
- Exit code: 0

## 6. End-to-End Testing

End-to-end testing combines:

- IPv4 and IPv6 protocols.
- Six different file sizes.
- 1, 2, 4, 8 and 16 parallel connections.

Each scenario verifies successful completion, expected file size, SHA-256 integrity, segment count, progress reporting and temporary file cleanup.

Results: 60/60 PASS.

## 7. Boundary Testing

Boundary testing covers empty files, single-byte files, files smaller than a data block, exact block sizes and files exceeding block boundaries.

It also verifies segment offsets, segment lengths, invalid file identifiers, unsupported file content, invalid connection counts and numeric overflow.

| Category | Passed |
|---|---:|
| Complete boundary downloads | 48/48 |
| Segment boundary transfers | 18/18 |
| Negative scenarios | 26/26 |
| Total | 92/92 |

## 8. Concurrent Client Testing

Concurrent client testing verifies multiple simultaneous downloads using IPv4 and IPv6.

| Scenario | Clients | Peak connections | Result |
|---|---:|---:|---|
| MixedBasic | 2 | 2 | PASS |
| MixedParallel | 2 | 8 | PASS |
| IPv4Parallel | 2 | 16 | PASS |
| IPv6Parallel | 2 | 16 | PASS |
| MixedFourClients | 4 | 32 | PASS |
| MixedMaximum | 4 | 64 | PASS |

All 16 client downloads completed successfully across the six scenarios.

## 9. Rate-Limit Integration Testing

The following server modes were tested:

- Unlimited.
- Per-connection rate limiting.
- Global rate limiting.

Testing included 100 KiB/s configurations and additional stress scenarios at 4 KiB/s.

A total of 20 file transfers and six comparative checks were performed.

Results: 26/26 PASS.

Detailed performance measurements, speedup calculations and graphical analysis are addressed separately in phase F14.

## 10. Long-Run Testing

The initial long-run execution verified 184 successful downloads during 23 iterations of continuous operation.

However, the global contention scenario revealed a client inactivity timeout when two clients used 16 connections each at a shared rate of 4 KiB/s.

### 10.1 Defect Analysis

The original client transfer inactivity timeout was 30000 milliseconds.

With 32 competing connections and 4096-byte data blocks, a complete theoretical scheduling round can require approximately 32 seconds at a global rate of 4096 bytes per second.

At the maximum server capacity of 64 connections, the corresponding theoretical scheduling round can require approximately 64 seconds.

Consequently, the original timeout could terminate a valid rate-limited transfer.

### 10.2 Corrective Action

The client transfer inactivity timeout was increased from 30000 to 90000 milliseconds.

The server transfer watchdog remains unchanged at 30000 milliseconds.

The simulated non-responsive server test was extended to 100 seconds.

A formatting defect in the resource monitoring output was also corrected.

### 10.3 Final Results

| Measurement | Result |
|---|---:|
| Completed iterations | 21 |
| Verified continuous-operation downloads | 168 |
| Verified data | Approximately 712.05 MiB |
| Total test duration | 11.20 minutes |
| Passed checks | 176 |
| Failed checks | 0 |

Both IPv4 and IPv6 clients successfully completed the global contention scenario with 32 simultaneous connections at 4 KiB/s.

Resource growth remained within the defined acceptance thresholds.

The server successfully processed an additional download after the contention scenario.

Separate inactivity timeout tests passed for both IPv4 and IPv6, returning the expected client exit code 3.

The complete regression suite was repeated after the correction and passed.

## 11. Graphical User Interface Testing

Manual GUI testing verified the following scenarios:

| Scenario | Result |
|---|---|
| Simultaneous IPv4 and IPv6 downloads | PASS |
| Server display of eight active connections | PASS |
| Progress, speed, time and segment information | PASS |
| GUI responsiveness during transfer | PASS |
| Successful completion of both downloads | PASS |
| Cancellation and subsequent download | PASS |
| Server interruption and recovery | PASS |

Results: 7/7 PASS.

## 12. Requirements Traceability Matrix

| ID | Requirement | Verification | Result |
|---|---|---|---|
| FR01 | IPv4 communication | EndToEnd, GUI | PASS |
| FR02 | IPv6 communication | EndToEnd, GUI | PASS |
| FR03 | Simultaneous IPv4 and IPv6 | MixedClients, GUI | PASS |
| FR04 | Multiple simultaneous clients | MixedClients, LongRun | PASS |
| FR05 | File size retrieval | ProtocolTests, Mock tests | PASS |
| FR06 | Offset-based segment transfer | BoundaryCases | PASS |
| FR07 | Parallel downloading | EndToEnd, MixedClients | PASS |
| FR08 | File reconstruction | EndToEnd, SHA-256 | PASS |
| FR09 | Homophonic encryption and decryption | CipherTests, EndToEnd | PASS |
| FR10 | Transfer rate limiting | RateLimitIntegration | PASS |
| FR11 | Transfer time and speed reporting | CLI, GUI | PASS |
| FR12 | Download progress reporting | EndToEnd, GUI | PASS |
| FR13 | Error handling and disconnection recovery | Regression, GUI | PASS |
| NFR01 | File integrity | SHA-256 verification | PASS |
| NFR02 | Encryption without payload expansion | CipherTests | PASS |
| NFR03 | Responsive GUI during transfers | Manual GUI testing | PASS |
| NFR04 | Block-based data processing | Code inspection, LongRun | PASS |
| NFR05 | Shared software components | Code inspection | PASS |
| NFR06 | C++11 and Qt 5.12.11 compatibility | Release build | PASS |

## 13. Test Execution

Execute the following commands from the build directory:

```cmd
powershell -NoProfile -ExecutionPolicy Bypass -File ..\Tests\RunAllTests.ps1 -Suite Regression
```

```cmd
powershell -NoProfile -ExecutionPolicy Bypass -File ..\Tests\RunAllTests.ps1 -Suite Integration
```

To execute both suites:

```cmd
powershell -NoProfile -ExecutionPolicy Bypass -File ..\Tests\RunAllTests.ps1 -Suite All
```

Port 27015 must be available before starting the automated runner.

## 14. Testing Limitations

- Network tests were performed on local IPv4 and IPv6 loopback interfaces.
- Long-run testing provides evidence of resource stability within the tested duration, but does not prove the absence of memory leaks.
- GUI responsiveness was verified manually.
- The minimum global rate contention scenario was verified with 32 simultaneous connections. The 64-connection scenario was verified separately.
- Four integration test groups that had already passed were not repeated after the timeout correction.
- Actual physical disk exhaustion was not tested.
- Performance benchmarking was completed separately in phase F14.

## 15. Final Conclusion

All regression and integration test groups achieved successful results across the initial and corrective test executions.

The defect identified during global rate contention testing was corrected and successfully retested. The complete regression suite was repeated after the correction.

All seven manual GUI scenarios passed.

The F13 functional and integration testing phase is complete. Performance benchmarking was subsequently completed and documented separately in phase F14.