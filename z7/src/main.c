/*
 * main.c - punkt wejścia firmware silnika slingshot.
 *
 * Platforma: Digilent Eclypse Z7 (Zynq-7020), aplikacja bare-metal na ARM.
 * Budowanie: patrz firmware/README.md.
 *
 * Architektura:
 *   main()      - inicjalizacja + pętla główna + log przez UART
 *   sekwencje.c - maszyna stanów + planista tabel czasowych (cała logika)
 *   cewki.c     - dostęp do sprzętu (AXI GPIO -> Zmod/Pmod)
 *   config.h    - wszystkie nastawy, w tym TABELE CZASOWE sekwencji
 *
 * Na starcie firmware wypisuje ODCISK KONTROLNY (FNV-1a) tabel czasowych
 * oraz łączne czasy obu sekwencji. Nadzór techniczny porównuje ten odcisk
 * z odciskiem z prób odbiorczych bez pasażerów - identyczny odcisk =
 * identyczny, w 100% powtarzalny przebieg zapłonów cewek.
 */

#include <stdio.h>
#include "config.h"
#include "cewki.h"
#include "sekwencje.h"
#include "ws2812.h"    /* ring LED - aktywny tylko przy TRYB_STOLOWY */

/* Nazwy stanów do logu diagnostycznego (USB-UART, 115200 8N1). */
static const char *nazwa_stanu[] = {
    "SPOCZYNEK",
    "SEKWENCJA 1 (opuszczanie)",
    "OCZEKIWANIE na START",
    "SEKWENCJA 2 (wyrzut)",
    "STOP AWARYJNY",
    "LAPANIE (awaria 1 galezi - trzymanie)",
};

/* Odcisk FNV-1a (32-bit) tablicy czasów - deterministyczny skrót do
 * porównywania wersji tabel między firmware a protokołem prób. */
static uint32_t fnv1a(uint32_t skrot, const uint32_t *dane, unsigned n)
{
    for (unsigned i = 0; i < n; i++) {
        for (unsigned b = 0; b < 4; b++) {
            skrot ^= (dane[i] >> (8 * b)) & 0xFFu;
            skrot *= 16777619u;
        }
    }
    return skrot;
}

/* Suma zwłok = łączny czas sekwencji od pierwszego zapłonu [µs]. */
static uint64_t suma_us(const uint32_t *dane, unsigned n)
{
    uint64_t s = 0;
    for (unsigned i = 0; i < n; i++) s += dane[i];
    return s;
}

int main(void)
{
    printf("\r\n=== Silnik slingshot - firmware Eclypse Z7 ===\r\n");
#if TRYB_STOLOWY
    printf("!!! ================================================= !!!\r\n");
    printf("!!!  KOMPILACJA STOLOWA (TRYB_STOLOWY=1)              !!!\r\n");
    printf("!!!  - ring LED aktywny, czasy wydluzone ~1 ms/krok   !!!\r\n");
    printf("!!!  - kontrola czujnika po sekw.2 POMINIETA          !!!\r\n");
    printf("!!!  NIE WGRYWAC NA MASZYNE - tylko testy na stole    !!!\r\n");
    printf("!!! ================================================= !!!\r\n");
#endif
    printf("Cewek: %d\r\n", N_CEWEK);

    /* Świecenie SEKW2 jest WYLICZANE ze zwłok (config.h nie ma jego jawnej
     * tablicy) - wypełniamy je PRZED odciskiem, żeby FNV objął faktyczne
     * czasy świecenia (tak jak w wersji z jawną tablicą). */
    sekwencje_wylicz_swiecenie();

    /* odcisk kontrolny wszystkich czterech tabel czasowych */
    uint32_t skrot = 2166136261u;               /* FNV offset basis */
    skrot = fnv1a(skrot, sekw1_zwloka_us,    N_CEWEK);
    skrot = fnv1a(skrot, sekw1_swiecenie_us, N_CEWEK);
    skrot = fnv1a(skrot, sekw2_zwloka_us,    N_CEWEK);
    skrot = fnv1a(skrot, sekw2_swiecenie_us, N_CEWEK);
    printf("Odcisk tabel czasowych (FNV-1a): 0x%08X\r\n", (unsigned)skrot);

    printf("Czas sekw.1 (opuszczanie): %u ms; czas sekw.2 (wyrzut): %u ms\r\n",
           (unsigned)(suma_us(sekw1_zwloka_us, N_CEWEK) / 1000u),
           (unsigned)(suma_us(sekw2_zwloka_us, N_CEWEK) / 1000u));
    printf("Tryb DIAG: %u ms miedzy cewkami, swiecenie %u ms\r\n",
           DIAG_ZWLOKA_US / 1000u, DIAG_SWIECENIE_US / 1000u);
    printf("Strefa boostu (bank CDI): cewki %u i %u (najwyzsze)\r\n",
           (unsigned)STREFA_BOOSTU_OD, (unsigned)(N_CEWEK - 1u));
    printf("FAULT per-galaz: %s (0=wspolny OR -> FAULT gasi wszystko)\r\n",
           PER_BRANCH_FAULT ? "TAK -> lapanie 1 galezi" : "NIE");

    cewki_init();
    sekwencje_init();
    ws2812_init();      /* wydmuszka przy TRYB_STOLOWY=0 */

    stan_t poprzedni = STAN_STOP_AWARYJNY;  /* wymusza pierwszy log */

    /* Pętla główna - nigdy się nie kończy. Krok maszyny stanów sam
     * pilnuje czasów i bezpieczeństwa (patrz sekwencje.c). */
    for (;;) {
        sekwencje_krok();

        /* ring LED: wysyła ramkę tylko gdy coś się zmieniło
         * (wydmuszka przy kompilacji eksploatacyjnej) */
        ws2812_migawka();

        /* log tylko przy zmianie stanu - nie zaśmiecamy UART */
        stan_t s = sekwencje_stan();
        if (s != poprzedni) {
            printf("[stan] %s%s\r\n", nazwa_stanu[s],
                   (wejscia_operatorskie() & WE_DIAG) ? " [tryb DIAG]" : "");
            poprzedni = s;
        }
    }

    return 0;  /* nieosiągalne */
}
