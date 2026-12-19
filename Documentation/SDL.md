# SDL - Dijagrami stanja

## 1. Download Manager

```mermaid
stateDiagram-v2
    [*] --> IDLE
    IDLE --> WAIT_FILE_INFO: Start download / FILE_INFO_REQ
    WAIT_FILE_INFO --> DOWNLOADING: FILE_INFO_RESP / Create segments
    WAIT_FILE_INFO --> VERIFYING: Empty file
    WAIT_FILE_INFO --> FAILED: ERROR or timeout
    DOWNLOADING --> DOWNLOADING: Segment completed
    DOWNLOADING --> VERIFYING: All segments completed
    DOWNLOADING --> FAILED: Segment error or cancel
    VERIFYING --> COMPLETED: SHA256 valid
    VERIFYING --> FAILED: SHA256 invalid
    COMPLETED --> IDLE
    FAILED --> IDLE
```

## 2. Segment Worker

```mermaid
stateDiagram-v2
    [*] --> CONNECTING
    CONNECTING --> RECEIVING: Connected / SEGMENT_REQ
    CONNECTING --> FAILED: Connection error
    RECEIVING --> RECEIVING: SEGMENT_DATA / Decrypt and write
    RECEIVING --> VALIDATING: SEGMENT_END
    RECEIVING --> FAILED: ERROR or disconnect or timeout
    VALIDATING --> COMPLETED: Length valid
    VALIDATING --> FAILED: Length invalid
    COMPLETED --> [*]
    FAILED --> [*]
```

## 3. Server - Connection Manager

```mermaid
stateDiagram-v2
    [*] --> LISTENING
    LISTENING --> LISTENING: New connection / Create handler
    LISTENING --> STOPPED: Stop server
    STOPPED --> LISTENING: Start server
    STOPPED --> [*]
```

## 4. Server - Client Handler

```mermaid
stateDiagram-v2
    [*] --> WAIT_REQUEST
    WAIT_REQUEST --> VALIDATING: Request received
    WAIT_REQUEST --> FAILED: Timeout or invalid message
    VALIDATING --> SEND_INFO: Valid FILE_INFO_REQ
    VALIDATING --> SENDING_DATA: Valid SEGMENT_REQ
    VALIDATING --> FAILED: Invalid request
    SEND_INFO --> CLOSING: FILE_INFO_RESP
    SENDING_DATA --> SENDING_DATA: Read encrypt and send block
    SENDING_DATA --> CLOSING: SEGMENT_END
    SENDING_DATA --> FAILED: Transfer error
    FAILED --> CLOSING: Send ERROR if connected
    CLOSING --> [*]
```

## Napomena

Svaki Client Handler nezavisno obrađuje jednu TCP konekciju i jedan zahtev.

Rate Limiter kontroliše brzinu slanja podataka. U režimu Global koristi zajednički Token Bucket i FIFO raspoređivanje zahteva, dok režim Per-Connection primenjuje ograničenje na pojedinačne konekcije.

Prikazani dijagrami predstavljaju logičke modele stanja glavnih komponenti klijenta i servera. Ne prikazuju sve interne operacije, vremenska ograničenja i mehanizme oporavka.

Dijagrami dokumentuju implementirano ponašanje sistema nakon završenih faza razvoja.