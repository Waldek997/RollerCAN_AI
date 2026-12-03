# RollerCAN_AI – nieblokująca biblioteka C do M5Stack RollerCAN na STM32

Biblioteka w języku C do sterowania silnikiem [M5Stack Unit RollerCAN](https://docs.m5stack.com/en/unit/Unit-RollerCAN)
(testowany egzemplarz: RollerCAN Lite, U188-Lite) po magistrali CAN, uruchomiona na NUCLEO-H743ZI2 (FDCAN1, 500 kbit/s).

> [!NOTE]
> **Wersja przebudowana z pomocą AI (Claude, Anthropic), listopad 2026.**
> Pierwsza, samodzielnie napisana wersja jest w repo [Waldek997/RollerCAN](https://github.com/Waldek997/RollerCAN) i zostaje bez zmian.
> Tutaj jest wersja po przeglądzie kodu i przebudowie według moich zasad pisania kodu
> (`Software/RollerCAN_H743/docs/agent/`). Lista poprawionych błędów i porównanie starego i nowego API:
> [docs/Przeglad_i_przebudowa_biblioteki.md](docs/Przeglad_i_przebudowa_biblioteki.md).
> Kod się kompiluje bez ostrzeżeń (`-Wall -Wextra -Wconversion`), ale ta wersja **nie była sprawdzona na płytce**.
> Dalej biblioteka jest rozwijana w innym moim projekcie, w którym przeszła testy na sprzęcie (discovery, odczyty, tryb pozycji,
> zanik zasilania silnika). Ważny wniosek stamtąd: z zegarem FDCAN z HSE (MCO ST-LINK) silnik nie potwierdzał ramek,
> a na HSI 64 MHz działa.

## Co się zmieniło względem pierwszej wersji

- **Nic nie czeka.** Wysłanie zwraca `ROLLERCAN_BUSY`, gdy kolejka TX jest pełna. `Init` nie blokuje, a discovery ponawia `RollerCAN_Process()`.
- **Odczyt w dwóch krokach:** `RollerCAN_Request()` albo `RollerCAN_SetPoll()`, potem `RollerCAN_IsUpdated()` i `RollerCAN_Get…()`.
  Każdy parametr ma własną wartość i flagę.
- **Jednostki fizyczne** (`float`: rpm, °, mA, V, °C), skale według protokołu M5Stack V3.1, wartości ze znakiem.
- **Port CAN** (`RollerCAN_Port.c`): wysyłanie, filtry sprzętowe na każdy silnik, filtr globalny, kilka silników na magistrali,
  odzyskiwanie po bus-off.
- FDCAN: automatyczna retransmisja, FIFO RX/TX 8, SJW 9.

## Struktura

```
Software/RollerCAN_H743/        projekt STM32CubeIDE (HAL), NUCLEO-H743ZI2
  Core/Inc/RollerCAN.h          API biblioteki
  Core/Inc/RollerCAN_Def.h      stałe protokołu
  Core/Src/RollerCAN.c          biblioteka
  Core/Src/RollerCAN_Port.c     warstwa sprzętowa: FDCAN, filtry, callbacki HAL
  Core/Src/main.c               przykład: konfiguracja silnika krok po kroku bez czekania
  CLAUDE.md, docs/agent/        zasady kodu i opis sprzętu (kontekst dla AI)
docs/                           przegląd kodu i lista zmian
```

## Użycie

```c
static RollerCAN_t R;

// USER CODE 2
RollerCAN_Port_Init();
RollerCAN_Port_AddDevice(&R);    // port hands received frames to this motor
RollerCAN_Init(&R, 0xA8, RollerCAN_Port_Send, RollerCAN_Port_AddFilter);
RollerCAN_SetPoll(&R, ROLLERCAN_PARAM_ACTUAL_SPEED, 20);

// USER CODE WHILE
RollerCAN_Port_Process();
RollerCAN_Process(&R);
if(RollerCAN_IsUpdated(&R, ROLLERCAN_PARAM_ACTUAL_SPEED) == true)
{
	float speed = RollerCAN_GetActualSpeed(&R);
}
```

## Sprzęt

- NUCLEO-H743ZI2 + nakładka CAN (SN65HVD230) na PB8 (RX) / PB9 (TX)
- RollerCAN Lite, ID `0xA8`, zasilanie 15 V (USB-C PD), terminacja 120 Ω po obu stronach
- Szczegóły, zegary i rzeczy do sprawdzenia: `Software/RollerCAN_H743/docs/agent/HARDWARE.md`

## Źródła

- Dokumentacja: https://docs.m5stack.com/en/unit/Unit-Rollercan%20lite
- Firmware i protokół M5Stack: https://github.com/m5stack/M5Unit-RollerCAN-Internal-FW
