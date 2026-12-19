# Fast Downloader – Technical Specification

**Version:** 1.0

## 1. Project Overview

Fast Downloader is an IPv4/IPv6 file transfer system that uses multiple parallel TCP connections to accelerate file downloads.

The system consists of three applications:

- IPv4 TCP Client
- IPv6 TCP Client
- Dual-Stack TCP Server

The server accepts simultaneous connections from IPv4 and IPv6 clients and provides file metadata and segment transfer services.

The clients support individual segment requests and complete file downloads using multiple parallel connections. Transferred content is protected using an educational homophonic cipher and verified using SHA-256.

Both command-line and graphical interfaces are supported.

## 2. Functional Requirements

| ID | Requirement |
|---|---|
| FR-01 | Establish TCP connections over IPv4. |
| FR-02 | Establish TCP connections over IPv6. |
| FR-03 | Accept IPv4 and IPv6 connections through a dual-stack server. |
| FR-04 | Handle multiple simultaneous client connections. |
| FR-05 | Retrieve file size and SHA-256 metadata. |
| FR-06 | Download individual file segments using an offset and length. |
| FR-07 | Download complete files using multiple parallel TCP connections. |
| FR-08 | Reconstruct downloaded segments into the original file. |
| FR-09 | Encrypt and decrypt supported content using a homophonic cipher. |
| FR-10 | Support Unlimited, Per-Connection and Global rate limiting modes. |
| FR-11 | Measure download duration and throughput. |
| FR-12 | Display download progress and transfer statistics. |
| FR-13 | Validate requests and handle network and file operation errors. |
| FR-14 | Verify reconstructed file integrity using SHA-256. |
| FR-15 | Provide graphical interfaces for all three applications. |
| FR-16 | Support command-line operation alongside graphical interfaces. |
| FR-17 | Support cancellation and recovery from unsuccessful download operations. |

## 3. Non-Functional Requirements

- Successfully reconstructed files must be byte-for-byte identical to their original supported content.
- Homophonic encryption must preserve the number of content bytes.
- GUI operations must remain responsive during network transfers.
- File transfers must use block-based processing rather than loading entire files into memory.
- Each TCP connection must have independent protocol parsing state.
- Shared modules must be reused by the client applications.
- The system must be compatible with C++11 and Qt 5.12.11.
- Failed transfers must not replace previously existing output files.
- Temporary files must be cleaned up after successful and unsuccessful operations.

## 4. System Architecture

### 4.1. Client Applications

IPv4 and IPv6 clients share the same download functionality and differ primarily in the IP protocol used for network communication.

Main logical components:

- ClientWindow – graphical interface and user interaction.
- ClientApplication – command-line and application-level coordination.
- DownloadManager – coordinates complete downloads.
- SegmentPlanner – calculates segment offsets and lengths.
- TcpClient – manages individual TCP connections.
- MessageParser – reconstructs application messages from TCP streams.
- SegmentWriter – handles received segment data and safe file writing.

The clients support metadata requests, individual segment requests and complete parallel downloads.

### 4.2. Server Application

The server uses one dual-stack QTcpServer listening socket to accept IPv4 and IPv6 connections.

Main logical components:

- ConnectionManager – manages accepted connections and server configuration.
- ClientHandler – processes requests and manages individual client connections.
- FileManager – resolves file identifiers, validates segment requests and reads file data.
- RateLimiter – implements per-connection rate limiting.
- GlobalRateLimiter – coordinates shared bandwidth allocation.
- ServerWindow – provides graphical server configuration and monitoring.

The server uses asynchronous, event-driven network processing.

The maximum number of active server connections is 64.

### 4.3. Shared Components

- HomophonicCipher – shared encryption and decryption implementation.
- Protocol – message definitions, serialization and validation.
- MessageParser – TCP stream message reconstruction.

## 5. File Download Procedure

A complete download follows these steps:

1. The client establishes a metadata TCP connection.
2. The client requests file metadata.
3. The server returns file size and SHA-256.
4. The client calculates the segment plan.
5. Temporary storage is prepared for individual segments.
6. The client establishes parallel TCP connections.
7. Each connection requests one file segment.
8. The server reads and encrypts the requested content.
9. The client receives and decrypts segment data.
10. Received segments are stored in temporary files.
11. Completed segments are validated.
12. The client reconstructs the file in ascending offset order.
13. SHA-256 is calculated and compared with the expected hash.
14. The reconstructed output is committed only after successful verification.
15. Temporary resources are released.

Supported parallel connection counts are 1, 2, 4, 8 and 16.

Segment planning ensures complete file coverage without gaps or overlaps.

Empty files are handled without segment connections.

## 6. Homophonic Encryption

The homophonic cipher supports the 52 uppercase and lowercase English letters.

Three unique one-byte code symbols are assigned to each letter, resulting in 156 possible code symbols.

During encryption, one of the three symbols assigned to the original letter is selected.

Decryption maps each code symbol back to its corresponding letter.

The cipher preserves the content length.

The supported content is limited to uppercase and lowercase English alphabetic characters. Arbitrary binary data, digits, spaces and punctuation are not supported as encrypted file content.

Binary protocol headers, numeric control fields and SHA-256 values are serialized separately and are not encrypted using the homophonic cipher.

The cipher is intended for educational purposes and is not a modern cryptographic security mechanism.

## 7. Technical Parameters

| Parameter | Value |
|---|---|
| Transport protocol | TCP |
| IPv4 loopback address | 127.0.0.1 |
| IPv6 loopback address | ::1 |
| Default server port | 27015 |
| Maximum active server connections | 64 |
| Supported parallel download connections | 1–16 |
| Server transfer block size | Up to 4096 B |
| Application protocol header | 5 B |
| Maximum application payload | 4096 B |
| Maximum application message | 4101 B |
| File size representation | Unsigned 64-bit integer |
| Segment offset representation | Unsigned 64-bit integer |
| Segment length representation | Unsigned 64-bit integer |
| Supported encrypted characters | A–Z, a–z |
| Code symbols per letter | 3 |
| Total code symbols | 156 |
| Code symbol size | 1 B |
| Default rate limiting mode | Unlimited |
| Default configured rate | 100 KiB/s |
| Supported configured rate | 4–1024 KiB/s |
| Integrity verification | SHA-256 |

## 8. Server Rate Limiting

The server implements three transfer rate modes:

- **Unlimited:** no simulated transfer rate limit.
- **Per-Connection:** an independent Token Bucket rate limit for each TCP connection.
- **Global:** a shared Token Bucket rate limit across all active TCP connections.

Global mode uses FIFO scheduling to coordinate access to the shared bandwidth allocation.

Rate limiting applies to file data payloads. Protocol headers and TCP/IP overhead are excluded.

The configured rate is adjustable through command-line options and the graphical server interface.

## 9. Performance Benchmarking

Performance benchmarking evaluates the effect of parallel TCP connections and server rate limiting.

The benchmark configuration includes:

- IPv4 and IPv6 clients.
- Unlimited, Per-Connection and Global modes.
- File sizes of 1 MiB, 5 MiB and 10 MiB.
- 1, 2, 4, 8 and 16 parallel connections.
- Three repetitions per measurement group.
- Configured rate of 100 KiB/s for limited modes.

The benchmark suite completed 270 successful executions across 90 measurement groups.

Results include:

- Download duration.
- Average throughput.
- Speedup relative to one connection.
- Parallel efficiency.
- Comparison of IPv4 and IPv6 performance.
- Comparison of Per-Connection and Global rate limiting.

Raw measurements, summary data and generated charts are stored in `Documentation/PerformanceResults/`.

Detailed methodology and results are documented in `PerformanceAnalysis.md`.

## 10. Error Handling and Recovery

The system validates application messages, file identifiers and segment boundaries.

Network and transfer failures are detected and reported.

The client validates received segment lengths and the final SHA-256 hash.

Failed downloads do not replace previously saved output files.

Temporary segment files and incomplete reconstructed output are discarded when an operation fails.

The server manages disconnected clients and releases their associated resources.

The system also supports download cancellation and subsequent download operations.

## 11. Graphical Interfaces

All three applications provide Qt Widgets graphical interfaces.

Client interfaces support:

- Server address configuration.
- File selection.
- Parallel connection selection.
- Download and cancellation controls.
- Overall and individual segment progress.
- Download statistics.
- SHA-256 verification status.
- Event and error logging.

The server interface supports:

- Root directory configuration.
- Server start and stop.
- Rate limiting configuration.
- Active connection monitoring.
- IPv4 and IPv6 connection statistics.
- Connection event logging.

Existing command-line interfaces remain available.

## 12. Development Environment

- Operating system: Windows 10
- Programming language: C++11
- Framework: Qt 5.12.11
- IDE: Qt Creator 4.15.0
- Compiler: MinGW GCC 7.3.0, 32-bit
- Build system: QMake
- Version control: Git
- Repository hosting: GitHub

## 13. Acceptance Criteria and Verification

The implemented system was verified against the following criteria:

- Successful IPv4 and IPv6 communication.
- Simultaneous acceptance of IPv4 and IPv6 connections.
- Multiple concurrent client connections.
- Correct application protocol serialization and parsing.
- Successful homophonic encryption and decryption.
- Successful individual segment transfers.
- Successful parallel file downloads.
- Correct file reconstruction.
- SHA-256 integrity verification.
- Correct operation of all three rate limiting modes.
- Handling of invalid requests and interrupted connections.
- Functional graphical interfaces for all applications.
- Successful performance benchmark execution.

Final testing included regression, integration, boundary, concurrency, long-run and GUI testing.

The F13 final regression suite completed 206/206 checks successfully. The F14 benchmark suite completed 270/270 executions successfully.

Detailed results are available in `FunctionalAndIntegrationTesting.md` and `PerformanceAnalysis.md`.

## 14. Development Methodology

The project was implemented incrementally through development phases F0–F14.

Each completed phase was verified through appropriate tests and documented before being committed to version control.

The implementation includes the application protocol, communication diagrams, shared modules, client and server applications, encrypted segment transfer, parallel downloading, rate limiting, graphical interfaces, error handling and performance benchmarking.

**Project implementation status: F0–F14 completed.**