# MSC - Dijagrami komunikacije

## 1. Dobavljanje informacija o datoteci

```mermaid
sequenceDiagram
    participant C as Client
    participant S as Server

    C->>S: TCP connection
    Note over C: Encrypt FILE_ID
    C->>S: FILE_INFO_REQ
    Note over S: Decrypt FILE_ID
    Note over S: Get file size and SHA256
    S->>C: FILE_INFO_RESP
    Note over C,S: Close TCP connection
```

## 2. Paralelno preuzimanje datoteke

```mermaid
sequenceDiagram
    participant M as Download Manager
    participant C1 as Segment Worker 1
    participant C2 as Segment Worker 2
    participant S1 as Client Handler 1
    participant S2 as Client Handler 2

    Note over M: Split file into segments

    par Segment 1
        M->>C1: Start segment 1
        C1->>S1: TCP connection
        C1->>S1: SEGMENT_REQ
        Note over S1: Decrypt and validate request
        loop Until segment completed
            Note over S1: Read, encrypt and rate limit
            S1->>C1: SEGMENT_DATA
            Note over C1: Decrypt and write
        end
        S1->>C1: SEGMENT_END
        Note over C1,S1: Close connection
        C1->>M: Segment completed
    and Segment 2
        M->>C2: Start segment 2
        C2->>S2: TCP connection
        C2->>S2: SEGMENT_REQ
        Note over S2: Decrypt and validate request
        loop Until segment completed
            Note over S2: Read, encrypt and rate limit
            S2->>C2: SEGMENT_DATA
            Note over C2: Decrypt and write
        end
        S2->>C2: SEGMENT_END
        Note over C2,S2: Close connection
        C2->>M: Segment completed
    end

    Note over M: Verify reconstructed file SHA256
```

## 3. Obrada neispravnog zahteva

```mermaid
sequenceDiagram
    participant C as Client
    participant S as Server

    C->>S: TCP connection
    C->>S: SEGMENT_REQ
    Note over S: Invalid offset or length
    S->>C: ERROR (0x02)
    Note over C,S: Close connection
    Note over C: Mark download as failed
```

## Napomena

Isti aplikativni protokol koristi se za IPv4 i IPv6 komunikaciju.

Svaki paralelni segment prenosi se preko zasebne TCP konekcije. Broj paralelnih konekcija određuje klijent i može biti od 1 do 16.

Prikazani dijagram paralelnog preuzimanja predstavlja pojednostavljen primer sa dve konekcije. U stvarnoj implementaciji broj segmenata i njihov redosled završetka zavise od veličine datoteke i izabranog broja konekcija.

Enkripcija se primenjuje na podržani sadržaj aplikativnih poruka pre slanja, dok se dekripcija obavlja na prijemnoj strani. Zaglavlja, numerička kontrolna polja i SHA-256 vrednosti ne enkriptuju se homofonom šifrom.

Dijagrami prikazuju logički tok komunikacije, a ne sve interne operacije, vremenska ograničenja i mehanizme oporavka.