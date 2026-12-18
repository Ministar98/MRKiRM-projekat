# Fast Downloader – Tehnička specifikacija

**Verzija:** 1.0

## 1. Opis projekta

Realizovati sistem za ubrzano preuzimanje datoteka korišćenjem više paralelnih TCP veza, sa podrškom za IPv4 i IPv6 komunikaciju i homofonu enkripciju i dekripciju podataka.

Sistem se sastoji od tri aplikacije:

- IPv4 klijent
- IPv6 klijent
- Dual-stack TCP server

Server istovremeno opslužuje više klijenata i omogućava preuzimanje segmenata datoteke od zadate pozicije, u zadatoj dužini.

## 2. Funkcionalni zahtevi

| ID | Zahtev |
|---|---|
| FR-01 | Uspostavljanje TCP veze preko IPv4 protokola. |
| FR-02 | Uspostavljanje TCP veze preko IPv6 protokola. |
| FR-03 | Istovremeno prihvatanje IPv4 i IPv6 konekcija. |
| FR-04 | Istovremeno opsluživanje više klijenata. |
| FR-05 | Dobavljanje informacija o veličini datoteke. |
| FR-06 | Preuzimanje segmenta zadate pozicije i dužine. |
| FR-07 | Preuzimanje datoteke preko više paralelnih TCP veza. |
| FR-08 | Rekonstrukcija originalne datoteke. |
| FR-09 | Homofona enkripcija i dekripcija u oba smera komunikacije. |
| FR-10 | Simulacija ograničenja brzine prenosa na serveru. |
| FR-11 | Merenje vremena i brzine preuzimanja. |
| FR-12 | Prikaz napretka preuzimanja. |
| FR-13 | Obrada neispravnih zahteva i prekida veze. |

## 3. Nefunkcionalni zahtevi

- Preuzeta datoteka mora biti identična originalnoj.
- Enkripcija ne povećava veličinu sadržaja datoteke.
- Grafički interfejs ne sme biti blokiran tokom prenosa.
- Datoteke se obrađuju blokovski, bez učitavanja celokupnog sadržaja u memoriju.
- Zajedničke komponente koriste sve tri aplikacije.
- Sistem mora biti kompatibilan sa C++11 i Qt 5.12.11.

## 4. Arhitektura sistema

### 4.1. Klijentske aplikacije

IPv4 i IPv6 klijenti imaju zajedničku funkcionalnost, a razlikuju se prema verziji IP protokola koju koriste.

Osnovne komponente:

- GUI – unos parametara i prikaz napretka.
- Download Manager – raspodela datoteke na segmente i koordinacija preuzimanja.
- Segment Worker – preuzimanje pojedinačnog segmenta preko jedne TCP veze.

### 4.2. Serverska aplikacija

Dual-stack TCP server prihvata IPv4 i IPv6 konekcije i istovremeno obrađuje zahteve više klijenata.

Osnovne komponente:

- Connection Manager – prihvatanje konekcija.
- Client Handler – obrada zahteva pojedinačne veze.
- File Manager – validacija zahteva i čitanje segmenata.
- Rate Limiter – ograničavanje brzine prenosa.

Prednost ima realizacija sa jednim dual-stack listening soketom. Ukoliko razvojno okruženje ne podržava takav način rada, koristiće se dva listening soketa unutar iste aplikacije.

### 4.3. Zajedničke komponente

- Homophonic Cipher – enkripcija i dekripcija.
- Application Protocol – formiranje, serijalizacija i parsiranje poruka.

## 5. Princip preuzimanja datoteke

1. Klijent uspostavlja TCP vezu sa serverom.
2. Klijent dobavlja veličinu zahtevane datoteke.
3. Datoteka se deli na segmente prema broju izabranih veza.
4. Klijent uspostavlja paralelne TCP veze.
5. Preko svake veze zahteva se jedan segment.
6. Server čita i enkriptuje zahtevane podatke.
7. Klijent prima i dekriptuje podatke.
8. Segmenti se upisuju na odgovarajuće pozicije izlazne datoteke.
9. Proverava se integritet rekonstruisane datoteke.
10. Prikazuju se rezultati preuzimanja.

Segmenti ne smeju da se preklapaju niti da ostavljaju praznine.

## 6. Homofona enkripcija

Originalni sadržaj datoteke sastoji se isključivo od velikih i malih slova engleskog alfabeta.

Za svako od 52 slova definišu se tri jedinstvene kodne oznake, odnosno ukupno 156 oznaka.

Svaka kodna oznaka zauzima jedan bajt. Prilikom enkripcije nasumično se bira jedna od tri odgovarajuće oznake. Dekripcijom se jednoznačno određuje originalno slovo.

Enkripcija se primenjuje na tekstualni sadržaj poruka u oba smera komunikacije. Binarna kontrolna polja protokola zasebno se serijalizuju.

Homofona šifra koristi se u edukativne svrhe.

## 7. Tehnički parametri

| Parametar | Vrednost |
|---|---|
| Transportni protokol | TCP |
| IPv4 testna adresa | 127.0.0.1 |
| IPv6 testna adresa | ::1 |
| Serverski port | 27015 |
| Broj paralelnih veza | 1–16 |
| Veličina bloka podataka | 4096 B |
| Pozicija i dužina segmenta | 64-bitne vrednosti |
| Podržani karakteri datoteke | A–Z, a–z |
| Kodnih oznaka po slovu | 3 |
| Ukupan broj kodnih oznaka | 156 |
| Veličina kodne oznake | 1 B |
| Podrazumevano ograničenje | 100 KiB/s |
| Provera integriteta | SHA-256 |

Parametri se mogu prilagoditi tokom implementacije.

## 8. Ograničavanje brzine i analiza performansi

Server podržava tri režima rada:

- Bez veštačkog ograničenja brzine.
- Ograničenje brzine po pojedinačnoj TCP vezi.
- Globalno ograničenje brzine za sve TCP veze.

Testiranje se vrši korišćenjem 1, 2, 4, 8 i 16 paralelnih veza, sa datotekama veličine 1, 5 i 10 MiB.

Svako merenje ponavlja se najmanje tri puta.

Mere se:

- Vreme preuzimanja.
- Prosečna brzina preuzimanja.
- Faktor ubrzanja u odnosu na jednu TCP vezu.
- Integritet preuzete datoteke.

Rezultati se tabelarno i grafički prikazuju u konačnoj dokumentaciji.

## 9. Razvojno okruženje

- Operativni sistem: Windows 10
- Programski jezik: C++11
- Framework: Qt 5.12.11
- Razvojno okruženje: Qt Creator 4.15.0
- Kompajler: MinGW 7.3.0, 32-bit
- Build sistem: QMake
- Kontrola verzija: Git i GitHub

## 10. Kriterijumi prihvatanja

- Uspešna IPv4 i IPv6 komunikacija.
- Istovremeno opsluživanje više klijenata.
- Ispravna homofona enkripcija i dekripcija u oba smera.
- Uspešan prenos pojedinačnih segmenata.
- Uspešno paralelno preuzimanje kompletne datoteke.
- Identičnost originalne i rekonstruisane datoteke.
- Ispravno ograničavanje brzine prenosa.
- Obrada neispravnih zahteva i prekida konekcije.
- Grafički prikaz stvarno izmerenih performansi.

## 11. Metodologija razvoja

Projekat se realizuje fazno. Nakon svake uspešno završene faze vrši se provera rezultata, Git commit i push na GitHub.

Tehnička specifikacija dopunjava se prema potrebama implementacije. Aplikativni protokol, SDL i MSC dijagrami definišu se u narednoj fazi razvoja.