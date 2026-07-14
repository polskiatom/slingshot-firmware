# Firmware silnika slingshot — Digilent Eclypse Z7

Aplikacja bare-metal (standalone) w C dla rdzenia ARM Cortex-A9 układu
Zynq-7020 na płycie Digilent Eclypse Z7. Realizuje logikę atrakcji opisaną
w `elektryka.md` (generowanym przez kreator):

- **Sekwencja 1**: powolne opuszczanie — para sąsiednich cewek trzyma
  pierścień 1 i schodzi krokowo w dół (zapłon co 400 ms, świecenie 800 ms;
  łącznie ~10,8 s),
- **Oczekiwanie**: dół osiągnięty, czekanie na przycisk START od obsługi,
- **Sekwencja 2**: wyrzut — fala krocząca od dołu do góry: pierwsze 1–2 cewki
  powoli (bez szarpnięcia), potem wykładnicze skracanie odstępów do <1 ms na
  ostatnich cewkach (maksymalny impet, łącznie ~0,83 s); bez hamowania na
  końcu — platforma odrywa się i leci siłą pędu,
- **E-STOP**: sprawdzany co ~0,1 ms (także wewnątrz kroków), gasi wszystkie
  bramki i przechodzi w stan STOP AWARYJNY (pierwszą linią obrony jest
  sprzętowy przekaźnik bezpieczeństwa — patrz elektryka.md),
- **Tryb diagnostyczny** (kluczyk): 1 s na każde przejście między cewkami
  w obu sekwencjach, do diagnozowania na miejscu przez przezroczystą rurę PMMA.

## Tabele czasowe i przewidywalność (dla nadzoru technicznego)

Momenty zapłonu i wygaszenia każdej cewki wynikają z tabel w `config.h`
(jednostka: mikrosekundy). Dla każdej cewki: `ZWLOKA` = czas od zapłonu
poprzedniej cewki do zapłonu tej, `SWIECENIE` = czas od jej zapłonu do
wygaszenia. Tabele zwłok (`SEKW1_ZWLOKA_US` / `SEKW1_SWIECENIE_US` oraz
`SEKW2_ZWLOKA_US`) są **generowane przez kreator PHP** (`public/slingshot`,
sekcja „Prędkości wyrzutu”) i pobierane w paczce ZIP.

> **`src/config.h` w repo to ATRAPA (tripwire)** — celowo przerywa kompilację
> (`#error`), żeby nie dało się zbudować firmware ze starą/domyślną
> konfiguracją rozjechaną z projektem fizycznym. Przed budowaniem trzeba
> **nadpisać** ją plikiem `config.h` z paczki ZIP kreatora (patrz „Aplikacja (Vitis)”).
> `config.h` nie edytuje się ręcznie — regeneruje w kreatorze.

Świecenie sekwencji 2 **nie ma jawnej tablicy** — firmware wylicza je ze
zwłok: `SWIECENIE[k] = ZWLOKA[k+1] × SEKW2_SWIECENIE_LICZNIK /
SEKW2_SWIECENIE_MIANOWNIK` (współczynnik 1,2), a ostatnia cewka świeci stałą
`SEKW2_SWIECENIE_OSTATNIA_US` i gaśnie bez hamowania. Wypełnia je
`sekwencje_wylicz_swiecenie()` (ta sama arytmetyka całkowita co w kreatorze,
więc czasy są bit w bit identyczne). Wartość ta jest liczona **przed**
odciskiem FNV, więc odcisk obejmuje faktyczne czasy świecenia.

- Przebieg jest **w 100% deterministyczny** — czujniki pozycji nie sterują
  zapłonami (kontrolują tylko poprawność po sekwencji); jedyne wejścia
  zmieniające przebieg to E-STOP i FAULT, które go **przerywają**.
- Na starcie firmware wypisuje na UART **odcisk kontrolny FNV-1a** wszystkich
  czterech tabel oraz łączne czasy sekwencji. Identyczny odcisk w wersji
  z prób bez pasażerów i w wersji eksploatacyjnej = identyczny przebieg.
- Uwaga na twardość czasów: pętla czasowa działa na PS (usleep + nadzór co
  100 µs, dokładność rzędu ±10 µs). Jeśli odbiór wymaga twardej gwarancji
  mikrosekundowej, generator sekwencji należy przenieść do PL (FPGA) —
  struktura kodu (tabele → planista zdarzeń) przenosi się wprost na licznik
  i pamięć ROM w PL.

## Struktura

| Plik | Rola |
|---|---|
| `src/config.h` | **ATRAPA (tripwire z `#error`)** w repo; przed budowaniem podmieniana na `config.h` z paczki ZIP kreatora (tabele czasowe sekwencji, liczba cewek, mapy bitów, flagi `TRYB_STOLOWY` / `PER_BRANCH_FAULT`, na końcu `#include "platform.h"`) |
| `src/platform.h` | adresy bazowe AXI GPIO (xparameters.h) — niezależne od kreatora, zależne od projektu Vivado |
| `src/cewki.c/h` | HAL: dostęp do AXI GPIO (bramki, czujniki, operator, LED), czekanie z nadzorem E-STOP |
| `src/sekwencje.c/h` | maszyna stanów + planista zdarzeń czasowych — cała logika atrakcji |
| `src/ws2812.c/h` | ring 32× WS2812 (moduł testowy stołowy) — kod aktywny **tylko** przy `TRYB_STOLOWY=1` |
| `src/main.c` | inicjalizacja, odcisk kontrolny tabel, pętla główna, log przez USB-UART |

## Dwa warianty kompilacji

| | Eksploatacyjna (`TRYB_STOLOWY=0`, domyślna) | Stołowa (`TRYB_STOLOWY=1`) |
|---|---|---|
| Przeznaczenie | maszyna | testy elektroniki bez silnika (testy-stolowe.md) |
| Ring LED WS2812 | kod nieobecny (wydmuszki) | aktywny: 28 diod cewek + 4 statusowe |
| Czasy sekwencji | dokładnie wg tabel | wydłużone ~1 ms na każde przełączenie (transmisja ramki) |
| Kontrola czujnika po sekw. 2 | aktywna | pominięta (brak silnika) |
| Baner UART | normalny | wielkie ostrzeżenie „NIE WGRYWAĆ NA MASZYNĘ" |

Wariant stołowy buduje się flagą kompilatora `-DTRYB_STOLOWY=1`
(bez edycji plików); wymaga też w projekcie sprzętowym włączenia **SPI0
przez EMIO** (MOSI → port `ws2812_do` → linia S0 Zmodu A) i pull-downów
na wejściach Pmod A — szczegóły w `constraints/eclypse-z7.xdc`
i `testy-stolowe.md`.
| `constraints/eclypse-z7.xdc` | ograniczenia pinów (część do uzupełnienia z pliku master Digilent) |

## Projekt sprzętowy (Vivado)

1. Zainstalować Vivado + Vitis (2022.1 lub nowsze) i pliki płyt Digilent
   (repozytorium `Digilent/vivado-boards`), wybrać płytę **Eclypse Z7**.
2. Utworzyć block design:
   - **ZYNQ7 Processing System** (konfiguracja automatyczna z board files),
   - 4 bloki **AXI GPIO** (all single-channel) o nazwach dokładnie:
     `axi_gpio_bramki` (28 wyjść), `axi_gpio_czujniki` (28 wejść),
     `axi_gpio_operator` (4 wejścia), `axi_gpio_ster` (**7 wyjść**:
     nastawa prądu, 3× LED, blokada buforów poda A na linii C2P,
     CDI ARM, CDI FIRE — dwie ostatnie na Pmod B, patrz elektryka.md §3.1),
   - połączyć przez AXI Interconnect z portem M_AXI_GP0, zegar FCLK_CLK0 100 MHz.
3. Porty zewnętrzne nazwać jak w `constraints/eclypse-z7.xdc`; piny Zmod/Pmod
   skopiować z oficjalnego
   [Eclypse-Z7-Master.xdc](https://github.com/Digilent/digilent-xdc).
4. Wygenerować bitstream i wyeksportować sprzęt (**Export Hardware → include
   bitstream**, plik XSA).

## Aplikacja (Vitis)

1. **Podmienić atrapę `src/config.h`** na `config.h` z paczki ZIP kreatora
   (public/slingshot → ustaw parametry → pobierz ZIP → skopiuj z niego
   `config.h` do `src/`, nadpisując atrapę). Bez tego kompilacja przerwie się
   `#error`-em — to celowe zabezpieczenie przed budowaniem z niezgodną
   konfiguracją. `platform.h` zostaje bez zmian.
2. Utworzyć platformę z pliku XSA (domena: standalone, procesor ps7_cortexa9_0).
3. Utworzyć aplikację C (pusty szablon) i dodać pliki z `src/`.
4. Adresy `XPAR_AXI_GPIO_*_BASEADDR` trafiają automatycznie z `xparameters.h`
   (stąd wymóg dokładnych nazw bloków GPIO w kroku 2 projektu sprzętowego).
5. Zbudować i wgrać przez JTAG albo przygotować `BOOT.BIN` na kartę microSD
   (FSBL + bitstream + aplikacja; boot z SD wg instrukcji Digilent).

## Log diagnostyczny

USB-UART (złącze PROG), 115200 8N1. Firmware wypisuje każdą zmianę stanu
maszyny, np.:

```
=== Silnik slingshot - firmware Eclypse Z7 ===
Cewek: 28
Odcisk tabel czasowych (FNV-1a): 0xB47296F4
Czas sekw.1 (opuszczanie): 10800 ms; czas sekw.2 (wyrzut): 820 ms
Tryb DIAG: 1000 ms miedzy cewkami, swiecenie 2000 ms
[stan] SPOCZYNEK
[stan] SEKWENCJA 1 (opuszczanie) [tryb DIAG]
```

(wartość odcisku zależy od zawartości tabel — powyższa jest przykładowa;
rzeczywistą należy odczytać z UART i wpisać do protokołu prób)

## Ważne uwagi integracyjne

- **SmartVIO/DNA**: PMCU płyty włącza zasilanie VIO portu Zmod dopiero po
  odczytaniu poprawnego rekordu SYZYGY DNA z podłączonego poda — płyta
  pośrednicząca (bramki/czujniki) musi zawierać EEPROM z rekordem DNA.
  Bez tego port pozostanie niezasilony. Podów nie podłączać przy włączonym
  zasilaniu.
- **Watchdog**: zalecane dodanie w PL prostego watchdoga gaszącego wyjścia
  bramek przy braku odświeżenia z PS (ochrona przed zawieszeniem procesora);
  szkic: licznik zerowany zapisem AXI, po przepełnieniu wymusza 0 na
  `bramki_tri_o`.
- Liczba cewek w `config.h` (`N_CEWEK`) pochodzi z liczby nacięć ustawionej
  w kreatorze PHP (domyślnie 28 = pełny port Zmod A; maksimum 28). Cały
  `config.h` jest generowany przez kreator — regeneruje się go po każdej
  zmianie parametrów, nie edytuje ręcznie.
- **Strefa boostu (bank CDI)**: 2 najwyższe cewki (indeksy `N_CEWEK-2`,
  `N_CEWEK-1`) są dobijane kopnięciem z banku CDI podczas wyrzutu — firmware
  steruje liniami `WY_CDI_ARM`/`WY_CDI_FIRE` (Pmod B). Gałąź tych cewek musi
  zachować normalne sterowanie 540 V (uczestniczy też w opuszczaniu), więc
  jest to półmostek 1700 V + sprzęg CDI, nie sam tyrystor (patrz elektryka.md).
- **Pre-bias / ŁAPANIE**: w sekwencji 1 pierścień trzyma para sąsiednich cewek;
  przy `PER_BRANCH_FAULT=1` (osobna linia FAULT na gałąź — rozbudowa sprzętu)
  awaria pojedynczej gałęzi przechodzi w stan **ŁAPANIE** (zdrowe cewki trzymają)
  zamiast globalnego STOP. Domyślnie (`=0`) każdy FAULT gasi wszystko — obecny,
  bezpieczny backstop (przekaźnik + hamulce mechaniczne).
