/*
 * ws2812.c - nadajnik dla ringu 32x WS2812 (moduł testowy stołowy).
 *
 * Jak to działa:
 *  - WS2812 przyjmuje dane szeregowo jedną linią: bit "1" = impuls wysoki
 *    ~800 ns + niski ~450 ns, bit "0" = wysoki ~400 ns + niski ~850 ns,
 *    kolejność kolorów GRB, najstarszy bit pierwszy; przerwa > 50 µs
 *    zatrzaskuje ramkę.
 *  - Zamiast bit-bangować z rdzenia ARM (wrażliwe na jitter), używamy
 *    kontrolera SPI0 w PS, wyprowadzonego przez EMIO na pin portu
 *    Zmod A (linia S0): KAŻDY bit WS2812 kodujemy jako 3 bity SPI
 *    przy zegarze ~2,6 MHz (384 ns/bit):
 *        "1" -> 110  (wysoki 768 ns, niski 384 ns)
 *        "0" -> 100  (wysoki 384 ns, niski 768 ns)
 *    Czasy mieszczą się w tolerancji +/-150 ns z karty WS2812B.
 *  - Ramka: 32 diody x 24 bity x 3 = 2304 bity SPI = 288 bajtów;
 *    z wyprzedzającymi/kończącymi zerami (latch) ~320 bajtów, czyli
 *    ~1 ms transmisji przy 2,6 MHz.
 *
 * Backend:
 *  - na Zynq: sterownik XSpiPs (wykrywany przez __has_include),
 *  - poza SDK (testy na PC): atrapa wypisująca stan diod na stdout.
 */

#include "config.h"
#include "ws2812.h"

#if TRYB_STOLOWY   /* === cały moduł istnieje tylko w kompilacji stołowej === */

#include "cewki.h"
#include "sekwencje.h"

#ifdef __has_include
#  if __has_include("xspips.h")
#    include "xspips.h"
#    define MA_SPIPS 1
#  endif
#endif

#ifndef MA_SPIPS
#  include <stdio.h>   /* atrapa PC: wypis stanu diod */
#endif

/* --- bufor kolorów (GRB, po 3 bajty na diodę) --- */
static uint8_t kolory[LED_LICZBA][3];   /* [i][0]=G, [1]=R, [2]=B */

/* --- bufor bitów SPI: zera latch + dane + zera latch --- */
#define WS_ZERA_LATCH   16                          /* ~50 µs zer */
#define WS_BAJTY_DANYCH (LED_LICZBA * 24 * 3 / 8)   /* 288        */
#define WS_BAJTY_RAZEM  (WS_ZERA_LATCH + WS_BAJTY_DANYCH + WS_ZERA_LATCH)
static uint8_t ramka[WS_BAJTY_RAZEM];

#ifdef MA_SPIPS
static XSpiPs spi;
#endif

void ws2812_init(void)
{
#ifdef MA_SPIPS
    XSpiPs_Config *cfg = XSpiPs_LookupConfig(XPAR_XSPIPS_0_DEVICE_ID);
    if (cfg == NULL) return;
    XSpiPs_CfgInitialize(&spi, cfg, cfg->BaseAddress);
    XSpiPs_SetOptions(&spi, XSPIPS_MASTER_OPTION);
    /* zegar SPI = ref/64; przy typowym ref 166,67 MHz daje 2,60 MHz */
    XSpiPs_SetClkPrescaler(&spi, XSPIPS_CLK_PRESCALE_64);
#endif
    for (unsigned i = 0; i < LED_LICZBA; i++) {
        ws2812_ustaw(i, 0, 0, 0);
    }
    ws2812_pokaz();
}

void ws2812_ustaw(unsigned i, uint8_t r, uint8_t g, uint8_t b)
{
    if (i >= LED_LICZBA) return;
    kolory[i][0] = g;   /* WS2812 przyjmuje w kolejności G, R, B */
    kolory[i][1] = r;
    kolory[i][2] = b;
}

/* Dokleja jeden bit WS2812 (jako 3 bity SPI) do bufora ramki. */
static void dopisz_bit(unsigned *poz_bitu, unsigned wartosc)
{
    /* wzorzec 110 dla "1", 100 dla "0" - bit po bicie */
    static const uint8_t wzor[2][3] = { {1, 0, 0}, {1, 1, 0} };
    for (unsigned k = 0; k < 3; k++) {
        if (wzor[wartosc][k]) {
            ramka[WS_ZERA_LATCH + (*poz_bitu >> 3)]
                |= (uint8_t)(0x80u >> (*poz_bitu & 7u));
        }
        (*poz_bitu)++;
    }
}

void ws2812_pokaz(void)
{
    /* zbuduj ramkę od zera */
    for (unsigned i = 0; i < WS_BAJTY_RAZEM; i++) ramka[i] = 0;
    unsigned poz = 0;
    for (unsigned i = 0; i < LED_LICZBA; i++) {
        for (unsigned k = 0; k < 3; k++) {            /* G, R, B */
            for (int b = 7; b >= 0; b--) {            /* MSB first */
                dopisz_bit(&poz, (kolory[i][k] >> b) & 1u);
            }
        }
    }

#ifdef MA_SPIPS
    XSpiPs_PolledTransfer(&spi, ramka, NULL, WS_BAJTY_RAZEM);
#else
    /* atrapa PC: jeden zwięzły wiersz - '#' dioda świeci, '.' zgaszona */
    printf("[ring] ");
    for (unsigned i = 0; i < LED_LICZBA; i++) {
        int swieci = kolory[i][0] | kolory[i][1] | kolory[i][2];
        putchar(swieci ? '#' : '.');
        if (i == 27) putchar('|');   /* separator: cewki | statusy */
    }
    putchar('\n');
#endif
}

void ws2812_migawka(void)
{
    uint32_t bramki = cewki_stan_bramek();
    stan_t   s      = sekwencje_stan();
    uint32_t we     = wejscia_operatorskie();
    int      imp    = cewki_czy_prad_impulsowy() ? 1 : 0;

    /* podpis stanu - jeśli nic się nie zmieniło, nie wysyłamy ramki */
    static uint32_t podpis_bramek = 0xFFFFFFFFu;
    static uint32_t podpis_reszty = 0xFFFFFFFFu;
    uint32_t reszta = (uint32_t)s | ((uint32_t)imp << 4)
                    | ((we & WE_DIAG) ? 0x100u : 0u);
    if (bramki == podpis_bramek && reszta == podpis_reszty) return;
    podpis_bramek = bramki;
    podpis_reszty = reszta;

    /* diody cewek: czerwona = prąd impulsowy, niebieska = trzymania */
    for (unsigned i = 0; i < N_CEWEK && i < 28; i++) {
        if ((bramki >> i) & 1u) {
            if (imp) ws2812_ustaw(LED_CEWKA_BAZA + i, LED_JASNOSC, 0, 0);
            else     ws2812_ustaw(LED_CEWKA_BAZA + i, 0, 0, LED_JASNOSC);
        } else {
            ws2812_ustaw(LED_CEWKA_BAZA + i, 0, 0, 0);
        }
    }

    /* diody statusowe */
    if (s == STAN_STOP_AWARYJNY)
        ws2812_ustaw(LED_ZASILANIE, LED_JASNOSC, 0, 0);          /* czerwona */
    else
        ws2812_ustaw(LED_ZASILANIE, 0, LED_JASNOSC, 0);          /* zielona  */
    ws2812_ustaw(LED_SEKW1, 0, 0,
                 (s == STAN_SEKWENCJA_1) ? LED_JASNOSC : 0);     /* niebieska */
    ws2812_ustaw(LED_SEKW2,
                 (s == STAN_SEKWENCJA_2) ? LED_JASNOSC : 0,
                 (s == STAN_SEKWENCJA_2) ? LED_JASNOSC / 3 : 0,
                 0);                                             /* pomarańcz */
    ws2812_ustaw(LED_DIAG,
                 (we & WE_DIAG) ? LED_JASNOSC * 3 / 4 : 0, 0,
                 (we & WE_DIAG) ? LED_JASNOSC * 3 / 4 : 0);      /* fiolet    */

    ws2812_pokaz();
}

#else  /* TRYB_STOLOWY == 0: kompilacja eksploatacyjna - wydmuszki */

void ws2812_init(void)    {}
void ws2812_pokaz(void)   {}
void ws2812_ustaw(unsigned i, uint8_t r, uint8_t g, uint8_t b)
                          { (void)i; (void)r; (void)g; (void)b; }
void ws2812_migawka(void) {}

#endif /* TRYB_STOLOWY */
