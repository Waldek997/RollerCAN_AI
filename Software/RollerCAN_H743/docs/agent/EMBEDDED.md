# EMBEDDED — czas, przerwania, pamięć, liczby

> Zasady pracy w czasie rzeczywistym: superpętla, blokowanie, przerwania, `volatile`, bufory, float, konfiguracja magistral.
> Czytaj przed pisaniem kodu, który czeka na sprzęt, działa w przerwaniu lub dzieli dane z przerwaniem.
> Poprawiaj, gdy zmienisz podejście, np. przejdziesz na RTOS albo DMA.

## Program i czas

- Pisz program jako superpętlę w `main.c` (blok USER CODE WHILE), bez RTOS-a.
  `RollerCAN_RequestTemp(&RollerCAN);` wołane w każdym obiegu pętli
- Blokuj tylko w `Modul_Init()`, zawsze z timeoutem. W czasie pracy żadna funkcja nie czeka.
  ```c
  while(R->InitFlag == false && (HAL_GetTick() - start) < ROLLERCAN_INIT_TIMEOUT_MS)
  {
  }
  ```
- Gdy sprzęt jest zajęty w czasie pracy, wróć z `BUSY` zamiast czekać.
  ```c
  if(R->TxReady == false)
  {
  	return ROLLERCAN_BUSY;
  }
  ```
- Odmierzaj czas przez `HAL_GetTick()` i odejmowanie, nigdy przez porównanie z sumą.
  `if((HAL_GetTick() - start) >= timeout)`

## Przerwania

- W przerwaniu tylko odbierz dane, sparsuj krótką ramkę do pól uchwytu i ustaw flagę.
  `HAL_FDCAN_RxFifo0Callback` → `RollerCAN_ReadFrame()` → `R->DataReady = true;`
- Nigdy nie czekaj w przerwaniu i nigdy nie wołaj z niego `Error_Handler()`. Błąd zlicz i zgłoś flagą.
  `R->ErrorCount++;`
- Oznaczaj `volatile` każde pole i każdą zmienną, którą zapisuje przerwanie.
  `volatile bool DataReady;`, `volatile int32_t LastValue;`
- Nigdy nie dziel bufora między nadawanie a odbiór. Bufor nadawczy twórz lokalnie na stosie, a bufor odbiorczy trzymaj w uchwycie.
  `uint8_t txData[8] = {0};` w funkcji wysyłającej, `volatile uint8_t RxData[4];` w `RollerCAN_t`
- Wyjątek: gdy funkcja wysyłająca wraca przed końcem wysyłki (`HAL_UART_Transmit_IT`, `HAL_UART_Transmit_DMA`, `CDC_Transmit_FS`), trzymaj bufor nadawczy w uchwycie i nie zmieniaj go do końca wysyłki. Przed wpisaniem nowych danych sprawdź, czy poprzednia wysyłka się skończyła: przez własną flagę zerowaną w callbacku końca wysyłki albo przez stan sterownika, jeśli go udostępnia (w USB CDC `TxState` klasy, zerowany też przy ponownej konfiguracji USB). Funkcja, która kopiuje dane od razu (`HAL_FDCAN_AddMessageToTxFifoQ`), dalej dostaje bufor ze stosu.
  `uint8_t TxChunk[LOG_TX_CHUNK_SIZE];` i `volatile bool TxBusy;` w `Log_t`, `TxBusy = false` w `Log_TxComplete()`; w USB CDC: `TxState` czytany w porcie

## Pamięć

- Nigdy nie używaj `malloc` ani `free`. Twórz instancje modułów statycznie.
  `static RollerCAN_t RollerCAN;`

## Liczby zmiennoprzecinkowe

- Używaj tylko `float`, nigdy `double`. Literały pisz zawsze z sufiksem `f`.
  `RollerCAN_SetSpeed_kD(&RollerCAN, 0.002f);`

## Magistrale (CAN)

- Włączaj automatyczną retransmisję.
  `hfdcan1.Init.AutoRetransmission = ENABLE;`
- Wymiaruj FIFO z zapasem: RX co najmniej 8 elementów, TX co najmniej 4.
  `RxFifo0ElmtsNbr = 8`, `TxFifoQueueElmtsNbr = 4`
