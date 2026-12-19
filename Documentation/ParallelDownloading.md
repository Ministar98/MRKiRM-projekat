# F9 - Parallel File Downloading

## 1. Objective

Implement complete file downloading using multiple simultaneous TCP connections, encrypted segment transfer, file reconstruction and SHA-256 integrity verification.

Both IPv4 and IPv6 client applications support the same downloading mechanism.

## 2. Implemented components

| Component | Responsibility |
|---|---|
| SegmentPlanner | Divides a file into contiguous segments |
| FileSegment | Stores segment offset and length |
| DownloadManager | Coordinates the complete download |
| TcpClient | Handles individual TCP connections |
| SegmentWriter | Stores received segment data |
| QTemporaryDir | Manages temporary segment files |
| QSaveFile | Safely commits the reconstructed file |
| QCryptographicHash | Calculates and verifies SHA-256 |

## 3. Segment planning

The supported number of requested segment connections is between 1 and 16.

For a non-empty file:

- N = min(requestedConnections, fileSize)
- Q = fileSize / N
- R = fileSize % N

The first R segments contain Q + 1 bytes. The remaining segments contain Q bytes.

Segment offsets are calculated cumulatively.

The resulting segments cover the entire file without gaps or overlaps.

Empty files require no segment connections.

## 4. Download procedure

1. Establish a metadata connection.
2. Send an encrypted FILE_INFO_REQ.
3. Receive file size and SHA-256.
4. Calculate segment offsets and lengths.
5. Create temporary segment files.
6. Establish segment TCP connections asynchronously.
7. Send SEGMENT_REQ messages.
8. Receive and decrypt SEGMENT_DATA messages.
9. Write decrypted data to temporary files.
10. Validate SEGMENT_END and received segment lengths.
11. Reconstruct the file in ascending offset order.
12. Calculate SHA-256 during reconstruction.
13. Compare calculated and expected SHA-256 values.
14. Commit the output file only after successful verification.
15. Remove temporary files and release resources.

Segments may complete in any order.

## 5. DownloadManager states

- Idle
- FetchingMetadata
- Downloading
- Assembling
- Verifying
- Completed
- Failed

The DownloadManager returns to Idle after completion or failure.

## 6. Communication sequence

```mermaid
sequenceDiagram
    participant C as DownloadManager
    participant M as Metadata TcpClient
    participant W as Segment TcpClients
    participant S as Dual-stack Server
    participant D as Local Storage

    C->>M: Request file metadata
    M->>S: FILE_INFO_REQ
    S-->>M: FILE_INFO_RESP
    M-->>C: File size and SHA-256
    C->>C: Calculate segment plan

    par Parallel segment connections
        C->>W: Start segment requests
        W->>S: SEGMENT_REQ
        loop Segment blocks
            S-->>W: Encrypted SEGMENT_DATA
            W->>W: Decrypt data
            W->>D: Write temporary segment
        end
        S-->>W: SEGMENT_END
        W-->>C: Segment completed
    end

    C->>D: Read segments in offset order
    C->>C: Calculate and verify SHA-256
    alt Valid SHA-256
        C->>D: Commit reconstructed file
    else Invalid SHA-256
        C->>D: Discard incomplete output
    end
    C->>D: Remove temporary files
```

## 7. Command-line interface

IPv4Client.exe download FileId Connections

IPv6Client.exe download FileId Connections

Examples:

- IPv4Client.exe download TestFile 4
- IPv6Client.exe download TenMiB 16

The existing info and segment commands remain supported.

## 8. Functional test results

| File | Protocol | Segment connections | Size (B) | Time (s) | Result |
|---|---|---:|---:|---:|---|
| TestFile | IPv4 | 4 | 16384 | 0.214 | PASS |
| OneMiB | IPv4 | 1 | 1048576 | 0.373 | PASS |
| OneMiB | IPv6 | 4 | 1048576 | 0.379 | PASS |
| FiveMiB | IPv4 | 8 | 5242880 | 0.755 | PASS |
| TenMiB | IPv6 | 16 | 10485760 | 1.388 | PASS |
| TenMiB | IPv6 | 16 | 10485760 | 1.386 | PASS |
| Small | IPv4 | 16 | 52 | 0.519 | PASS |
| Empty | IPv6 | 0 | 0 | 0.084 | PASS |
| Tiny | IPv4 | 3 | 3 | 0.151 | PASS |
| RandomFile | IPv6 | 16 | 1000003 | 0.855 | PASS |

All ten downloads passed SHA-256 verification.

Independent binary comparisons confirmed the reconstructed files. For the repeated TenMiB test, the binary comparison was performed after the second download.

The RandomFile test uses deterministic pseudorandom alphabetic content to improve offset and reconstruction verification.

## 9. Negative test results

| Scenario | Expected exit code | Actual exit code | Result |
|---|---:|---:|---|
| Missing file | 3 | 3 | PASS |
| Invalid file content | 3 | 3 | PASS |
| Zero connections | 1 | 1 | PASS |
| More than 16 connections | 1 | 1 | PASS |
| Invalid file identifier | 1 | 1 | PASS |
| Missing argument | 1 | 1 | PASS |
| Interrupted segment transfer | 3 | 3 | PASS |
| Incorrect SHA-256 | 3 | 3 | PASS |

The interrupted transfer was detected after receiving four of eight expected bytes.

The incorrect SHA-256 test completed segment reception but rejected the reconstructed file.

An existing output file remained unchanged after failed integrity verification.

Temporary directories were removed after successful and unsuccessful downloads.

## 10. Regression test results

| Test suite | Passed | Failed |
|---|---:|---:|
| HomophonicCipherTests | 12 | 0 |
| ProtocolTests | 24 | 0 |
| FileManagerTests | 18 | 0 |
| SegmentPlannerTests | 16 | 0 |
| SegmentIntegrity | 4 | 0 |
| ServerProtocol | 10 | 0 |
| ConcurrentProtocol | 16 | 0 |
| ConcurrentTransfer | 16 | 0 |
| **Total** | **116** | **0** |

Qt Test totals include initialization and cleanup checks.

The concurrent transfer test verified 10485760 bytes using eight IPv4 and eight IPv6 client processes in 1.7147571 seconds.

## 11. Limitations at the End of F9

- Server-side rate limiting is not implemented yet.
- Current measurements are preliminary functional measurements, not controlled performance benchmarks.
- Download duration includes metadata retrieval, segment transfer, reconstruction and integrity verification.
- File reconstruction and hashing currently execute synchronously.
- Temporary segments and reconstructed output require additional disk space.
- Failure injection tests currently use one IPv4 segment connection.
- Advanced error recovery and graphical user interfaces were not yet implemented at the end of F9.

These limitations describe the project state at the completion
of F9. Subsequent phases introduced server rate limiting (F10),
graphical user interfaces (F11) and error handling and recovery (F12).
Performance benchmarking was added in F14.

## 12. Conclusion

F9 successfully implements complete encrypted file downloading through multiple TCP connections.

Correct segment planning, asynchronous transfers, ordered reconstruction, SHA-256 verification and safe output handling have been confirmed.

All executed regression checks passed.

F9 status: PASS.