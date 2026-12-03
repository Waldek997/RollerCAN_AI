# STRUKTURA — foldery, pliki, budowanie

> Gdzie co leży: kod generowany, drivery, aplikacja, kod przejęty, repozytorium.
> Czytaj przed dodaniem nowego pliku lub modułu i przed zmianą konfiguracji budowania.
> Poprawiaj, gdy zmienisz układ projektu.

## Układ katalogów

- Kod wygenerowany przez CubeMX zostawiaj w `Core/`. Dopisuj w nim kod tylko między `USER CODE BEGIN` a `USER CODE END`.
  `/* USER CODE BEGIN 2 */ ... /* USER CODE END 2 */`
- Każdy driver urządzenia lub biblioteka wielokrotnego użytku dostaje własny katalog w `Lib/`, z podkatalogami `Inc` i `Src`.
  `Lib/RollerCAN/Inc/RollerCAN.h`, `Lib/RollerCAN/Inc/RollerCAN_Def.h`, `Lib/RollerCAN/Src/RollerCAN.c`
- Logikę aplikacji i kod łączący moduły z HAL umieszczaj w `App/`, z podkatalogami `Inc` i `Src`.
  `App/Src/RollerCAN_Port.c`
- Każdy nowy katalog z `Inc` dodawaj do ścieżek include w STM32CubeIDE, w obu konfiguracjach (Debug i Release).
  `../Lib/RollerCAN/Inc`, `../App/Inc`

## main.c

- W `main.c` trzymaj tylko inicjalizację i superpętlę.
  `RollerCAN_Init(...)` w USER CODE 2, wywołania modułów w USER CODE WHILE
- Callbacki HAL i implementacje callbacków modułów umieszczaj w pliku portu `App/Src/Modul_Port.c`, nigdy w `main.c`.
  `HAL_FDCAN_RxFifo0Callback()` i `RollerCAN_SendCallback()` w `App/Src/RollerCAN_Port.c`

## Kod przejęty

- Kod przejęty (przykłady ST, GitHub, fora) może leżeć w dowolnym katalogu, ale zawsze z komentarzem o źródle nad fragmentem albo w nagłówku pliku.
  `// Source: STM32CubeH7 FDCAN_Classic_Frame_Networking example`

## Budowanie i repozytorium

- Utrzymuj dwie konfiguracje STM32CubeIDE: Debug (`-O0 -g3`, `DEBUG` zdefiniowane) i Release (`-Os`).
- Trzymaj każdy projekt w repozytorium git z `.gitignore`, który pomija `Debug/`, `Release/`, `.settings/`, `*.launch`, artefakty kompilacji (`*.o *.d *.lst *.map *.elf *.hex *.bin`) i pliki systemowe.
  `git init` przy zakładaniu projektu
- Opisuj projekt w `README.md` po polsku: co robi, na jakim sprzęcie i link do dokumentacji urządzenia.
  `https://docs.m5stack.com/en/unit/Unit-RollerCAN`
