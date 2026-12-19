# Application Protocol

**Version:** 1.0

## 1. Message Format

Communication takes place over TCP.

Each application message consists of a 5-byte header followed by a variable-length payload.

| Field | Size | Description |
|---|---:|---|
| TYPE | 1 B | Message type |
| LENGTH | 4 B | Payload length |
| PAYLOAD | 0–4096 B | Message content |

Multi-byte numeric values are transmitted in Big Endian byte order.

The receiver accumulates incoming bytes until a complete message is available. A single TCP read may contain a partial message or multiple complete messages.

## 2. Message Types

| Code | Name | Direction | Payload |
|---|---|---|---|
| 0x01 | FILE_INFO_REQ | C → S | Encrypted FILE_ID |
| 0x02 | FILE_INFO_RESP | S → C | FILE_SIZE (8 B), SHA-256 (32 B) |
| 0x03 | SEGMENT_REQ | C → S | OFFSET (8 B), LENGTH (8 B), encrypted FILE_ID |
| 0x04 | SEGMENT_DATA | S → C | Encrypted segment content |
| 0x05 | SEGMENT_END | S → C | Empty |
| 0x06 | ERROR | C ↔ S | Error code (1 B) |

FILE_ID is a file identifier containing only uppercase and lowercase English letters (A–Z and a–z), with a length of 1 to 64 characters.

The server maps the identifier to the corresponding file in its configured root directory. For example, `TestFile` identifies `TestFile.txt`.

OFFSET specifies the starting position of a segment, beginning at zero.

LENGTH in a SEGMENT_REQ message specifies the number of requested bytes.

## 3. Homophonic Encryption

The client encrypts FILE_ID before sending a request.

The server decrypts FILE_ID, resolves the corresponding file and processes the request.

The server encrypts file content before transmitting SEGMENT_DATA messages.

The client decrypts received data before writing it to disk.

Binary headers, numeric control fields and SHA-256 values are not encrypted using the homophonic cipher.

## 4. Communication Sequence

1. The client establishes a TCP connection and sends FILE_INFO_REQ.
2. The server returns FILE_INFO_RESP and closes the connection.
3. The client divides the file into segments.
4. The client establishes parallel TCP connections.
5. Each connection sends one SEGMENT_REQ.
6. The server sends one or more SEGMENT_DATA messages.
7. The server sends SEGMENT_END and closes the connection.
8. The client validates the length of each received segment.
9. The client verifies the SHA-256 hash of the reconstructed file.

Each TCP connection processes one request.

## 5. Error Codes

| Code | Description |
|---|---|
| 0x01 | File not found |
| 0x02 | Invalid offset or length |
| 0x03 | Invalid message |
| 0x04 | Encryption or decryption error |
| 0x05 | File operation error |
| 0x06 | Internal error |

After sending an ERROR message, the connection is closed.

An unexpected connection termination before completion of the response is treated as a failed transfer.

## 6. Validation

- The message type must be recognized.
- The payload must not exceed 4096 bytes.
- The payload length must match the requirements of the message type.
- The file identifier must be valid.
- The requested segment length must be greater than zero.
- The offset must be within the file boundaries.
- The requested segment length must not exceed the remaining file size (`fileSize - offset`).
- Segment boundary validation must prevent integer overflow.

## Implementation and testing (F5)

### Implemented modules

| File | Responsibility |
|---|---|
| Common/protocol.h | Message types, data structures and public interface |
| Common/protocol.cpp | Message creation, serialization, deserialization and validation |
| Common/messageparser.h | TCP stream parser interface |
| Common/messageparser.cpp | Message reconstruction and buffering |
| Tests/ProtocolTests.pro | Qt Test project configuration |
| Tests/tst_protocol.cpp | Automated protocol and parser tests |

### Implementation details

- All six application message types are implemented.
- The application header occupies 5 bytes.
- The maximum payload size is 4096 bytes.
- The maximum application message size is 4101 bytes.
- Multi-byte numerical fields use Big Endian byte order.
- File size, segment offset and segment length use unsigned 64-bit integers.
- Segment boundary validation prevents integer overflow.
- File identifiers and file content are encrypted using the shared HomophonicCipher module.
- Binary control fields and SHA-256 hashes are transmitted without homophonic encryption.

### TCP stream parser

Each TCP connection uses an independent MessageParser instance.

The parser supports:

- Complete messages.
- Fragmented headers.
- Fragmented payloads.
- Multiple messages received together.
- Complete messages followed by incomplete messages.
- Byte-by-byte reception.
- Invalid header detection.
- Persistent error state and explicit reset.

Incomplete messages are retained in the internal buffer until additional bytes arrive.

Consumed bytes are removed after processing the received block.

If an invalid header is detected, the parser clears its buffer, discards messages extracted during the current feed call and enters an error state.

The network layer is responsible for closing invalid connections, limiting socket read sizes and detecting incomplete messages upon disconnection.

### Automated test results

Date: 18.12.2026.

Environment: Qt 5.12.11, MinGW GCC 7.3.0, 32-bit, Release.

| Test | Result |
|---|---|
| testFileInfoRequest | PASS |
| testFileInfoResponse | PASS |
| testSegmentRequest | PASS |
| testSegmentData | PASS |
| testSegmentEnd | PASS |
| testErrorMessage | PASS |
| testBigEndian | PASS |
| testPayloadLengths | PASS |
| testInvalidHeaders | PASS |
| testInvalidFileId | PASS |
| testInvalidCiphertext | PASS |
| testInvalidPayloads | PASS |
| testSegmentBounds | PASS |
| testCompleteMessage | PASS |
| testFragmentedHeader | PASS |
| testFragmentedPayload | PASS |
| testCombinedMessages | PASS |
| testPartialNextMessage | PASS |
| testByteByByte | PASS |
| testParserError | PASS |
| testParserReset | PASS |
| testValidThenInvalid | PASS |

### Test summary

| Test suite | Passed | Failed | Skipped | Execution time |
|---|---:|---:|---:|---:|
| ProtocolTests | 24 | 0 | 0 | 17 ms |
| CipherTests | 12 | 0 | 0 | 37 ms |
| Total | 36 | 0 | 0 | 54 ms |

The total includes 32 functional tests and four Qt Test initialization and cleanup checks.

All three applications and both test projects were successfully built.

### Conclusion

The application protocol and TCP stream parser passed all
implemented F5 unit tests.

Subsequent development phases implemented actual TCP
communication, simultaneous client connections, encrypted
file segment transfers, socket buffer management and
connection termination handling.

The protocol specification remains the basis for all
subsequent client-server communication.

F5 implementation and unit testing: PASS.