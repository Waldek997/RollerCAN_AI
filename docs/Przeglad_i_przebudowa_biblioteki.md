# Przegląd i przebudowa biblioteki RollerCAN

> [!NOTE]
> **Źródło**
> Przegląd kodu i przebudowa zrobione przez Claude 2026-11-19 na prośbę autora, według jego zasad z `Software/RollerCAN_H743/docs/agent/` (WZORCE, EMBEDDED, STYL). Protokół: M5Stack Unit RollerCAN CAN protocol V3.1 z [repozytorium M5Stack](https://github.com/m5stack/M5Unit-RollerCAN-Internal-FW/tree/main/protocol) — dokument nie wymienia wersji Lite. Kod **skompilowany i zlinkowany** (GCC 13.3 z CubeIDE, bez ostrzeżeń przy `-Wall -Wextra -Wconversion`), **nie sprawdzony na płytce**. Biblioteka trafiła potem do projektu ECU (osobny projekt autora).

## Błędy w starej wersji

| # | Problem | Skutek | Stan |
|---|---|---|---|
| 1 | `Read…` wysyła zapytanie i od razu sprawdza `data_ready` | zwraca 0 albo wynik **poprzedniego** zapytania (w `main.c` prąd i prędkość zamieniały się miejscami) | poprawione: `Request` + `Get` |
| 2 | jedno `LastValue` / `data_ready` dla wszystkich parametrów, bez sprawdzania indeksu | każda ramka nadpisuje każdą | poprawione: osobna wartość i flaga na parametr |
| 3 | brak `case` dla `0x7016` w `ReadFrame` | `ReadPositionMotor` nigdy nie dostawał odpowiedzi | poprawione: tablica indeksów |
| 4 | `uint32_t` dla wartości ze znakiem | pozycja −5 → ok. 42 949 667; nie da się zadać wartości ujemnej | poprawione: `int32_t`, API w `float` |
| 5 | niesymetryczne i niezgodne z protokołem skale (PID, prąd), dzielenie całkowite | złe wartości, obcinanie ułamków | poprawione według protokołu V3.1 — **do sprawdzenia na Lite** |
| 6 | wspólny bufor `R->Data` do nadawania i odbioru | przerwanie mogło zepsuć wysyłaną komendę | poprawione: bufor TX na stosie |
| 7 | ukryte zmiany trybu (`ReadActualEncoder` → tryb enkodera, `StartStop` → prędkość, LED → RGB) | odczyt enkodera wyłączał regulację pozycji | usunięte, tryb ustawia aplikacja |
| 8 | wysyłanie czeka do 10 ms, potem **po cichu porzuca** ramkę; Init czeka 10 ms | blokowanie pętli | poprawione: `BUSY`, nic nie czeka |
| 9 | `TxFifoEmptyCallback` budzi tylko `&RollerCAN` | drugi węzeł po pierwszej ramce nie wysyła już nic | poprawione: sprawdzanie wolnego miejsca w FIFO |
| 10 | ignorowany wynik `AddMessageToTxFifoQ` | cicha strata ramek | poprawione |
| 11 | `Error_Handler()` w przerwaniu odbioru | jeden błąd zatrzymuje program | poprawione: licznik błędów |
| 12 | FIFO RX = 1, przerwanie czyta jedną ramkę | gubienie ramek | poprawione: FIFO 8, pętla do opróżnienia |
| 13 | brak `volatile` na polach z przerwania | działało przypadkiem | poprawione |
| 14 | ignorowany wynik `RollerCAN_Init`; po porażce filtr zostaje na `0xFE` | biblioteka „głucha” | poprawione: discovery ponawiane w `Process` |
| 15 | brak sprawdzania typu ID i ramki, zakomentowane sprawdzenie NULL | parsowanie obcych ramek | poprawione |
| 16 | brak filtra globalnego | filtr sprzętowy nic nie filtrował | poprawione: reszta odrzucana |
| 17 | jeden filtr (indeks 0) nadpisywany przy każdym Init | przy kilku węzłach odbiera tylko ostatni | poprawione: filtr na węzeł |
| 18 | `AutoRetransmission = DISABLE` | przegrany arbitraż = zgubiona komenda | poprawione |
| 19 | zegar FDCAN z CSI, SJW 1 (tolerancja ≈ 0,12%) | ryzyko błędów przy zmianie temperatury | SJW 9 (≈ 0,8%); **przejście na HSE — do zrobienia** |
| 20 | pętla odpytuje bez przerwy | 100% obciążenia magistrali | poprawione: odpytywanie co zadany czas |

## Jak działa nowa wersja

```text
pętla główna                           przerwanie FDCAN (RX)
────────────                           ─────────────────────
RollerCAN_Port_Process()               HAL_FDCAN_RxFifo0Callback()
RollerCAN_Process(&R)                    opróżnia FIFO, dla każdej ramki:
  discovery / timeouty / odpytywanie     RollerCAN_ReadFrame(&R, Id, Data)
RollerCAN_Set…() → OK albo BUSY            zapisuje wartość parametru + flagę
if(RollerCAN_IsUpdated(&R, P) == true)
  x = RollerCAN_Get…(&R)
```

- **Nic nie czeka.** Wysłanie zwraca `BUSY`, gdy FIFO TX jest pełne — aplikacja próbuje w następnym obiegu.
- **Odczyt w dwóch krokach:** `RollerCAN_Request(R, ROLLERCAN_PARAM_…)` albo `RollerCAN_SetPoll(R, Param, ms)`, potem `RollerCAN_IsUpdated()` i `RollerCAN_Get…()` w jednostkach fizycznych.
- **Init bez czekania:** wysyła discovery; `RollerCAN_Process()` ponawia je co 100 ms, aż silnik odpowie (`RollerCAN_IsReady()`). Po 5 timeoutach z rzędu silnik uznawany jest za zgubiony i szukany od nowa — aplikacja konfiguruje go wtedy ponownie (ustawienia silnika są tylko w RAM).
- **Ramki według protokołu V3.1:** odpowiedź na odczyt ma ID silnika w bitach 0–7; zapis potwierdza ramka statusu z ID silnika w bitach 8–15 i ID hosta w bitach 0–7 (z niej błędy: przepięcie, utknięcie, poza zakresem pozycji — `RollerCAN_GetFaults()`).
- **Filtry:** 0 — odpowiedzi discovery (`0xFE`), 1 — ramki statusu (ID hosta), 2+ — po jednym na silnik; filtr globalny odrzuca resztę.
- **Port** (`RollerCAN_Port.c`): wysyłanie, filtry, rozdawanie ramek kilku silnikom, odzyskiwanie po bus-off, porzucenie kolejki TX, gdy nikt nie potwierdza ramek przez 50 ms.

## Stare → nowe API

| Było | Jest |
|---|---|
| `RollerCAN_Init(R, id, void*, void*)` — blokujące | `RollerCAN_Init(R, id, RollerCAN_Port_Send, RollerCAN_Port_AddFilter)` + `RollerCAN_Process(R)` w pętli |
| `x = RollerCAN_ReadActualSpeed(R)` | `RollerCAN_SetPoll(R, ROLLERCAN_PARAM_ACTUAL_SPEED, 20)` raz, potem `RollerCAN_IsUpdated()` + `RollerCAN_GetActualSpeed()` |
| `Set…(R, uint32_t)` bez wyniku | `Set…(R, float)` w rpm / ° / mA, zwraca `RollerCAN_Status` |
| `ROLLER_MODE_…`, `roller_mode_t` | `ROLLERCAN_MODE_…`, `RollerCAN_Mode` |
| `RollerCAN_ReadActualEncoder()` (zmieniał tryb) | `RollerCAN_SetMode(R, ROLLERCAN_MODE_ENCODER)` sam, potem `Request` / `RollerCAN_GetEncoder()` |
| `Set_RGB_Mode`, `SetBrightessLED` | `RollerCAN_SetMode_RGB(R, bool)`, `RollerCAN_SetBrightnessLED()` |
| `RollerCAN_TxComplete()`, `HAL_FDCAN_TxFifoEmptyCallback` w `main.c` | usunięte |
| callbacki HAL w `main.c` | w `RollerCAN_Port.c` |

Przykład konfiguracji krok po kroku bez czekania jest w `main.c` (`Main_ConfigureRoller()`): jedna komenda na obieg pętli, `BUSY` = ten sam krok jeszcze raz.

## Do sprawdzenia na płytce

- [ ] Discovery i odczyt prędkości / prądu (w debuggerze `DbgSpeed`, `DbgCurrent`).
- [ ] Skale PID i prądu z protokołu V3.1 na Lite: zapis i odczyt zwrotny. Przykład w `main.c` wysyła **te same surowe wartości** co stara wersja (2 / 200 / 2), więc silnik zachowa się tak samo jak wcześniej.
- [ ] Czy indeks `0x7004` (`RollerCAN_StartStop`) istnieje w Lite.
- [ ] Odłączenie zasilania RollerCAN w czasie pracy → po ~100 ms `RollerCAN_IsReady() == false`, po włączeniu sam wraca i jest konfigurowany od nowa.
- [ ] Otworzyć `.ioc` w CubeMX i sprawdzić FDCAN: retransmisja, SJW 9, FIFO 8 / 8, 4 filtry ext (wpisane ręcznie).
- [ ] Zegar FDCAN z HSE zamiast CSI.
- [ ] Przenieść `RollerCAN_Port.c` do `App/Src` i bibliotekę do `Lib/RollerCAN/` (STRUKTURA.md) — razem ze ścieżkami budowania; w ECU od razu w tym układzie.
