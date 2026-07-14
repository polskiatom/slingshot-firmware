/*
 * sekwencje.c - implementacja maszyny stanów silnika slingshot.
 *
 * PRZEBIEG SEKWENCJI JEST W PEŁNI DETERMINISTYCZNY: momenty zapłonu
 * i wygaszenia każdej cewki wynikają WYŁĄCZNIE z tabel czasowych
 * w config.h (SEKW*_ZWLOKA_US / SEKW*_SWIECENIE_US). Czujniki pozycji
 * NIE wpływają na zapłony - służą tylko do kontroli poprawności po
 * zakończeniu sekwencji 2. Dzięki temu przebieg z pasażerami jest
 * identyczny jak w próbach odbiorczych bez pasażerów.
 *
 * Zasady nadrzędne (bezpieczeństwo):
 *  1. E-STOP i FAULT są sprawdzane w każdym obiegu i w trakcie każdego
 *     czekania (czekaj_us_nadzor) - reakcja w czasie ~OKRES_NADZORU_US.
 *     To JEDYNE wejścia mogące zmienić przebieg sekwencji (przerywają ją).
 *  2. Firmware jest DRUGĄ linią obrony: pierwszą jest sprzętowy przekaźnik
 *     bezpieczeństwa rozłączający stycznik magistrali DC (patrz elektryka.md).
 *  3. Każde przejście między stanami zaczyna się od zgaszenia wszystkich
 *     bramek - stan cewek jest zawsze budowany od zera.
 *
 * Tryb diagnostyczny (kluczyk DIAG): tabele czasowe są zastępowane stałymi
 * DIAG_ZWLOKA_US / DIAG_SWIECENIE_US (1 s między cewkami, świecenie 2 s,
 * prąd trzymania) - ruch pierścieni można obserwować przez przezroczystą
 * rurę PMMA. Stan kluczyka jest czytany RAZ, przy starcie sekwencji -
 * przełączenie w trakcie nie zmienia trwającego przebiegu.
 */

#include "config.h"
#include "cewki.h"
#include "sekwencje.h"
#include "ws2812.h"    /* ring LED - aktywny tylko przy TRYB_STOLOWY */

/* Tabele czasowe z config.h zmaterializowane jako tablice.
 * Widoczne na zewnątrz (extern w sekwencje.h), aby main.c mógł policzyć
 * i wypisać odcisk kontrolny dla nadzoru technicznego.
 *
 * Świecenie SEKW2 nie ma jawnej tablicy w config.h - jest wyliczane ze
 * zwłok w sekwencje_wylicz_swiecenie() (patrz niżej), dlatego nie jest const. */
const uint32_t sekw1_zwloka_us[N_CEWEK]    = SEKW1_ZWLOKA_US;
const uint32_t sekw1_swiecenie_us[N_CEWEK] = SEKW1_SWIECENIE_US;
const uint32_t sekw2_zwloka_us[N_CEWEK]    = SEKW2_ZWLOKA_US;
uint32_t sekw2_swiecenie_us[N_CEWEK];

/* Świecenie SEKW2 = zwłoka NASTĘPNEGO kroku × 12/10 (cewka gaśnie tuż po
 * zapłonie następnej, zanim pierścień minie jej oś - bez hamowania wstecz).
 * Ostatnia cewka nie ma następnej: świeci stałą SEKW2_SWIECENIE_OSTATNIA_US
 * i gaśnie, a platforma odrywa się siłą pędu. Arytmetyka całkowita
 * (identyczna jak w generatorze PHP kreatora - bit w bit te same czasy). */
void sekwencje_wylicz_swiecenie(void)
{
    for (unsigned k = 0; k + 1 < N_CEWEK; k++) {
        sekw2_swiecenie_us[k] = (uint32_t)(
            (uint64_t)sekw2_zwloka_us[k + 1] * SEKW2_SWIECENIE_LICZNIK
            / SEKW2_SWIECENIE_MIANOWNIK);
    }
    sekw2_swiecenie_us[N_CEWEK - 1] = SEKW2_SWIECENIE_OSTATNIA_US;
}

static stan_t stan = STAN_SPOCZYNEK;

stan_t sekwencje_stan(void) { return stan; }

void sekwencje_init(void)
{
    sekwencje_wylicz_swiecenie();        /* wypełnij tablicę świecenia SEKW2 */
    stan = STAN_SPOCZYNEK;
    cewki_wszystkie_wylacz();
    cewki_prad_impulsowy(false);
    cewki_cdi_fire(false);
    cewki_cdi_arm(false);
    /* zdjęcie blokady buforów dopiero PO wyzerowaniu bramek
     * (m.in. wyjście ze STOP AWARYJNEGO po resecie E-STOP) */
    cewki_blokada_buforow(false);
}

/* Czy aktywny tryb diagnostyczny? */
static bool tryb_diag(void)
{
    return (wejscia_operatorskie() & WE_DIAG) != 0;
}

/* Zgłoszenie zdarzenia awaryjnego - natychmiastowe zgaszenie wszystkiego.
 * Podwójna blokada: zera na bramkach ORAZ blokada buforów poda (Hi-Z +
 * pull-downy) - dwie niezależne warstwy w samym torze sygnałowym,
 * niezależnie od sprzętowego przekaźnika bezpieczeństwa. */
static void stop_awaryjny(void)
{
    cewki_wszystkie_wylacz();
    cewki_cdi_fire(false);          /* najpierw zdejmij wyzwolenie kopnięcia */
    cewki_cdi_arm(false);           /* rozbrój bank CDI                       */
    cewki_blokada_buforow(true);
    cewki_prad_impulsowy(false);
    stan = STAN_STOP_AWARYJNY;
}

#if PER_BRANCH_FAULT
/* Liczba ustawionych bitów (do rozpoznania "dokładnie jedna gałąź"). */
static unsigned liczba_bitow(uint32_t x)
{
    unsigned n = 0;
    while (x) { x &= (x - 1u); n++; }
    return n;
}
#endif

/* ------------------------------------------------------------------
 * PLANISTA ZDARZEŃ CZASOWYCH
 * ------------------------------------------------------------------
 * Wykonuje jedną sekwencję według tabel zwłok i czasów świecenia.
 *
 *   zwloka[k]    - czas od zapłonu kroku k-1 do zapłonu kroku k [µs]
 *                  (dla k=0: od startu sekwencji),
 *   swiecenie[k] - czas od zapłonu kroku k do jego wygaszenia [µs],
 *   w_gore       - true:  krok k -> cewka k          (sekwencja 2),
 *                  false: krok k -> cewka N-1-k      (sekwencja 1).
 *   boost_cdi    - true: po każdym przełączeniu wyzwalaj kopnięcie CDI, gdy
 *                  świeci cewka boostu (tylko wyrzut w pracy normalnej);
 *                  false: bez CDI (opuszczanie, DIAG).
 *
 * Algorytm: najpierw wyliczamy bezwzględne czasy zapłonów i wygaszeń
 * (t_on/t_off, licznik od startu sekwencji), potem przechodzimy po osi
 * czasu od zdarzenia do zdarzenia. Zapłony następują w kolejności kroków
 * (t_on rośnie monotonicznie), wygaszenia mogą się dowolnie przeplatać.
 *
 * Zwraca false, jeśli czekanie przerwał E-STOP/FAULT (cewki już zgaszone
 * przez wywołującego stop_awaryjny()).
 */
static bool wykonaj_tabele(const uint32_t zwloka[N_CEWEK],
                           const uint32_t swiecenie[N_CEWEK],
                           bool w_gore, bool boost_cdi)
{
    /* numer cewki dla kroku k */
#define CEWKA_KROKU(k) (w_gore ? (unsigned)(k) : (unsigned)(N_CEWEK - 1 - (k)))

    /* bezwzględne czasy zdarzeń [µs od startu sekwencji] */
    uint64_t t_on[N_CEWEK], t_off[N_CEWEK];
    uint64_t t = 0;
    for (unsigned k = 0; k < N_CEWEK; k++) {
        t += zwloka[k];
        t_on[k]  = t;
        t_off[k] = t + swiecenie[k];
    }

    uint64_t teraz  = 0;      /* kursor czasu                          */
    unsigned nast_on = 0;     /* pierwszy krok, który jeszcze nie płonął */

    for (;;) {
        /* --- najbliższe zdarzenie: zapłon kroku nast_on albo
         *     najwcześniejsze zaległe wygaszenie --- */
        uint64_t nastepne = (nast_on < N_CEWEK) ? t_on[nast_on] : UINT64_MAX;
        for (unsigned k = 0; k < nast_on; k++) {
            if (t_off[k] > teraz && t_off[k] < nastepne) {
                nastepne = t_off[k];
            }
        }
        if (nastepne == UINT64_MAX) {
            return true;      /* brak zdarzeń = koniec sekwencji */
        }

        /* --- czekanie do zdarzenia, z nadzorem E-STOP/FAULT --- */
        if (!czekaj_us_nadzor((uint32_t)(nastepne - teraz))) {
            return false;
        }
        teraz = nastepne;

        /* --- wykonaj wszystkie zdarzenia przypadające na tę chwilę --- */
        while (nast_on < N_CEWEK && t_on[nast_on] == teraz) {
            cewka_wlacz(CEWKA_KROKU(nast_on));
            nast_on++;
        }
        for (unsigned k = 0; k < nast_on; k++) {
            if (t_off[k] == teraz) {
                cewka_wylacz(CEWKA_KROKU(k));
            }
        }

        /* kopnięcie CDI podąża za cewkami boostu: gdy świeci co najmniej
         * jedna z dwóch najwyższych cewek, bank jest wyzwolony w jej gałąź
         * (ścieżkę wybiera bramka tej cewki); w przeciwnym razie zdejmujemy
         * wyzwolenie. Poza wyrzutem (boost_cdi=false) linia FIRE zostaje 0. */
        if (boost_cdi) {
            cewki_cdi_fire((cewki_stan_bramek() & MASKA_BOOSTU) != 0u);
        }

#if TRYB_STOLOWY
        /* wizualizacja na ringu LED po każdym przełączeniu - wysłanie
         * ramki trwa ~1 ms i O TYLE WYDŁUŻA każdy krok sekwencji;
         * dlatego kompilacja stołowa nie nadaje się na maszynę */
        ws2812_migawka();
#endif
    }
#undef CEWKA_KROKU
}

/* Wypełnia lokalne tabele wartościami trybu diagnostycznego
 * (1 s między zapłonami, świecenie 2 s - patrz config.h). */
static void tabele_diag(uint32_t zwloka[N_CEWEK], uint32_t swiecenie[N_CEWEK])
{
    for (unsigned k = 0; k < N_CEWEK; k++) {
        zwloka[k]    = (k == 0) ? 0 : DIAG_ZWLOKA_US;
        swiecenie[k] = DIAG_SWIECENIE_US;
    }
}

#if PER_BRANCH_FAULT
/* Wejście w ŁAPANIE (patrz config.h, PRE-BIAS): pierścień trzymają cewki,
 * które są w tej chwili włączone (para pre-bias), z pominięciem gałęzi
 * zgłaszającej awarię. Bramek NIE zerujemy - to jest sens łapania (inaczej
 * pierścień by spadł). Bank CDI nie dotyczy strefy bezpieczeństwa. */
static void wejdz_w_lapanie(uint32_t galezie_fault)
{
    cewki_cdi_fire(false);
    cewki_cdi_arm(false);
    cewki_prad_impulsowy(false);                       /* prąd trzymania */
    cewki_ustaw_maske(cewki_stan_bramek() & ~galezie_fault);
    stan = STAN_LAPANIE;
}
#endif

/* Decyzja po przerwaniu opuszczania przez nadzór (E-STOP albo FAULT):
 * E-STOP oraz awaria systemowa -> globalny STOP AWARYJNY. Pojedyncza awaria
 * gałęzi (tylko gdy sprzęt ją rozróżnia, PER_BRANCH_FAULT=1) -> ŁAPANIE. */
static void obsluz_awarie_opuszczania(void)
{
    uint32_t we = wejscia_operatorskie();
    if (!(we & WE_ESTOP_OK)) { stop_awaryjny(); return; }   /* E-STOP */
#if PER_BRANCH_FAULT
    uint32_t f = cewki_fault_galezie();
    if ((we & WE_FAULT) && liczba_bitow(f) == 1u) {
        wejdz_w_lapanie(f);                                 /* trzymaj zdrowymi */
        return;
    }
#endif
    stop_awaryjny();                    /* FAULT systemowy / brak per-gałęzi */
}

/* ------------------------------------------------------------------
 * SEKWENCJA 1 - powolne opuszczanie (z góry w dół)
 * ------------------------------------------------------------------ */
static void wykonaj_sekwencje_1(void)
{
    cewki_prad_impulsowy(false);              /* zawsze prąd trzymania */

    bool ok;
    if (tryb_diag()) {
        uint32_t zw[N_CEWEK], sw[N_CEWEK];
        tabele_diag(zw, sw);
        ok = wykonaj_tabele(zw, sw, false, false);
    } else {
        ok = wykonaj_tabele(sekw1_zwloka_us, sekw1_swiecenie_us, false, false);
    }
    if (!ok) { obsluz_awarie_opuszczania(); return; }

    /* dół osiągnięty: najniższa cewka trzyma pierścień do czasu START */
    cewki_ustaw_maske(1u << 0);
    stan = STAN_OCZEKIWANIE;
}

/* ------------------------------------------------------------------
 * SEKWENCJA 2 - wyrzut (z dołu w górę)
 * ------------------------------------------------------------------ */
static void wykonaj_sekwencje_2(void)
{
    bool diag = tryb_diag();                  /* czytane RAZ, na starcie */
    cewki_prad_impulsowy(!diag);              /* diagnostyka = trzymanie,
                                                 normalnie = impuls      */
    /* bank CDI uzbrojony tylko w pracy normalnej (w DIAG używamy prądu
     * trzymania i nic nie lata swobodnie - żadnego kopnięcia) */
    cewki_cdi_arm(!diag);

    bool ok;
    if (diag) {
        uint32_t zw[N_CEWEK], sw[N_CEWEK];
        tabele_diag(zw, sw);
        ok = wykonaj_tabele(zw, sw, true, false);
    } else {
        ok = wykonaj_tabele(sekw2_zwloka_us, sekw2_swiecenie_us, true, true);
    }

    cewki_cdi_fire(false);                    /* zdejmij wyzwolenie...      */
    cewki_cdi_arm(false);                     /* ...i rozbrój bank po fazie */

    if (!ok) { stop_awaryjny(); return; }

#if !TRYB_STOLOWY
    /* --- kontrola poprawności PO sekwencji (nie wpływa na zapłony):
     *     czujnik górny musi potwierdzić dojście pierścienia --- */
    uint32_t czekano = 0;
    while (!czujnik_aktywny(INDEKS_CZUJNIKA_GORNEGO)) {
        if (!czekaj_us_nadzor(OKRES_NADZORU_US)) { stop_awaryjny(); return; }
        czekano += OKRES_NADZORU_US;
        if (czekano >= KONTROLA_PO_SEKW2_US) {
            stop_awaryjny();                  /* pierścień nie doszedł -
                                                 zacięcie? patrz przez rurę */
            return;
        }
    }
#else
    /* tryb stołowy: brak silnika i czujników - kontrola pominięta */
#endif

    /* cykl zakończony poprawnie */
    cewki_wszystkie_wylacz();
    cewki_prad_impulsowy(false);
    stan = STAN_SPOCZYNEK;
}

/* ------------------------------------------------------------------
 * GŁÓWNY KROK MASZYNY STANÓW
 * ------------------------------------------------------------------ */
void sekwencje_krok(void)
{
    uint32_t we = wejscia_operatorskie();

    /* --- nadzór globalny --- E-STOP jest zawsze nadrzędny i gasi wszystko.
     * FAULT też gasi wszystko, Z WYJĄTKIEM stanu ŁAPANIE: tam awaria
     * pojedynczej gałęzi została już obsłużona (zdrowe cewki trzymają),
     * a wspólna linia FAULT może pozostać zatrzaśnięta - nie wolno jej
     * pozwolić zgasić trzymających cewek. E-STOP w ŁAPANIU nadal gasi. */
    if (stan != STAN_STOP_AWARYJNY) {
        if (!(we & WE_ESTOP_OK)) { stop_awaryjny(); return; }
        if ((we & WE_FAULT) && stan != STAN_LAPANIE) { stop_awaryjny(); return; }
    }

    switch (stan) {

    case STAN_SPOCZYNEK:
        led_stan(WY_LED0_G);                        /* zielony: gotowy    */
        /* START w spoczynku = rozpoczęcie opuszczania */
        if (we & WE_START) {
            stan = STAN_SEKWENCJA_1;
        }
        break;

    case STAN_SEKWENCJA_1:
        led_stan(WY_LED0_B);                        /* niebieski: opad    */
        wykonaj_sekwencje_1();                      /* blokuje z nadzorem */
        break;

    case STAN_OCZEKIWANIE:
        led_stan(WY_LED0_G | WY_LED0_B);            /* turkus: dół, czeka */
        /* czekamy na PUSZCZENIE i ponowne wciśnięcie START (żeby jedno
         * przytrzymanie nie uruchomiło od razu wyrzutu) */
        {
            static bool start_puszczony = false;
            if (!(we & WE_START)) start_puszczony = true;
            if (start_puszczony && (we & WE_START)) {
                start_puszczony = false;
                stan = STAN_SEKWENCJA_2;
            }
        }
        break;

    case STAN_SEKWENCJA_2:
        led_stan(WY_LED0_R | WY_LED0_G);            /* żółty: wyrzut      */
        wykonaj_sekwencje_2();                      /* blokuje z nadzorem */
        break;

    case STAN_LAPANIE:
        /* awaria pojedynczej gałęzi podczas opuszczania: zdrowe (pre-biasowane)
         * cewki TRZYMAJĄ pierścień. Czekamy na interwencję obsługi - wyjście
         * następuje przez E-STOP (obsłużony w nadzorze globalnym wyżej ->
         * STOP AWARYJNY), a po usunięciu przyczyny operator resetuje. */
        led_stan(WY_LED0_R | WY_LED0_B);            /* magenta: hold awaryjny */
        break;

    case STAN_STOP_AWARYJNY:
        led_stan(WY_LED0_R);                        /* czerwony: awaria   */
        /* wyjście tylko gdy: obwód E-STOP przywrócony, brak FAULT,
         * i obsługa potwierdza przyciskiem START */
        if ((we & WE_ESTOP_OK) && !(we & WE_FAULT) && (we & WE_START)) {
            sekwencje_init();                       /* czysty SPOCZYNEK   */
        }
        break;
    }
}
