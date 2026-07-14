/*
 * cewki.h - warstwa dostępu do sprzętu (HAL) silnika slingshot.
 *
 * Ukrywa rejestry AXI GPIO za czytelnymi funkcjami. Cała reszta firmware
 * (maszyna stanów w sekwencje.c) używa wyłącznie tych funkcji.
 */

#ifndef CEWKI_H
#define CEWKI_H

#include <stdint.h>
#include <stdbool.h>

/* Inicjalizacja: ustawia kierunki portów GPIO i gasi wszystkie cewki. */
void cewki_init(void);

/* Włącza bramkę klucza cewki `i` (0 = najniższa cewka, N_CEWEK-1 = najwyższa).
 * Pozostałe cewki NIE są zmieniane. */
void cewka_wlacz(unsigned i);

/* Wyłącza bramkę klucza cewki `i`. */
void cewka_wylacz(unsigned i);

/* Natychmiast gasi WSZYSTKIE bramki - używane przy E-STOP i przejściach
 * między stanami. Bezpieczne do wołania w dowolnym momencie. */
void cewki_wszystkie_wylacz(void);

/* Ustawia maskę bramek jednym zapisem (bit i = cewka i). Używane, gdy
 * trzeba jednocześnie przełączyć parę cewek bez chwilowej przerwy. */
void cewki_ustaw_maske(uint32_t maska);

/* Wybór nastawy regulatorów prądu w torze mocy (sygnał PB0):
 * true = nastawa impulsowa (sekwencja 2), false = trzymania (sekwencja 1). */
void cewki_prad_impulsowy(bool wlacz);

/* Blokada sprzętowa buforów poda Zmod A (linia ENABLE / wejścia /OE):
 * true  = bufory w Hi-Z, wszystkie sygnały bramek ściągnięte do 0
 *         pull-downami na podzie (stan bezpieczny),
 * false = bufory przepuszczają sygnały z FPGA (praca normalna).
 * Blokada jest nadrzędna wobec stanu bramek - druga warstwa ochrony. */
void cewki_blokada_buforow(bool zablokuj);

/* Bank CDI (kopnięcie cewek boostu, patrz elektryka.md §3.1):
 * uzbrojenie = bank naładowany i gotów do wyzwolenia (linia WY_CDI_ARM). */
void cewki_cdi_arm(bool uzbrojony);

/* Wyzwolenie kopnięcia CDI w AKTUALNIE załączoną cewkę boostu (WY_CDI_FIRE).
 * Ścieżkę wybiera bramka cewki boostu, która jest w tym momencie włączona;
 * wołać tylko gdy świeci co najmniej jedna cewka boostu i bank uzbrojony. */
void cewki_cdi_fire(bool wyzwol);

/* Maska gałęzi zgłaszających FAULT (bit i = cewka i).
 * Wymaga sprzętu z osobną linią FAULT na gałąź (PER_BRANCH_FAULT=1).
 * Przy obecnym sprzęcie (wspólny OR) zwraca 0 - patrz config.h. */
uint32_t cewki_fault_galezie(void);

/* Czy czujnik pozycji przy cewce `i` widzi pierścień 1?
 * Dla cewek bez czujnika (patrz CEWKA_MA_CZUJNIK) zwraca zawsze false. */
bool czujnik_aktywny(unsigned i);

/* Odczyt zbiorczy wejść operatorskich (maska bitów WE_* z config.h). */
uint32_t wejscia_operatorskie(void);

/* Aktualna maska bramek (bit i = cewka i) - do wizualizacji (ring LED). */
uint32_t cewki_stan_bramek(void);

/* Czy regulatory mają nastawę impulsową? - do wizualizacji (ring LED). */
bool cewki_czy_prad_impulsowy(void);

/* Sygnalizacja stanu na diodzie RGB LD0 (bity WY_LED0_* z config.h). */
void led_stan(uint32_t maska_rgb);

/* Odczekanie zadanej liczby MIKROSEKUND z jednoczesnym nadzorem
 * bezpieczeństwa: wejścia E-STOP i FAULT są sprawdzane co OKRES_NADZORU_US.
 * Jeśli w trakcie czekania zniknie E-STOP OK albo pojawi się FAULT,
 * funkcja przerywa czekanie i zwraca false. true = odczekano cały czas
 * bez zdarzeń. Rozdzielczość wystarczająca dla kroków <1 ms sekwencji 2. */
bool czekaj_us_nadzor(uint32_t us);

#endif /* CEWKI_H */
