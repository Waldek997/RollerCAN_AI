# HARDWARE — RollerCAN (NUCLEO-H743ZI2 + M5Stack RollerCAN Lite)

> Sprzęt i platforma TEGO projektu. Czytaj przed każdą zmianą zegarów, pinów lub peryferiów i przed pisaniem kodu, który dotyka sprzętu.
> Poprawiaj po każdej zmianie w `.ioc`, płytce lub podłączeniach. W nowym projekcie podmień ten plik w całości.
> Oznaczenia: [WYCZYTANE: źródło], [POTWIERDZONE: autor], [ZGADUJĘ], [NIEZNANE].

## Platforma

| Pozycja | Wartość | Status |
|---|---|---|
| MCU | STM32H743ZIT6, LQFP144, Cortex-M7 | [WYCZYTANE: `.ioc`] |
| Płytka | NUCLEO-H743ZI2, rewizja nieznana | [WYCZYTANE: `.ioc`], rewizja [NIEZNANE] |
| CubeMX / pakiet FW | 6.15.0 / STM32Cube FW_H7 V1.12.1 | [WYCZYTANE: `.ioc`] |
| HAL | STM32H7xx HAL 1.11.5, bez LL | [WYCZYTANE: `stm32h7xx_hal.c`] |
| IDE / budowanie | STM32CubeIDE, managed build | [WYCZYTANE: `.cproject`] |
| Toolchain | GNU Tools for STM32 13.3.rel1, `-std=gnu11`, `--specs=nano.specs` | [WYCZYTANE: `Debug/makefile`] |
| FPU | `fpv5-d16`, `-mfloat-abi=hard` | [WYCZYTANE: `.cproject`] |
| Konfiguracje | Debug: `-O0 -g3 -DDEBUG`; Release: `-Os -g0` | [WYCZYTANE: `.cproject`] |
| Heap / Stack | 0x200 / 0x400 | [WYCZYTANE: `.ioc`] |
| RTOS | brak | [WYCZYTANE: kod] |

## Zegary

| Pozycja | Wartość | Status |
|---|---|---|
| Zasilanie rdzenia | LDO, VOS3, `FLASH_LATENCY_1` | [WYCZYTANE: `main.c`] |
| SYSCLK, AHB, APBx | HSI 64 MHz, dzielniki 1 | [WYCZYTANE: `main.c`, `.ioc`] |
| PLL1 | źródło CSI 4 MHz, M=1, N=42 (VCO 168 MHz), P=R=84 MHz (nieużywane), **Q=21 MHz → FDCAN** | [WYCZYTANE: `main.c`, `.ioc`] |
| HSE / LSE | piny przypisane (PH0/PH1, PC14/PC15), oscylatory wyłączone | [WYCZYTANE: `.ioc`, `main.c`] |
| HSE 8 MHz z MCO ST-LINK | prawdopodobnie dostępne | [ZGADUJĘ — autor: „chyba tak”] |
| SysTick | 1 ms (HAL tick) | [WYCZYTANE: `.ioc`] |

## Peryferia i piny

| Pin | Funkcja | Użycie | Status |
|---|---|---|---|
| PB8 (Arduino D15) | FDCAN1_RX, AF9 | CAN do RollerCAN | [WYCZYTANE: `.ioc`] |
| PB9 (Arduino D14) | FDCAN1_TX, AF9 | CAN do RollerCAN | [WYCZYTANE: `.ioc`] |
| PB0 | LD1, zielona | nieużywana | [POTWIERDZONE] |
| PE1 | LD2, żółta | nieużywana | [POTWIERDZONE] |
| PB14 | LD3, czerwona | nieużywana; przewidziana jako dioda błędu | [POTWIERDZONE] / dioda błędu [ZGADUJĘ] |
| PC13 | B1, przycisk | nieużywany | [POTWIERDZONE] |
| PD8 / PD9 | USART3 TX/RX (VCP ST-LINK), tylko piny w AF7 | nieużywany, USART3 nie jest inicjalizowany | [POTWIERDZONE] |
| PA13 / PA14 | SWDIO / SWCLK | debug | [WYCZYTANE: `.ioc`] |

**FDCAN1** [WYCZYTANE: `.ioc`, `fdcan.c`, `main.c`]
- Classic CAN, **500 kbit/s**: prescaler 1, Seg1 32, Seg2 9, **SJW 9** → 42 tq, punkt próbkowania ≈ 79% (tolerancja zegara ≈ 0,8%; przy SJW 1 było ≈ 0,12%).
- ID 29-bit. Filtry: 1 std (nieużywany) / **4 ext**, każdy porównuje bity 0–7 ID: 0 = odpowiedzi discovery (`0xFE`), 1 = ramki statusu (ID hosta `0x00`), 2–3 = odpowiedzi na odczyt (ID silnika, dodawane przez `RollerCAN_Init`). **Filtr globalny odrzuca resztę** (`RollerCAN_Port_Init`).
- RX FIFO0: **8**, TX FIFO: **8**, `AutoRetransmission = ENABLE`.
- Przerwanie FDCAN1_IT0, priorytet 0. Notyfikacje: RX FIFO0 new message, bus-off. Callbacki HAL w `Core/Src/RollerCAN_Port.c`.
- Zmiany z 2026-11-19 wpisane ręcznie w `.ioc` i `fdcan.c` — przy najbliższym otwarciu w CubeMX sprawdzić, czy wartości się zgadzają. [POTWIERDZONE: kompilacja; na sprzęcie NIEZNANE]

Moduły HAL I2C, TIM, DMA i MDMA są kompilowane, ale nieużywane (preset płytki) [WYCZYTANE: `.mxproject`].

## Podłączenia zewnętrzne

| Element | Opis | Status |
|---|---|---|
| Nakładka CAN | RS485 CAN Shield (format Arduino), na złączach Zio Nucleo | [POTWIERDZONE] |
| Producent / transceiver | Waveshare, SN65HVD230 zasilany 3,3 V | [ZGADUJĘ] |
| Część RS485 nakładki | nieużywana, piny nieznane | [NIEZNANE] |
| Terminacja 120 Ω | w nakładce i w RollerCAN | [POTWIERDZONE] |
| Urządzenie | M5Stack RollerCAN Lite (U188-Lite), firmware nieznany | [POTWIERDZONE], firmware [NIEZNANE] |
| ID CAN urządzenia | `0xA8` | [POTWIERDZONE] |
| Prędkość CAN w urządzeniu | 500 kbit/s; autor kiedyś ją zmieniał, a działanie potwierdza ten kod | [POTWIERDZONE] |
| Inne urządzenia na magistrali | brak | [POTWIERDZONE] |
| Dokumentacja urządzenia | https://docs.m5stack.com/en/unit/Unit-Rollercan%20lite | [WYCZYTANE: notatka projektu] |
| Firmware urządzenia (źródła) | https://github.com/m5stack/M5Unit-RollerCAN-Internal-FW | [WYCZYTANE: notatka projektu] |

## Zasilanie

| Element | Opis | Status |
|---|---|---|
| RollerCAN Lite | 15 V z powerbanka przez moduł USB-C (wyzwalacz PD) | [POTWIERDZONE] |
| Nucleo | USB ST-LINK | [ZGADUJĘ] |
| Nakładka CAN | z Nucleo | [NIEZNANE] |
| Wspólna masa | GND RollerCAN połączone z GND nakładki | [POTWIERDZONE] |

## Stan niezgodny z zasadami (do poprawy przy najbliższej zmianie konfiguracji)

- FDCAN jest taktowany z CSI, który jest mało dokładny dla CAN. Gdy potwierdzisz HSE, przełącz PLL1 na HSE.
- Port CAN leży w `Core/Src/RollerCAN_Port.c`, a STRUKTURA.md każe `App/Src` — do przeniesienia razem z dodaniem `App/` do ścieżek budowania.

## Protokół RollerCAN

Według protokołu M5Stack Unit RollerCAN V3.1 (firmware V3, https://github.com/m5stack/M5Unit-RollerCAN-Internal-FW/tree/main/protocol) [WYCZYTANE: dokument protokołu]; dokument nie wymienia wersji Lite:
- ID: bity 24–28 komenda, 16–23 parametr komendy, 8–15 i 0–7 — role zależą od typu ramki.
- Odpowiedź na odczyt (`0x11`): bity 8–15 ID hosta, 0–7 ID silnika. Zapis (`0x12`) potwierdza ramka statusu (`0x02`): bity 8–15 ID silnika, 0–7 ID hosta, bity 16–23 stan / tryb / błędy; nie ma osobnego bitu „zapis udany”.
- Odpowiedź discovery (`0x00`): bity 8–15 ID silnika, 0–7 `0xFE` (adres rozgłoszeniowy).
- Skale: prędkość ×100 rpm, pozycja ×100°, prąd ×100 mA (zakres ±1200 mA), napięcie ×100 V, temperatura w °C, Kp i Kd = raw / 100000, Ki = raw / 10000000.

## Do weryfikacji na urządzeniu (Lite)

- Skale PID i prądu z protokołu V3.1 — zapis i odczyt zwrotny. Stary kod mnożył Kp i Kd ×1000, Ki ×100000; przykład w `main.c` wysyła te same surowe wartości co wcześniej.
- Czy indeks `0x7004` (`ROLLERCAN_SWITCH_ON_OFF`) istnieje w RollerCAN Lite.
- Odzyskiwanie po bus-off (`CCCR.INIT`) i porzucanie zablokowanej kolejki TX — napisane, nie sprawdzone na magistrali.
