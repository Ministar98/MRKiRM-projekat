# F8 - Encrypted Segment Transfer

## 1. Objective

Implement encrypted file segment transfer between IPv4
and IPv6 clients and the dual-stack TCP server.

Each TCP connection transfers one requested file segment.

## 2. Implemented Components

### FileManager

- Resolves file identifiers to server-side files.
- Validates file identifiers and segment boundaries.
- Calculates file size and SHA-256 metadata.
- Opens files and seeks to the requested offset.
- Reads file content in blocks of up to 4096 bytes.
- Validates plaintext against the English alphabet.
- Maintains independent file positions for each client.

### ClientHandler

- Processes FILE_INFO_REQ and SEGMENT_REQ messages.
- Sends FILE_INFO_RESP with file size and SHA-256.
- Encrypts file blocks using the homophonic cipher.
- Sends SEGMENT_DATA messages followed by SEGMENT_END.
- Uses asynchronous, event-driven transfer.
- Limits the Qt pending output buffer to 64 KiB.
- Processes up to 16 blocks per scheduled batch.
- Supports multiple independent TCP connections.
- Releases file and connection resources after transfer.

### SegmentWriter

- Writes decrypted data directly to disk.
- Uses QSaveFile for safe file replacement.
- Validates the expected number of bytes.
- Commits the output only after successful transfer.
- Discards incomplete or unsuccessful transfers.
- Preserves previously saved files when a transfer fails.

## 3. Transfer Sequence

1. Client establishes a TCP connection.
2. Client sends an encrypted file identifier,
   requested offset and segment length.
3. Server decrypts the file identifier.
4. Server validates the requested segment.
5. Server reads the requested file blocks.
6. Server encrypts each block using the homophonic cipher.
7. Server sends SEGMENT_DATA messages.
8. Client decrypts and writes each received block.
9. Server sends SEGMENT_END.
10. Client verifies the received byte count.
11. Client commits the output file.
12. TCP connection is closed.

Binary protocol fields are serialized separately
and are not encrypted.

## 4. Test Files

| File | Size in bytes |
|---|---:|
| Small.txt | 52 |
| TestFile.txt | 16384 |
| OneMiB.txt | 1048576 |
| FiveMiB.txt | 5242880 |
| TenMiB.txt | 10485760 |
| Empty.txt | 0 |
| Invalid.txt | 9 |

Test files are generated using GenerateTestFiles.ps1.

Generated files and downloaded segments are excluded
from version control.

## 5. Client Exit Codes

| Code | Description |
|---|---|
| 0 | Successful request |
| 1 | Invalid arguments or request initialization failure |
| 2 | Server error |
| 3 | Network or protocol error |
| 4 | Local file operation error |

## 6. Content Integrity Tests

| Client | File | Offset | Length | Result |
|---|---|---:|---:|---|
| IPv4 | Small | 0 | 52 | PASS |
| IPv6 | TestFile | 4096 | 8192 | PASS |
| IPv4 | TestFile | 4096 | 10000 | PASS |
| IPv6 | OneMiB | 0 | 1048576 | PASS |

Total verified bytes: 1066820.

All downloaded segments matched the original content
byte-for-byte and produced identical SHA-256 hashes.

## 7. Error Handling Tests

The following scenarios were successfully tested:

- Missing file.
- Invalid file identifier.
- Invalid segment boundaries.
- Zero segment length.
- Segment length overflow.
- Invalid plaintext characters.
- Segment request for an empty file.
- Incomplete segment transfer.
- Removal of unsuccessful output files.
- Preservation of previously saved files.
- Successful requests after previous failures.

An incomplete transfer containing four received bytes
was rejected with client exit code 3.

No incomplete output file was committed.

An unsuccessful attempt to overwrite an existing
52-byte file preserved its original content.

## 8. Concurrent Transfer Test

Test configuration:

- Source file: TenMiB.txt.
- Client processes: 16.
- IPv4 clients: 8.
- IPv6 clients: 8.
- Segment size: 655360 bytes.
- Total transferred data: 10485760 bytes.

Measured results:

| Metric | Result |
|---|---:|
| Successful transfers | 16 |
| Failed transfers | 0 |
| Verified bytes | 10485760 |
| Elapsed time | 1.7953911 s |
| Aggregate effective throughput | 5.57 MiB/s |
| Peak observed active connections | 3 |

All segment SHA-256 values matched the expected values.

The measured time includes client process startup
and transfer completion.

This is a preliminary functional measurement,
not a controlled performance benchmark.

Due to the absence of rate limiting, some transfers
completed before the remaining clients connected.

The test does not demonstrate 16 simultaneously
active file transfers.

## 9. Concurrent Protocol Test

Sixteen TCP connections were opened before completing
their fragmented requests.

- IPv4 connections: 8.
- IPv6 connections: 8.
- Incomplete headers were sent to all connections.
- No premature response was received.
- Remaining request bytes were sent in reverse order.
- All expected server responses were received.
- All connections were closed correctly.

Result: 16/16 PASS.

## 10. Final Regression Results

| Test suite | Passed | Failed |
|---|---:|---:|
| HomophonicCipherTests | 12 | 0 |
| ProtocolTests | 24 | 0 |
| FileManagerTests | 18 | 0 |
| TestSegmentIntegrity | 4 | 0 |
| TestConcurrentTransfer | 16 | 0 |
| TestServerProtocol | 10 | 0 |
| TestConcurrentProtocol | 16 | 0 |
| Total | 100 | 0 |

Qt Test totals include initialization and cleanup methods.

Additional manual positive and negative tests
are not included in this total.

## 11. Limitations at the End of F8

- Automatic parallel downloading is not implemented.
- Automatic file reconstruction is not implemented.
- Server rate limiting is not implemented.
- Metadata hashing is synchronous.
- Server-side inactivity timeout is not implemented.
- The maximum number of active server connections
  is not explicitly limited.
- Simultaneous file transfer over 16 active connections
  remains to be verified under controlled conditions.
- Source files are expected to remain unchanged
  during transfer.

These limitations describe the project state at the completion
of F8. Several of them were addressed in subsequent development
phases, including F9 - Parallel File Downloading,
F10 - Server Rate Limiting and F12 - Error Handling and Recovery.

## 12. Conclusion

F8 successfully implements encrypted segment transfer,
safe disk writing, content integrity verification
and concurrent IPv4/IPv6 client support.

All planned F8 tests passed.

This milestone established the foundation for subsequent
development phases, beginning with F9 - Parallel File Downloading.