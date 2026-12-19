# Homofona enkripcija i dekripcija

## 1. Osnovni princip

Homofona šifra predstavlja supstitucionu šifru kod koje se jedan karakter originalne poruke može predstaviti pomoću više različitih kodnih oznaka.

Implementacija podržava:

- 26 velikih slova engleskog alfabeta.
- 26 malih slova engleskog alfabeta.
- Tri kodne oznake za svako slovo.
- Ukupno 156 jedinstvenih kodnih oznaka.
- Nasumičan izbor kodne oznake prilikom enkripcije.
- Jednoznačnu dekripciju.

Svaka kodna oznaka zauzima jedan bajt, tako da enkripcija ne povećava veličinu sadržaja.

## 2. Tabela kodnih oznaka

Kodna oznaka određuje se formulom:

C = i + 1 + 52 * k

i predstavlja indeks slova od 0 do 51.

k predstavlja nasumično izabranu vrednost iz skupa {0, 1, 2}.

Sve kodne oznake prikazane su u decimalnom formatu.

| Slovo | Kod 1 | Kod 2 | Kod 3 |
|---|---:|---:|---:|
| A | 1 | 53 | 105 |
| B | 2 | 54 | 106 |
| C | 3 | 55 | 107 |
| D | 4 | 56 | 108 |
| E | 5 | 57 | 109 |
| F | 6 | 58 | 110 |
| G | 7 | 59 | 111 |
| H | 8 | 60 | 112 |
| I | 9 | 61 | 113 |
| J | 10 | 62 | 114 |
| K | 11 | 63 | 115 |
| L | 12 | 64 | 116 |
| M | 13 | 65 | 117 |
| N | 14 | 66 | 118 |
| O | 15 | 67 | 119 |
| P | 16 | 68 | 120 |
| Q | 17 | 69 | 121 |
| R | 18 | 70 | 122 |
| S | 19 | 71 | 123 |
| T | 20 | 72 | 124 |
| U | 21 | 73 | 125 |
| V | 22 | 74 | 126 |
| W | 23 | 75 | 127 |
| X | 24 | 76 | 128 |
| Y | 25 | 77 | 129 |
| Z | 26 | 78 | 130 |
| a | 27 | 79 | 131 |
| b | 28 | 80 | 132 |
| c | 29 | 81 | 133 |
| d | 30 | 82 | 134 |
| e | 31 | 83 | 135 |
| f | 32 | 84 | 136 |
| g | 33 | 85 | 137 |
| h | 34 | 86 | 138 |
| i | 35 | 87 | 139 |
| j | 36 | 88 | 140 |
| k | 37 | 89 | 141 |
| l | 38 | 90 | 142 |
| m | 39 | 91 | 143 |
| n | 40 | 92 | 144 |
| o | 41 | 93 | 145 |
| p | 42 | 94 | 146 |
| q | 43 | 95 | 147 |
| r | 44 | 96 | 148 |
| s | 45 | 97 | 149 |
| t | 46 | 98 | 150 |
| u | 47 | 99 | 151 |
| v | 48 | 100 | 152 |
| w | 49 | 101 | 153 |
| x | 50 | 102 | 154 |
| y | 51 | 103 | 155 |
| z | 52 | 104 | 156 |

## 3. Enkripcija

Za svaki karakter originalne poruke:

1. Proverava se da li pripada dozvoljenom alfabetu.
2. Određuje se indeks karaktera.
3. Pomoću QRandomGenerator bira se jedna od tri kodne oznake.
4. Kodna oznaka upisuje se u izlazni QByteArray.

## 4. Dekripcija

Za svaki primljeni bajt:

1. Bajt se interpretira kao unsigned char.
2. Proverava se da li pripada opsegu od 1 do 156.
3. Indeks originalnog karaktera određuje se formulom:

i = (C - 1) % 52

4. Originalni karakter upisuje se u izlazni QByteArray.

U slučaju nevalidnog ulaza operacija vraća false, a izlazni sadržaj se briše.

## 5. Primer

Originalna poruka: AAA

Jedan mogući enkriptovani sadržaj: 1, 53, 105

Dekriptovana poruka: AAA

Veličina originalnog i enkriptovanog sadržaja iznosi 3 B.

## 6. Integracija

Klasa HomophonicCipher implementirana je u zajedničkom Common modulu.

Javne metode:

- encrypt()
- decrypt()
- isValidPlaintext()

Istu implementaciju koriste IPv4Client, IPv6Client i Server.

Vremenska složenost enkripcije i dekripcije je O(n), gde je n broj ulaznih bajtova.

## 7. Rezultati testiranja

Datum: 18.12.2026.

Okruženje: Qt 5.12.11, MinGW GCC 7.3.0, 32-bit, Release.

| Test | Rezultat |
|---|---|
| testRoundTrip | PASS |
| testAllLetters | PASS |
| testAllCodes | PASS |
| testRandomSelection | PASS |
| testSizePreservation | PASS |
| testInvalidPlaintext | PASS |
| testInvalidCiphertext | PASS |
| testEmptyInput | PASS |
| testLargeInput | PASS |
| testPlaintextValidation | PASS |

Ukupan rezultat Qt Test framework-a:

- 12 passed
- 0 failed
- 0 skipped
- 0 blacklisted
- Vreme izvršavanja: 39 ms

Ukupan broj uključuje initTestCase i cleanupTestCase.

## 8. Ograničenja i bezbednosni aspekti

Ulazni tekst može sadržati isključivo velika i mala slova engleskog alfabeta (A–Z i a–z). Razmaci, cifre, interpunkcijski znakovi i proizvoljni binarni podaci nisu podržani.

Homofona šifra predstavlja edukativnu implementaciju izrađenu radi ispunjavanja zahteva projektnog zadatka. Ona ne pruža savremeni nivo kriptografske bezbednosti i ne treba je smatrati zamenom za standardne algoritme za šifrovanje.

Enkriptovani sadržaj prenosi se putem TCP aplikativnog protokola. Klijent obavlja enkripciju pre slanja podataka, dok server dekriptuje primljeni sadržaj.

Prenos enkriptovanih segmenata i komunikacija između klijenta i servera implementirani su i testirani u narednim fazama projekta F8–F13.