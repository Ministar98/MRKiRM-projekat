# F12 - Error Handling and Recovery

## 1. Overview

Phase F12 improves the reliability of the Fast Downloader system by introducing additional server-side resource protection, TCP connection lifecycle management, client-side cancellation and recovery mechanisms, and file system error handling.

The implementation preserves compatibility with the existing IPv4 and IPv6 clients, application protocol, homophonic cipher, parallel downloading, rate limiting and graphical user interfaces.

## 2. Objectives

- Detect invalid and incomplete client requests.
- Prevent inactive connections from occupying server resources indefinitely.
- Limit the maximum number of active server connections.
- Detect stalled outgoing transfers.
- Ensure controlled TCP connection termination.
- Release resources after unexpected disconnections.
- Support safe download cancellation and subsequent download attempts.
- Prevent incomplete or corrupted downloads from replacing existing files.
- Detect insufficient disk space before segment downloading.
- Verify reliability through automated negative and regression testing.

## 3. Server-Side Resource Protection

### 3.1 Request Timeout

Each accepted TCP connection has a request timeout of 5000 milliseconds.

The timer starts when the connection handler begins processing the connection and stops when a complete application request is received.

The timeout applies to:

- Idle connections.
- Incomplete application headers.
- Incomplete application requests.

If the request is not completed within the configured interval, the server aborts the connection and releases its associated resources.

### 3.2 Maximum Active Connections

The server supports a maximum of 64 active TCP connections.

When the limit is reached, additional incoming connections are rejected without creating additional client handlers.

Existing connections remain operational.

After an active connection is released, the server can accept a new connection.

The limit applies collectively to IPv4 and IPv6 connections.

### 3.3 Transfer Watchdog

A transfer watchdog with a timeout of 30000 milliseconds detects stalled outgoing transfers.

The watchdog monitors pending data in the Qt socket output buffer.

It is activated when outgoing data remains queued and is restarted when socket write progress is detected.

The watchdog is stopped when the output buffer becomes empty.

Normal rate-limited transfers are not considered stalled merely because their total duration exceeds 30 seconds.

If pending data cannot make progress within the configured interval, the connection is aborted.

### 3.4 Connection Closing Timeout

A closing timeout of 5000 milliseconds prevents connections from remaining indefinitely in the closing state.

After the final application message is queued, the server initiates graceful TCP disconnection.

If the connection does not close within the configured interval, the server aborts it and releases its resources.

### 3.5 Server Protection Parameters

| Parameter | Value |
|---|---:|
| Request timeout | 5000 ms |
| Transfer watchdog timeout | 30000 ms |
| Closing timeout | 5000 ms |
| Maximum active connections | 64 |
| Maximum pending socket output | 64 KiB |

## 4. TCP Connection Lifecycle Management

### 4.1 Graceful Connection Termination

Under normal operating conditions, the server queues the final application message and initiates graceful TCP disconnection.

The closing timer ensures that this process cannot continue indefinitely.

### 4.2 Unexpected Disconnection

When a client disconnects before completing a segment transfer, the server detects the interruption and releases the associated resources.

The server remains operational and continues accepting new IPv4 and IPv6 connections.

### 4.3 Centralized Resource Cleanup

The ClientHandler class uses a centralized cleanupResources() method.

Resource cleanup includes:

- Stopping the request timer.
- Stopping the transfer scheduling timer.
- Stopping the transfer watchdog.
- Stopping the closing timer.
- Disabling further transfer scheduling.
- Releasing global rate limiter registration.
- Closing the active source file.

Connection lifecycle flags prevent repeated completion and cleanup operations.

### 4.4 Socket Error Handling

Socket errors are handled through a dedicated error handler.

Queued signal delivery reduces the risk of reentrant cleanup during socket operations.

Unexpected socket errors may result in connection abortion and resource cleanup.

## 5. Client-Side Error Handling

### 5.1 Connection and Transfer Timeouts

The client uses the following timeout parameters:

| Parameter | Value |
|---|---:|
| Connection timeout | 5000 ms |
| Transfer inactivity timeout | 90000 ms |
| Closing timeout | 5000 ms |

The client detects connection failures, interrupted transfers and prolonged transfer inactivity.

A closing timeout prevents the client from remaining indefinitely in the closing state.

### 5.2 Application Protocol Validation

The client rejects:

- Invalid application protocol headers.
- Unexpected message types.
- Invalid encrypted segment data.
- Incomplete segments.
- Segments exceeding the requested length.
- Premature server disconnection.

A segment is accepted only when the expected number of bytes has been received and a valid SEGMENT_END message has been processed.

### 5.3 Request Generation Tracking

The TcpClient class uses a request generation counter to distinguish different request lifecycles.

Generation checks prevent processing from an earlier request from continuing after the request has been cancelled or replaced.

### 5.4 Download Generation Tracking

The DownloadManager class uses a download generation counter.

Generation checks are applied to metadata callbacks, segment callbacks, progress notifications and scheduled file reconstruction.

This mechanism prevents obsolete callbacks from modifying the state of a newer download operation.

## 6. Cancellation and Recovery

The client supports cancellation of an active download.

Cancellation includes:

- Cancelling active TCP requests.
- Disconnecting obsolete signal handlers.
- Cancelling incomplete segment writes.
- Releasing temporary segment resources.
- Removing temporary download directories.
- Returning the DownloadManager to an idle state.

A new download can be initiated after cancellation or failure without restarting the client application.

Recovery refers to starting a new download attempt. Automatic continuation from the last successfully received byte is not implemented.

## 7. File System Error Handling

### 7.1 Safe File Writing

SegmentWriter uses QSaveFile to prevent incomplete writes from replacing existing files.

Direct write fallback is disabled.

Write operations validate both the number of written bytes and the reported file device error.

Incomplete, invalid or cancelled writes are discarded.

### 7.2 Disk Space Validation

Before starting segment downloads, DownloadManager checks available storage using QStorageInfo.

The estimated required disk space is twice the expected file size.

This estimate accounts for temporary segment storage and final file reconstruction.

If the available space is insufficient, the download is rejected before segment connections are established.

Read-only storage is also rejected.

If storage information is unavailable, a warning is generated and subsequent file operations remain responsible for detecting errors.

### 7.3 Temporary Storage

Temporary segments are stored in a dedicated QTemporaryDir directory.

Temporary storage creation and segment writer initialization failures are reported to the user.

Temporary directories are removed after successful completion, cancellation or failure.

If directory removal fails, a warning is generated.

### 7.4 File Reconstruction and Integrity

Downloaded segments are reconstructed in their original order.

The reconstructed file size and SHA-256 hash are verified before committing the final output file.

If reconstruction or integrity verification fails, the incomplete output is discarded and any existing destination file is preserved.

## 8. Automated Testing

### 8.1 QtTest Applications

Two additional QtTest applications were introduced:

- SegmentWriterTests.
- DownloadManagerTests.

SegmentWriterTests verifies successful writes, invalid output paths, invalid blocks, incomplete writes, cancellation, preservation of existing files, writer reuse and empty files.

DownloadManagerTests verifies cancellation and immediate retry during metadata reception, download initialization, segment progress and segment completion for both IPv4 and IPv6.

Additional scenarios include missing files, invalid output paths and reconstruction failure followed by a successful retry.

### 8.2 Network Test Scripts

The following PowerShell test scripts were introduced:

- TestRequestTimeout.ps1
- TestConnectionLimit.ps1
- TestStalledTransfer.ps1
- TestClosingTimeout.ps1
- TestAbruptDisconnect.ps1

The existing TestDownloadFailure.ps1 script was extended with an insufficient disk space scenario.

### 8.3 Request Timeout Results

| Scenario | Measured timeout | Result |
|---|---:|---|
| IPv4 idle connection | 5.010 s | PASS |
| IPv6 idle connection | 5.008 s | PASS |
| IPv4 partial request | 5.009 s | PASS |
| IPv6 partial request | 5.004 s | PASS |

Average measured timeout: approximately 5.008 seconds.

### 8.4 Connection Limit Results

The server successfully maintained 64 active connections.

Additional IPv4 and IPv6 connections were rejected.

After an existing connection was released, a replacement connection was accepted.

Result: 6/6 PASS.

### 8.5 Transfer and Closing Timeout Results

| Test | Result |
|---|---|
| IPv4 stalled transfer | PASS |
| IPv6 stalled transfer | PASS |
| IPv4 closing timeout scenarios | 4/4 PASS |
| IPv6 closing timeout scenarios | 4/4 PASS |

All tested stalled connections were released successfully.

The server returned to zero active connections after the tests.

### 8.6 Abrupt Disconnection and Recovery

Abrupt disconnections were simulated during IPv4 and IPv6 segment transfers.

Both interrupted connections were detected and released.

Subsequent downloads were completed without restarting the server.

Test configuration:

- File size: 1 MiB.
- Parallel connections: 4.
- Global rate limit: 100 KiB/s.

| Parameter | IPv4 | IPv6 |
|---|---:|---:|
| Download duration | 10.569 s | 10.607 s |
| Average speed | 96.89 KiB/s | 96.54 KiB/s |
| SHA-256 verification | PASS | PASS |
| Remaining active connections | 0 | 0 |

### 8.7 Simulated Server Responses

| Scenario | IPv4 | IPv6 |
|---|---|---|
| Valid file information | PASS | PASS |
| Valid segment | PASS | PASS |
| Incomplete segment | PASS | PASS |
| Oversized segment | PASS | PASS |
| Invalid cipher data | PASS | PASS |
| Invalid protocol header | PASS | PASS |
| Unexpected message | PASS | PASS |
| Premature disconnection | PASS | PASS |

Total: 16/16 PASS.

### 8.8 Complete Download Failure Scenarios

| Scenario | Client exit code | Existing file preserved | Cleanup | Result |
|---|---:|---|---|---|
| Interrupted transfer | 3 | Yes | Successful | PASS |
| Incorrect SHA-256 | 3 | Yes | Successful | PASS |
| Insufficient disk space | 3 | Yes | Successful | PASS |

The insufficient disk space test simulated a file size of 1 EiB.

The client rejected the download before establishing any segment connections.

All three simulated server processes completed with exit code 0.

These complete download failure scenarios were executed using the IPv4 client.

### 8.9 Test Automation Correction

During the initial execution of complete download failure tests, the PowerShell test runner returned an unavailable mock server process exit code.

All application-level checks produced the expected results.

The test runner was corrected by retaining the process handle immediately after process creation and reading the exit code after process termination without refreshing the process object.

All three scenarios subsequently passed without modifying or rebuilding the C++ applications.

## 9. Final Regression Results

| Test group | Passed | Failed |
|---|---:|---:|
| CipherTests | 12 | 0 |
| ProtocolTests | 24 | 0 |
| FileManagerTests | 18 | 0 |
| SegmentPlannerTests | 16 | 0 |
| RateLimiterTests | 14 | 0 |
| GlobalRateLimiterTests | 12 | 0 |
| SegmentWriterTests | 12 | 0 |
| DownloadManagerTests | 13 | 0 |
| Network regression | 52 | 0 |
| Transfer timeout | 2 | 0 |
| Closing timeout | 8 | 0 |
| Abrupt disconnection and recovery | 4 | 0 |
| IPv4 simulated server responses | 8 | 0 |
| IPv6 simulated server responses | 8 | 0 |
| Complete download failure scenarios | 3 | 0 |
| **Total** | **206** | **0** |

The final regression count includes 16 QtTest initialization and cleanup entries.

Excluding these entries, 190 checks were successfully completed.

The final build completed without reported compiler errors or warnings.

## 10. Known Limitations

- Automatic resumption of interrupted downloads is not implemented.
- Disk space validation is an estimate and does not reserve storage.
- Actual disk exhaustion during writing was not independently simulated.
- Individual socket error handler branches were not independently exercised.
- File reconstruction and integrity verification are synchronous operations.
- Cancellation during synchronous reconstruction is not independently supported.
- A fixed closing timeout may terminate a connection with pending data if the peer is excessively slow.
- Extreme combinations of low global transfer rates and many simultaneous connections may interact with the client inactivity timeout and require additional testing.
- Temporary directory removal may fail because of external file system conditions.
- Concurrent transfer integrity tests do not independently prove that all tested transfer processes were simultaneously connected.

## 11. Conclusion

Phase F12 introduces additional reliability mechanisms for server resource management, connection lifecycle handling, client cancellation, recovery and file system protection.

All planned final regression checks passed.

The system demonstrated successful recovery after unexpected IPv4 and IPv6 disconnections, preservation of existing files after failed downloads and correct rejection of invalid or incomplete transfers.

Status: Completed.

Final regression result: 206/206 PASS.