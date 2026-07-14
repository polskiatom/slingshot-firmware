/*
 * platform.h - adresy bazowe AXI GPIO firmware silnika slingshot.
 *
 * Ten plik NIE jest generowany przez kreator PHP - zależy wyłącznie od
 * projektu sprzętowego Vivado (nazwy bloków w block designie). Dołączany
 * jest na końcu config.h (po zdefiniowaniu N_CEWEK i PER_BRANCH_FAULT).
 *
 * Wartości XPAR_* pochodzą z xparameters.h wygenerowanego przez Vivado
 * po zbudowaniu projektu sprzętowego (patrz README.md). Nazwy bloków
 * w block designie MUSZĄ brzmieć: axi_gpio_bramki, axi_gpio_czujniki,
 * axi_gpio_operator, axi_gpio_ster.
 *
 * Fallback 0xDEADBEEF pozwala skompilować kod bez sprzętu (analiza,
 * testy jednostkowe na PC) - przy prawdziwym wdrożeniu adresy zawsze
 * przychodzą z xparameters.h.
 */

#ifndef PLATFORM_H
#define PLATFORM_H

#ifdef __has_include
#  if __has_include("xparameters.h")
#    include "xparameters.h"
#  endif
#endif

#ifndef XPAR_AXI_GPIO_BRAMKI_BASEADDR
#  define XPAR_AXI_GPIO_BRAMKI_BASEADDR    0xDEADBEEF
#endif
#ifndef XPAR_AXI_GPIO_CZUJNIKI_BASEADDR
#  define XPAR_AXI_GPIO_CZUJNIKI_BASEADDR  0xDEADBEEF
#endif
#ifndef XPAR_AXI_GPIO_OPERATOR_BASEADDR
#  define XPAR_AXI_GPIO_OPERATOR_BASEADDR  0xDEADBEEF
#endif
#ifndef XPAR_AXI_GPIO_STER_BASEADDR
#  define XPAR_AXI_GPIO_STER_BASEADDR      0xDEADBEEF
#endif

#define ADR_BRAMKI     XPAR_AXI_GPIO_BRAMKI_BASEADDR
#define ADR_CZUJNIKI   XPAR_AXI_GPIO_CZUJNIKI_BASEADDR
#define ADR_OPERATOR   XPAR_AXI_GPIO_OPERATOR_BASEADDR
#define ADR_STER       XPAR_AXI_GPIO_STER_BASEADDR

#if PER_BRANCH_FAULT
/* Dodatkowy blok wejść z komparatorami nadprądowymi per gałąź
 * (tylko wariant z osobną linią FAULT na cewkę - patrz config.h). */
#  ifndef XPAR_AXI_GPIO_FAULT_BASEADDR
#    define XPAR_AXI_GPIO_FAULT_BASEADDR  0xDEADBEEF
#  endif
#  define ADR_FAULT_GALEZIE  XPAR_AXI_GPIO_FAULT_BASEADDR
#endif

#endif /* PLATFORM_H */
