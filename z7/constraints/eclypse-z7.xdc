# eclypse-z7.xdc - ograniczenia pinów dla firmware silnika slingshot.
#
# Piny przycisków, diod LED i zegara pochodzą z Eclypse Z7 Hardware
# Reference Manual (sekcje 5 i 12). Piny portów Zmod A/B i Pmod A/B
# NALEŻY skopiować z oficjalnego pliku Digilent:
#   https://github.com/Digilent/digilent-xdc  ->  Eclypse-Z7-Master.xdc
# (nazwy sygnałów Zmod zależą od wersji pliku master - stąd nie są
# tu zgadywane; odkomentować i dopasować do nazw portów block designu).
#
# Konwencja nazw portów w block designie (patrz README.md):
#   bramki_tri_o[27:0]   -> Zmod A  (wyjścia bramek kluczy cewek)
#   czujniki_tri_i[27:0] <- Zmod B  (wejścia czujników pozycji)
#   operator_tri_i[3:0]  <- Pmod A  (START, ESTOP_OK, DIAG, FAULT)
#   ster_tri_o[6:0]      -> nastawa prądu (Pmod B0), LED RGB LD0 (1-3),
#                           blokada buforów C2P (4), CDI ARM/FIRE (Pmod B1/B2)

# --- zegar zewnętrzny PL 125 MHz (opcjonalny; PS dostarcza FCLK) ---
# set_property -dict { PACKAGE_PIN D18 IOSTANDARD LVCMOS33 } [get_ports { clk125 }]
# create_clock -period 8.000 -name clk125 [get_ports { clk125 }]

# --- przyciski użytkownika (aktywne w stanie wysokim) ---
set_property -dict { PACKAGE_PIN D20 IOSTANDARD LVCMOS33 } [get_ports { btn0 }]
set_property -dict { PACKAGE_PIN D19 IOSTANDARD LVCMOS33 } [get_ports { btn1 }]

# --- dioda RGB LD0 (sygnalizacja stanu maszyny stanów) ---
set_property -dict { PACKAGE_PIN B17 IOSTANDARD LVCMOS33 } [get_ports { ster_tri_o[1] }]  ;# R
set_property -dict { PACKAGE_PIN B16 IOSTANDARD LVCMOS33 } [get_ports { ster_tri_o[2] }]  ;# G
set_property -dict { PACKAGE_PIN A17 IOSTANDARD LVCMOS33 } [get_ports { ster_tri_o[3] }]  ;# B

# --- Pmod B pin 0: globalna nastawa prądu regulatorów (0=trzymanie, 1=impuls)
# Pin wg Eclypse-Z7-Master.xdc (sekcja Pmod B) - uzupełnić:
# set_property -dict { PACKAGE_PIN <PIN> IOSTANDARD LVCMOS33 } [get_ports { ster_tri_o[0] }]

# --- Pmod B pin 1/2: sterowanie banku CDI (boost cewek 27/28, elektryka.md §3.1)
# ster_tri_o[5] = CDI ARM (bank uzbrojony), ster_tri_o[6] = CDI FIRE (kopnięcie).
# UWAGA: blok axi_gpio_ster trzeba poszerzyć z 5 do 7 wyjść (patrz README.md).
# Piny wg Eclypse-Z7-Master.xdc (sekcja Pmod B) - uzupełnić:
# set_property -dict { PACKAGE_PIN <PIN> IOSTANDARD LVCMOS33 } [get_ports { ster_tri_o[5] }]  ;# CDI ARM
# set_property -dict { PACKAGE_PIN <PIN> IOSTANDARD LVCMOS33 } [get_ports { ster_tri_o[6] }]  ;# CDI FIRE

# --- Zmod A, linia zegarowa C2P (carrier->pod): BLOKADA buforów poda A ---
# ster_tri_o[4] = 1 -> /OE buforów wysokie -> wyjścia bramek w Hi-Z
# (pull-downy na podzie trzymają 0). Pin C2P_CLK_P portu A wg master XDC:
# set_property -dict { PACKAGE_PIN <PIN> IOSTANDARD LVCMOS33 } [get_ports { ster_tri_o[4] }]

# --- Pmod A: wejścia operatorskie (5V tolerant na płycie) ---
# Piny wg Eclypse-Z7-Master.xdc (sekcja Pmod A) - uzupełnić:
# set_property -dict { PACKAGE_PIN <PIN> IOSTANDARD LVCMOS33 } [get_ports { operator_tri_i[0] }] ;# START
# set_property -dict { PACKAGE_PIN <PIN> IOSTANDARD LVCMOS33 } [get_ports { operator_tri_i[1] }] ;# ESTOP_OK
# set_property -dict { PACKAGE_PIN <PIN> IOSTANDARD LVCMOS33 } [get_ports { operator_tri_i[2] }] ;# DIAG
# set_property -dict { PACKAGE_PIN <PIN> IOSTANDARD LVCMOS33 } [get_ports { operator_tri_i[3] }] ;# FAULT

# --- Zmod A: 28 wyjść bramek (VIO 3,3 V ustawiane przez SmartVIO/DNA) ---
# Skopiować 28 linii z Eclypse-Z7-Master.xdc, przypisując kolejno do
# bramki_tri_o[0] ... bramki_tri_o[27]. IOSTANDARD wg napięcia VADJA.

# --- TYLKO KOMPILACJA STOLOWA (TRYB_STOLOWY=1, patrz testowanie-elektroniki-sterujacej.md) ---
# Ring WS2812 przez breakout SZG-BRK-STD w porcie Zmod A: dane ringu
# nadaje SPI0 z PS (przez EMIO), pin = linia S0 portu Zmod A.
# W projekcie stolowym linia S0 NIE jest podpieta do bramki_tri_o[0],
# tylko do emio_spi0_mo (MOSI); pin wg Eclypse-Z7-Master.xdc:
# set_property -dict { PACKAGE_PIN <PIN_S0_ZMOD_A> IOSTANDARD LVCMOS33 } [get_ports { ws2812_do }]
# Wejscia operatorskie na Pmod A: na stole dodac wewnetrzne pull-downy
# (przyciski podaja 3,3 V, rozwarte = musza czytac 0):
# set_property PULLTYPE PULLDOWN [get_ports { operator_tri_i[*] }]

# --- Zmod B: 28 wejść czujników ---
# Skopiować 28 linii z Eclypse-Z7-Master.xdc, przypisując kolejno do
# czujniki_tri_i[0] ... czujniki_tri_i[27]. IOSTANDARD wg napięcia VADJB.
