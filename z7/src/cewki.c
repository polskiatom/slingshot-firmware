/*
 * cewki.c - implementacja warstwy dostępu do sprzętu (HAL).
 *
 * Sprzęt (block design w Vivado, patrz README.md):
 *   axi_gpio_bramki   - kanał 1, 28 wyjść  -> port Zmod A (bramki kluczy)
 *   axi_gpio_czujniki - kanał 1, 28 wejść  <- port Zmod B (czujniki pozycji)
 *   axi_gpio_operator - kanał 1,  4 wejścia<- port Pmod A (START/ESTOP/DIAG/FAULT)
 *   axi_gpio_ster     - kanał 1,  5 wyjść  -> Pmod B pin 0 (nastawa prądu),
 *                       LED RGB LD0, linia C2P Zmod A (blokada buforów poda)
 *
 * Rejestry AXI GPIO (Xilinx PG144):
 *   +0x0000  GPIO_DATA  - dane kanału 1
 *   +0x0004  GPIO_TRI   - kierunek kanału 1 (1 = wejście, 0 = wyjście)
 *
 * Dostęp przez surowe zapisy/odczyty pamięci (Xil_Out32/Xil_In32), aby nie
 * wymagać sterownika XGpio - mniej zależności, prostszy przenośny kod.
 */

#include "config.h"
#include "cewki.h"

#ifdef __has_include
#  if __has_include("xil_io.h")
#    include "xil_io.h"
#    include "sleep.h"
#    define MA_XIL 1
#  endif
#endif

#ifndef MA_XIL
/* Atrapy dla kompilacji poza SDK Xilinx (testy na PC). */
static uint32_t atrapa_rej[4];
static inline void Xil_Out32(uintptr_t a, uint32_t v) { atrapa_rej[(a >> 16) & 3] = v; (void)a; }
static inline uint32_t Xil_In32(uintptr_t a) { return atrapa_rej[(a >> 16) & 3]; }
static inline void usleep(unsigned long us) { (void)us; }
#endif

#define REJ_DATA  0x0000u
#define REJ_TRI   0x0004u

/* Kopia stanu bramek w RAM - AXI GPIO nie ma odczytu wyjść w trybie
 * mieszanym, a chcemy modyfikować pojedyncze bity. */
static uint32_t stan_bramek = 0;
static uint32_t stan_ster   = 0;

void cewki_init(void)
{
    /* Kolejność ma znaczenie: najpierw blokada buforów i zera na bramkach,
     * dopiero potem ustawianie kierunków (żeby w chwili przejęcia pinów
     * przez GPIO na liniach były już bezpieczne wartości). */
    stan_ster = WY_BLOKADA_BUFOROW;
    Xil_Out32(ADR_STER   + REJ_DATA, stan_ster);
    Xil_Out32(ADR_BRAMKI + REJ_DATA, 0x00000000u);

    /* kierunki: 0 = wyjście, 1 = wejście (per bit) */
    Xil_Out32(ADR_BRAMKI   + REJ_TRI, 0x00000000u);  /* wszystko wyjścia  */
    Xil_Out32(ADR_CZUJNIKI + REJ_TRI, 0xFFFFFFFFu);  /* wszystko wejścia  */
    Xil_Out32(ADR_OPERATOR + REJ_TRI, 0xFFFFFFFFu);  /* wszystko wejścia  */
    Xil_Out32(ADR_STER     + REJ_TRI, 0x00000000u);  /* wszystko wyjścia  */

    cewki_wszystkie_wylacz();
    cewki_prad_impulsowy(false);
    /* bramki wyzerowane - można odblokować bufory poda */
    cewki_blokada_buforow(false);
}

void cewki_ustaw_maske(uint32_t maska)
{
    stan_bramek = maska;
    Xil_Out32(ADR_BRAMKI + REJ_DATA, stan_bramek);
}

void cewka_wlacz(unsigned i)
{
    if (i >= N_CEWEK) return;                 /* ochrona zakresu */
    cewki_ustaw_maske(stan_bramek | (1u << i));
}

void cewka_wylacz(unsigned i)
{
    if (i >= N_CEWEK) return;
    cewki_ustaw_maske(stan_bramek & ~(1u << i));
}

void cewki_wszystkie_wylacz(void)
{
    cewki_ustaw_maske(0);
}

void cewki_prad_impulsowy(bool wlacz)
{
    if (wlacz) stan_ster |=  WY_PRAD_IMPULSOWY;
    else       stan_ster &= ~WY_PRAD_IMPULSOWY;
    Xil_Out32(ADR_STER + REJ_DATA, stan_ster);
}

void cewki_blokada_buforow(bool zablokuj)
{
    if (zablokuj) stan_ster |=  WY_BLOKADA_BUFOROW;
    else          stan_ster &= ~WY_BLOKADA_BUFOROW;
    Xil_Out32(ADR_STER + REJ_DATA, stan_ster);
}

bool czujnik_aktywny(unsigned i)
{
    if (i >= N_CEWEK || !CEWKA_MA_CZUJNIK(i)) return false;
    uint32_t we = Xil_In32(ADR_CZUJNIKI + REJ_DATA);
    return (we >> i) & 1u;
}

uint32_t wejscia_operatorskie(void)
{
    return Xil_In32(ADR_OPERATOR + REJ_DATA);
}

uint32_t cewki_stan_bramek(void)
{
    return stan_bramek;
}

bool cewki_czy_prad_impulsowy(void)
{
    return (stan_ster & WY_PRAD_IMPULSOWY) != 0;
}

void cewki_cdi_arm(bool uzbrojony)
{
    if (uzbrojony) stan_ster |=  WY_CDI_ARM;
    else           stan_ster &= ~WY_CDI_ARM;
    Xil_Out32(ADR_STER + REJ_DATA, stan_ster);
}

void cewki_cdi_fire(bool wyzwol)
{
    if (wyzwol) stan_ster |=  WY_CDI_FIRE;
    else        stan_ster &= ~WY_CDI_FIRE;
    Xil_Out32(ADR_STER + REJ_DATA, stan_ster);
}

uint32_t cewki_fault_galezie(void)
{
#if PER_BRANCH_FAULT
    /* TODO(sprzęt): odczyt osobnych komparatorów nadprądowych per gałąź
     * (np. dodatkowy blok axi_gpio_fault, N_CEWEK wejść). Do czasu
     * dodania tego sprzętu wariant nie ma źródła danych. */
    return Xil_In32(ADR_FAULT_GALEZIE + REJ_DATA) & ((1u << N_CEWEK) - 1u);
#else
    return 0u;   /* wspólny OR nie identyfikuje gałęzi */
#endif
}

void led_stan(uint32_t maska_rgb)
{
    /* zmieniamy tylko bity LED - nastawa prądu, blokada i linie CDI
     * (arm/fire) muszą pozostać nietknięte */
    stan_ster = (stan_ster & (WY_PRAD_IMPULSOWY | WY_BLOKADA_BUFOROW
                              | WY_CDI_ARM | WY_CDI_FIRE))
              | maska_rgb;
    Xil_Out32(ADR_STER + REJ_DATA, stan_ster);
}

bool czekaj_us_nadzor(uint32_t us)
{
    /* Czekanie pocięte na kawałki <= OKRES_NADZORU_US z kontrolą
     * bezpieczeństwa przed każdym kawałkiem - E-STOP musi działać
     * natychmiast (reakcja ~0,1 ms), a kroki sekwencji 2 schodzą
     * poniżej 1 ms, więc czekamy dokładnie tyle, ile trzeba. */
    uint32_t pozostalo = us;
    while (pozostalo > 0) {
        uint32_t we = wejscia_operatorskie();
        if (!(we & WE_ESTOP_OK) || (we & WE_FAULT)) {
            return false;                     /* zdarzenie bezpieczeństwa */
        }
        uint32_t kawalek = (pozostalo < OKRES_NADZORU_US)
                         ? pozostalo : OKRES_NADZORU_US;
        usleep(kawalek);
        pozostalo -= kawalek;
    }
    return true;
}
