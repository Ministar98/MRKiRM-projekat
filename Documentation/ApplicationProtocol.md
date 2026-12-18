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