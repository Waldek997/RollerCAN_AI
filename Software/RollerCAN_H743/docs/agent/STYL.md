# STYL — nazewnictwo, formatowanie, komentarze

> Jak wygląda kod: nazwy, wcięcia, komentarze, nagłówki plików, include'y, typy całkowite.
> Czytaj przed napisaniem lub zmianą każdego pliku `.c` / `.h`.
> Poprawiaj, gdy zmienisz zdanie co do wyglądu kodu. Zasady budowy modułów są w WZORCE.md.

## Nazwy

- Nazywaj funkcje publiczne `Modul_CzasownikRzecz` w PascalCase. Skrót kończący nazwę oddziel `_`.
  `RollerCAN_SetSpeed_kP()`, `RollerCAN_SetMode_RGB()`, `RollerCAN_ReadTemp()`
- Funkcjom `static` też dawaj prefiks modułu.
  `static void RollerCAN_FlushData(RollerCAN_t* R)`
- Nazywaj typy struktur i unii `Modul_Nazwa_t`. Skróty w nazwie typu pisz wielkimi literami.
  `RollerCAN_t`, `RollerCAN_ID_t`
- Nazywaj typy enum `Modul_Nazwa`, bez `_t`.
  `RollerCAN_Status`, `RollerCAN_Mode`
- Nazywaj wartości enum `MODUL_NAZWA_WARTOSC`, z pełnym prefiksem modułu.
  `ROLLERCAN_MODE_SPEED`, `ROLLERCAN_OK`
- Nazywaj makra i stałe `MODUL_NAZWA` wielkimi literami. Wartość bierz w nawias, hex pisz wielkimi literami.
  `#define ROLLERCAN_SPEED_KP (0x7020)`
- Nazywaj pola struktur w PascalCase, także wskaźniki na funkcje (bez `_t`).
  `R->LastValue`, `R->DataReady`, `R->SendCallback`
- Nazywaj parametry w PascalCase.
  `void RollerCAN_SetSpeed(RollerCAN_t* R, float Speed)`
- Nazywaj zmienne lokalne w camelCase.
  `uint32_t rawSpeed = 0;`
- Nazywaj uchwyt modułu pierwszą wielką literą nazwy modułu. Jeśli w projekcie są dwa moduły na tę samą literę, oba dostają dwie litery.
  `RollerCAN_t* R`; przy RollerCAN + RS485: `RollerCAN_t* Ro`, `RS485_t* Rs`
- Nazywaj zmienne globalne w pliku w PascalCase, a zmienne do podglądu w debuggerze z prefiksem `Dbg` i nazwą treści.
  `static int32_t DbgSpeed;`
- Nazywaj pliki modułu dokładnie jak moduł.
  `RollerCAN.c`, `RollerCAN.h`, `RollerCAN_Def.h`
- Pisz nazwy po angielsku i sprawdzaj pisownię.
  `Brightness`, `Command`, `ADDRESS` (nie `Brightess`, `Comend`, `ADRESS`)

## Formatowanie

- Wcinaj tabem, nigdy spacjami.
- Stawiaj klamry w nowej linii (Allman), także przy `typedef`, `switch` i `else`.
  ```c
  if(R->DataReady == true)
  {
  	value = R->LastValue;
  }
  ```
- Pisz słowo kluczowe bez spacji przed nawiasem: `if(`, `while(`, `for(`, `switch(`.
- Porównuj bool jawnie z `true` / `false`, nigdy przez `!`.
  `if(R->TxReady == false)`
- Pisz zwykłe `else` po warunku na bool, nie `else if` z odwrotnym warunkiem.
  ```c
  if(OnOff == true)
  {
  	RollerCAN_SendCommand(R, ROLLERCAN_ON);
  }
  else
  {
  	RollerCAN_SendCommand(R, ROLLERCAN_OFF);
  }
  ```
- Zamykaj `typedef` bez spacji przed nazwą.
  `}RollerCAN_t;`
- Stawiaj gwiazdkę przy typie.
  `RollerCAN_t* R`, `uint8_t* Data`

## Komentarze

- Pisz komentarze po angielsku, przez `//`. Tłumacz „dlaczego”, a nie „co”.
  `// motor replies on host ID, not on its own ID`
- Nad każdą funkcją publiczną w `.h` napisz jedną linię opisu z jednostkami.
  `// Sets target speed [RPM].`
- Dziel plik na sekcje zwykłym komentarzem, bez bannerów z ukośników.
  `// --- Speed mode ---`
- Zaczynaj każdy plik nagłówkiem z szablonu STM32CubeIDE.
  ```c
  /*
   * RollerCAN.c
   *
   *  Created on: Mar 10, 2026
   *      Author: nicni
   */
  ```
- Używaj include guardów w formacie szablonu STM32CubeIDE.
  `#ifndef INC_ROLLERCAN_H_`

## Include'y

- Każdy `.h` dołącza wszystko, czego sam używa.
  `RollerCAN.h`: `#include <stdint.h>`, `#include <stdbool.h>`
- W `.c` zachowuj kolejność: własny nagłówek, potem nagłówki projektu i HAL, na końcu biblioteki standardowe.
  ```c
  #include "RollerCAN.h"
  #include "RollerCAN_Def.h"
  #include "main.h"
  #include <string.h>
  ```
- Dołączaj biblioteki standardowe zawsze w `< >`.
  `#include <string.h>` (nie `"string.h"`)
- Nie dodawaj `extern "C"`.

## Typy i zmienne

- Używaj typów z `<stdint.h>` i `bool` z `<stdbool.h>`. Nigdy nie używaj gołych `int`, `short`, `long`.
  `uint8_t`, `int32_t`, `bool`
- Używaj `int32_t` dla wartości, które mogą być ujemne, także surowych wartości protokołu.
  `int32_t rawSpeed = (int32_t)(Speed * 100.0f);`
- Zeruj struktury przy deklaracji przez `= {0}`, nigdy `memset`.
  `FDCAN_FilterTypeDef filterConfig = {0};`
- Deklaruj zmienne globalne w pliku jako `static`.
  `static RollerCAN_t RollerCAN;`
- Zmienne do debuggera zamykaj w `#ifdef DEBUG`.
  ```c
  #ifdef DEBUG
  static int32_t DbgSpeed;
  #endif
  ```
