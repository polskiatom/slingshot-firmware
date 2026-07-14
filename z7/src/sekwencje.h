/*
 * sekwencje.h - maszyna stanów silnika slingshot.
 *
 * Stany odpowiadają logice działania atrakcji:
 *
 *   SPOCZYNEK ----(komenda START przy pierścieniu na górze)---> SEKWENCJA_1
 *   SEKWENCJA_1 --(dojście do najniższej cewki)---------------> OCZEKIWANIE
 *   OCZEKIWANIE --(przycisk START od obsługi)-----------------> SEKWENCJA_2
 *   SEKWENCJA_2 --(dojście do najwyższej cewki)---------------> SPOCZYNEK
 *
 *   dowolny stan --(E-STOP / FAULT / timeout czujnika)--------> STOP_AWARYJNY
 *   STOP_AWARYJNY --(reset E-STOP + potwierdzenie START)------> SPOCZYNEK
 */

#ifndef SEKWENCJE_H
#define SEKWENCJE_H

#include <stdbool.h>
#include <stdint.h>
#include "config.h"

/* Tabele czasowe sekwencji (zmaterializowane z definicji w config.h,
 * jednostka: µs). Udostępnione, aby main.c mógł policzyć i wypisać
 * odcisk kontrolny dla nadzoru technicznego.
 *
 * Świecenie SEKW2 NIE jest jawną tablicą w config.h - jest WYLICZANE ze
 * zwłok (patrz sekwencje_wylicz_swiecenie), więc nie jest const i musi być
 * wypełnione PRZED policzeniem odcisku FNV. */
extern const uint32_t sekw1_zwloka_us[N_CEWEK];
extern const uint32_t sekw1_swiecenie_us[N_CEWEK];
extern const uint32_t sekw2_zwloka_us[N_CEWEK];
extern uint32_t sekw2_swiecenie_us[N_CEWEK];

/* Wylicza tablicę świecenia SEKW2 ze zwłok:
 *   sekw2_swiecenie_us[k] = sekw2_zwloka_us[k+1] * SEKW2_SWIECENIE_LICZNIK
 *                           / SEKW2_SWIECENIE_MIANOWNIK   (k < N_CEWEK-1)
 *   sekw2_swiecenie_us[N_CEWEK-1] = SEKW2_SWIECENIE_OSTATNIA_US
 * Wołać RAZ na starcie, przed użyciem tablicy i przed odciskiem FNV. */
void sekwencje_wylicz_swiecenie(void);

typedef enum {
    STAN_SPOCZYNEK = 0,   /* cewki wyłączone, pierścienie na górze          */
    STAN_SEKWENCJA_1,     /* powolne opuszczanie (krokowo w dół)            */
    STAN_OCZEKIWANIE,     /* dół osiągnięty, czekanie na START od obsługi   */
    STAN_SEKWENCJA_2,     /* gwałtowny wyrzut (fala krocząca w górę)        */
    STAN_STOP_AWARYJNY,   /* zatrzymanie awaryjne, wymaga resetu            */
    STAN_LAPANIE,         /* awaria POJEDYNCZEJ gałęzi podczas opuszczania:
                             zdrowe (pre-biasowane) cewki trzymają pierścień;
                             tylko przy PER_BRANCH_FAULT=1 (patrz config.h)  */
} stan_t;

/* Aktualny stan maszyny (tylko do odczytu z zewnątrz, np. do logu). */
stan_t sekwencje_stan(void);

/* Inicjalizacja maszyny stanów (stan początkowy: SPOCZYNEK). */
void sekwencje_init(void);

/* Jeden obieg maszyny stanów - wołać w pętli głównej bez przerwy.
 * Funkcja sama czyta wejścia, steruje cewkami i przechodzi między stanami.
 * Wewnątrz stanów SEKWENCJA_1/2 blokuje się na czas kroków, ale zawsze
 * z nadzorem E-STOP (czekaj_ms_nadzor). */
void sekwencje_krok(void);

#endif /* SEKWENCJE_H */
