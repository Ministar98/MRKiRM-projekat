# Fast Downloader

IPv4/IPv6 Fast Downloader with a Dual-Stack TCP Server and Homophonic Encryption/Decryption.

The application supports parallel file downloading over multiple TCP connections, configurable server-side rate limiting, graphical and command-line interfaces, and SHA-256 integrity verification.

## 1. Project Features

- IPv4 TCP client.
- IPv6 TCP client.
- Dual-stack TCP server.
- Homophonic encryption and decryption.
- Custom application-layer communication protocol.
- File information and offset-based segment requests.
- Parallel downloads using 1, 2, 4, 8 or 16 TCP connections.
- Ordered reconstruction of downloaded segments.
- SHA-256 integrity verification.
- Safe output file replacement and temporary-file cleanup.
- Server rate limiting: Unlimited, Per-Connection and Global.
- Graphical interfaces for all three applications.
- Error handling, timeouts, cancellation and recovery.
- Automated functional, integration and performance testing.

## 2. Development Environment

| Component | Version |
|---|---|
| Operating system | Windows 10 |
| Programming language | C++11 |
| Framework | Qt 5.12.11 |
| Compiler | MinGW 7.3.0, 32-bit |
| Build system | QMake 3.1 |
| Build configuration | Release |

## 3. Project Structure

| Directory / File | Description |
|---|---|
| `IPv4Client/` | IPv4 client application |
| `IPv6Client/` | IPv6 client application |
| `Server/` | Dual-stack TCP server |
| `ClientCommon/` | Shared client functionality and download management |
| `Common/` | Protocol, cipher, constants and shared utilities |
| `Tests/` | Unit, regression and integration tests |
| `TestFiles/` | Files served by the server |
| `Benchmarks/` | Performance benchmark and analysis scripts |
| `Documentation/` | Technical documentation |
| `Documentation/PerformanceResults/` | CSV measurements, summary and generated charts |
| `Downloads/` | Downloaded files and test outputs |
| `FastDownloader.pro` | Top-level Qt project |

## 4. Building the Project

Open a Qt / MinGW command prompt and navigate to the project directory.

Create or enter the build directory:

```cmd
mkdir build
cd build
```

Generate the Release build files:

```cmd
qmake ..\FastDownloader.pro -r CONFIG+=release CONFIG-=debug
```

Build all applications and test projects:

```cmd
mingw32-make -j4
```

The resulting executables are located in:

```text
build/
├── IPv4Client/release/IPv4Client.exe
├── IPv6Client/release/IPv6Client.exe
├── Server/release/Server.exe
└── Tests/.../release/
```

## 5. Running the Applications

The default server and clients communicate through local loopback interfaces:

- IPv4: `127.0.0.1`
- IPv6: `::1`
- TCP port: `27015`

### 5.1. Starting the Server

Start the server from the `build` directory:

```cmd
Server\release\Server.exe
```

The default rate-limiting mode is Unlimited.

The server accepts the following configuration options:

| Option | Description |
|---|---|
| `--mode unlimited` | No configured rate limit |
| `--mode per-connection` | Rate limit applied independently to each connection |
| `--mode global` | Shared aggregate rate limit |
| `--rate 100` | Configured rate in KiB/s |
| `--root path` | Directory containing downloadable files |
| `--help` | Display command-line help |
| `--version` | Display application version |

The permitted configured rate is 4–1024 KiB/s.

Example: start the server with a global rate limit of 100 KiB/s:

```cmd
Server\release\Server.exe --mode global --rate 100 --root ..\TestFiles
```

Example: start the server with per-connection rate limiting:

```cmd
Server\release\Server.exe --mode per-connection --rate 100 --root ..\TestFiles
```

If no root directory is specified, the server uses its default `TestFiles` directory.

### 5.2. IPv4 Client

The IPv4 client supports three command-line operations:

```text
info <FileId>
segment <FileId> <Offset> <Length>
download <FileId> <Connections>
```

Examples:

Request file information:

```cmd
IPv4Client\release\IPv4Client.exe info OneMiB
```

Request a segment:

```cmd
IPv4Client\release\IPv4Client.exe segment OneMiB 0 4096
```

Download a complete file using four parallel connections:

```cmd
IPv4Client\release\IPv4Client.exe download OneMiB 4
```

### 5.3. IPv6 Client

The IPv6 client provides the same operations:

```cmd
IPv6Client\release\IPv6Client.exe info OneMiB
```

```cmd
IPv6Client\release\IPv6Client.exe segment OneMiB 0 4096
```

```cmd
IPv6Client\release\IPv6Client.exe download OneMiB 4
```

The number of parallel connections can be configured from 1 to 16.

### 5.4. Graphical User Interfaces

All three applications support graphical mode through the `--gui` argument.

Run from the `build` directory:

```cmd
Server\release\Server.exe --gui
```

```cmd
IPv4Client\release\IPv4Client.exe --gui
```

```cmd
IPv6Client\release\IPv6Client.exe --gui
```

The client GUI provides download configuration, total and individual segment progress, transfer statistics, cancellation and SHA-256 verification.

The server GUI provides Start/Stop controls, rate-limiting configuration, active IPv4/IPv6 connection monitoring and event logging.

## 6. Homophonic Cipher

The project implements a homophonic substitution cipher with:

- 26 uppercase English letters.
- 26 lowercase English letters.
- Three unique code values per letter.
- 156 unique code values in total.
- One-byte representation for each encoded character.
- Random selection of a code value during encryption.

**Input limitation:** the cipher accepts only uppercase and lowercase English alphabet letters. It does not support arbitrary binary data, digits, spaces or punctuation.

The cipher was implemented to satisfy the project requirements and is not intended to provide modern cryptographic security.

Detailed description: [Homophonic Cipher](Documentation/HomophonicCipher.md).

## 7. Testing

The project contains QtTest-based unit tests and PowerShell-based regression and integration tests.

From the `build` directory, run the regression suite:

```cmd
powershell -NoProfile -ExecutionPolicy Bypass -File ..\Tests\RunAllTests.ps1 -Suite Regression
```

Run the integration suite:

```cmd
powershell -NoProfile -ExecutionPolicy Bypass -File ..\Tests\RunAllTests.ps1 -Suite Integration
```

Run both suites:

```cmd
powershell -NoProfile -ExecutionPolicy Bypass -File ..\Tests\RunAllTests.ps1 -Suite All
```

The test infrastructure checks protocol behavior, file transfers, boundary conditions, parallel connections, rate limiting, error handling, recovery and long-running operation.

### F13 Validation Results

| Test suite | Result |
|---|---:|
| Regression groups | 38/38 PASS |
| QtTest entries | 121/121 PASS |
| End-to-end testing | 60/60 PASS |
| Boundary testing | 92/92 PASS |
| Mixed client scenarios | 6/6 PASS |
| Rate-limit integration | 26/26 PASS |
| Long-run testing | 176/176 PASS |
| Client inactivity timeout | 2/2 PASS |
| Manual GUI testing | 7/7 PASS |

Detailed results: [Functional and Integration Testing](Documentation/FunctionalAndIntegrationTesting.md).

## 8. Performance Benchmarking

Performance testing evaluates:

| Parameter | Configurations |
|---|---|
| Protocol | IPv4, IPv6 |
| Rate limiting | Unlimited, Per-Connection, Global |
| File size | 1 MiB, 5 MiB, 10 MiB |
| Parallel connections | 1, 2, 4, 8, 16 |
| Repetitions | 3 |
| Configured rate | 100 KiB/s |

Run the benchmark suite from the project root:

```cmd
powershell -NoProfile -ExecutionPolicy Bypass -File Benchmarks\RunPerformanceBenchmarks.ps1
```

The benchmark script generates raw CSV measurements in `build\BenchmarkResults`.

Install the Python dependency:

```cmd
python -m pip install -r Benchmarks\requirements.txt
```

Analyze the latest benchmark results:

```cmd
python Benchmarks\AnalyzePerformance.py
```

The analysis generates a summary CSV and performance charts.

### F14 Validation Results

| Metric | Result |
|---|---:|
| Benchmark executions | 270/270 PASS |
| Measurement groups | 90 |
| Failed executions | 0 |
| Generated charts | 39 |
| Raw measurements | 270 |

The completed benchmark results are preserved in `Documentation/PerformanceResults/`:

- `PerformanceMeasurements.csv` — raw measurements.
- `PerformanceSummary.csv` — aggregated measurement groups.
- `Charts/` — 39 generated performance charts.

Detailed analysis: [Performance Analysis](Documentation/PerformanceAnalysis.md).

## 9. Technical Documentation

| Document | Description |
|---|---|
| [Technical Specification](Documentation/TechnicalSpecification.md) | System requirements and architecture |
| [Application Protocol](Documentation/ApplicationProtocol.md) | Message format and communication protocol |
| [SDL](Documentation/SDL.md) | System Description Language diagrams |
| [MSC](Documentation/MSC.md) | Message Sequence Charts |
| [Homophonic Cipher](Documentation/HomophonicCipher.md) | Encryption and decryption implementation |
| [Dual-Stack Server](Documentation/DualStackServer.md) | Server architecture and operation |
| [Client Applications](Documentation/ClientApplications.md) | IPv4 and IPv6 clients |
| [Encrypted Segment Transfer](Documentation/EncryptedSegmentTransfer.md) | Encrypted network data transfer |
| [Parallel Downloading](Documentation/ParallelDownloading.md) | Parallel segment downloading and reconstruction |
| [Rate Limiting](Documentation/RateLimiting.md) | Token Bucket and rate-limiting modes |
| [Graphical User Interfaces](Documentation/GraphicalUserInterfaces.md) | Application GUIs |
| [Error Handling and Recovery](Documentation/ErrorHandlingAndRecovery.md) | Failure detection and recovery |
| [Functional and Integration Testing](Documentation/FunctionalAndIntegrationTesting.md) | Functional and integration test results |
| [Performance Analysis](Documentation/PerformanceAnalysis.md) | Benchmark methodology and results |

## 10. Project Status

The implementation and validation phases F0–F14 have been completed.

The project includes the IPv4 and IPv6 clients, dual-stack server, application protocol, homophonic cipher, parallel downloading, rate limiting, graphical interfaces, error handling, automated testing and performance analysis.