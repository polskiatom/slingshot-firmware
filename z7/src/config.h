/*
 * config.h - ATRAPA (placeholder) konfiguracji firmware silnika slingshot.
 *
 * ############################################################################
 * # TO NIE JEST WERSJA DOCELOWA. Ten plik CELOWO przerywa kompilację.        #
 * ############################################################################
 *
 * Docelowy config.h (z tabelami czasowymi sekwencji, liczbą cewek itd.) jest
 * GENEROWANY przez kreator PHP i musi pochodzić WPROST z niego - inaczej grozi
 * rozjechanie się firmware z aktualnym projektem fizycznym atrakcji (geometria
 * rury, liczba cewek, profil "Prędkości wyrzutu"). Dlatego w repo trzymamy tę
 * atrapę, a nie żadną "domyślną" konfigurację, którą łatwo zbudować przez
 * pomyłkę.
 *
 * JAK UZYSKAĆ WERSJĘ DOCELOWĄ:
 *   1. Otwórz kreator: public/slingshot  (produkcyjnie: polskiatom.pl/slingshot).
 *   2. Ustaw parametry atrakcji - m.in. "Liczba nacięć pod cewki" oraz sekcję
 *      "Prędkości wyrzutu (SEKW2)".
 *   3. Wygeneruj pliki i pobierz paczkę ZIP.
 *   4. Skopiuj z ZIP-a plik config.h do:  slingshot-firmware/firmware/src/,
 *      NADPISUJĄC tę atrapę.
 *      (platform.h ZOSTAW bez zmian - zależy od projektu Vivado, nie kreatora.)
 *   5. Zbuduj firmware. Wygenerowany config.h nie zawiera #error poniżej,
 *      więc kompilacja przejdzie.
 *
 * Odcisk kontrolny FNV-1a wypisywany na starcie musi zgadzać się z protokołem
 * prób odbiorczych bez pasażerów - to kolejny powód, dla którego firmware
 * buduje się z config.h wygenerowanym przez kreator, a nie z atrapy.
 *
 * Szczegóły: slingshot-firmware/firmware/README.md.
 */

#ifndef CONFIG_H
#define CONFIG_H

/* Tripwire kompilacji: dopóki ten plik jest atrapą (nie został podmieniony na
 * config.h z kreatora), preprocesor przerywa budowanie komunikatem poniżej.
 * Podmiana całego pliku na wersję z kreatora usuwa ten #error. */
#error "ATRAPA config.h - podmien ten plik na config.h wygenerowany przez kreator PHP (public/slingshot -> paczka ZIP). Patrz komentarz w tym pliku oraz firmware/README.md. NIE budowac firmware z atrapy."

#endif /* CONFIG_H */
