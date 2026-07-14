/*
 * ws2812.h - obsługa ringu 32x WS2812 (moduł testowy, TRYB_STOLOWY).
 *
 * Ring wizualizuje na stole stan wszystkich cewek i statusy maszyny
 * stanów - bez silnika, cewek i toru mocy (patrz testy-stolowe.md).
 *
 * Przy TRYB_STOLOWY == 0 wszystkie funkcje są pustymi wydmuszkami
 * (kompilacja eksploatacyjna nie zawiera kodu LED).
 */

#ifndef WS2812_H
#define WS2812_H

#include <stdint.h>

/* Inicjalizacja nadajnika (SPI0 przez EMIO -> linia S0 portu Zmod A). */
void ws2812_init(void);

/* Ustawia kolor pojedynczej diody w buforze (bez wysyłania). */
void ws2812_ustaw(unsigned i, uint8_t r, uint8_t g, uint8_t b);

/* Wysyła bufor do ringu (blokująco, ~1 ms dla 32 diod). */
void ws2812_pokaz(void);

/* "Migawka": odczytuje aktualny stan maszyny stanów, bramek i wejść,
 * mapuje na diody wg mapy z config.h i wysyła - ale TYLKO jeśli coś
 * się zmieniło od poprzedniej migawki (bez zmian = brak transmisji,
 * więc wołanie w każdej pętli głównej jest tanie). */
void ws2812_migawka(void);

#endif /* WS2812_H */
