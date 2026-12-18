# Aplikativni protokol

**Verzija:** 1.0

## 1. Format poruke

Komunikacija se odvija preko TCP protokola.

Svaka aplikativna poruka sastoji se od zaglavlja veličine 5 B i payload-a promenljive dužine.

| Polje | Veličina | Opis |
|---|---:|---|
| TYPE | 1 B | Tip poruke |
| LENGTH | 4 B | Dužina payload-a |
| PAYLOAD | 0–4096 B | Sadržaj poruke |

Višebajtne numeričke vrednosti prenose se u Big Endian formatu.

Prijemnik akumulira primljene bajtove dok ne dobije kompletnu poruku. Jedan TCP prijem može sadržati deo poruke ili više kompletnih poruka.

## 2. Tipovi poruka

| Kod | Naziv | Smer | Payload |
|---|---|---|---|
| 0x01 | FILE_INFO_REQ | C → S | Enkriptovani FILE_ID |
| 0x02 | FILE_INFO_RESP | S → C | FILE_SIZE (8 B), SHA-256 (32 B) |
| 0x03 | SEGMENT_REQ | C → S | OFFSET (8 B), LENGTH (8 B), enkriptovani FILE_ID |
| 0x04 | SEGMENT_DATA | S → C | Enkriptovani sadržaj segmenta |
| 0x05 | SEGMENT_END | S → C | Bez payload-a |
| 0x06 | ERROR | C ↔ S | Kod greške (1 B) |

FILE_ID predstavlja identifikator datoteke sastavljen isključivo od slova A–Z i a–z, dužine od 1 do 64 karaktera.

Server povezuje identifikator sa odgovarajućom datotekom u serverskom direktorijumu. Na primer, TestFile odgovara datoteci TestFile.txt.

OFFSET predstavlja početnu poziciju segmenta, računajući od nule.

LENGTH u poruci SEGMENT_REQ predstavlja broj zahtevanih bajtova.

## 3. Homofona enkripcija

Klijent enkriptuje FILE_ID pre slanja zahteva.

Server dekriptuje FILE_ID, pronalazi datoteku i obrađuje zahtev.

Server enkriptuje sadržaj datoteke pre slanja SEGMENT_DATA poruka.

Klijent dekriptuje primljene podatke pre upisa na disk.

Binarna zaglavlja, numerička kontrolna polja i SHA-256 vrednost ne enkriptuju se homofonom šifrom.

## 4. Tok komunikacije

1. Klijent uspostavlja TCP vezu i šalje FILE_INFO_REQ.
2. Server vraća FILE_INFO_RESP i zatvara vezu.
3. Klijent deli datoteku na segmente.
4. Klijent uspostavlja paralelne TCP veze.
5. Preko svake veze šalje jedan SEGMENT_REQ.
6. Server šalje jednu ili više SEGMENT_DATA poruka.
7. Server šalje SEGMENT_END i zatvara vezu.
8. Klijent proverava dužinu svakog segmenta.
9. Klijent proverava SHA-256 rekonstruisane datoteke.

Svaka TCP veza obrađuje jedan zahtev.

## 5. Kodovi grešaka

| Kod | Opis |
|---|---|
| 0x01 | Datoteka ne postoji |
| 0x02 | Neispravna pozicija ili dužina |
| 0x03 | Neispravna poruka |
| 0x04 | Greška enkripcije ili dekripcije |
| 0x05 | Greška pri radu sa datotekom |
| 0x06 | Interna greška |

Nakon slanja ERROR poruke veza se zatvara.

Neočekivani prekid veze pre završetka odgovora smatra se neuspešnim prenosom.

## 6. Validacija

- Tip poruke mora biti poznat.
- Payload ne sme biti veći od 4096 B.
- Dužina payload-a mora odgovarati tipu poruke.
- Identifikator datoteke mora biti validan.
- Dužina zahtevanog segmenta mora biti veća od nule.
- Offset mora biti manji od veličine datoteke.
- Dužina segmenta ne sme biti veća od razlike veličine
---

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

Each TCP connection will use an independent MessageParser instance.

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

The network layer will be responsible for closing invalid connections, limiting socket read sizes and detecting incomplete messages upon disconnection.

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

The application protocol and TCP stream parser passed all implemented unit tests.

Actual TCP communication, simultaneous client connections, encrypted file transfer, connection termination and socket buffer management will be verified during subsequent implementation and integration phases.

F5 implementation and unit testing: PASS.