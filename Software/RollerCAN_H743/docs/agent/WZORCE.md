# WZORCE — budowa modułów i driverów

> Jak składać moduł: uchwyt, inicjalizacja, dostęp do sprzętu, zapytanie i odpowiedź, zwracanie błędów, jednostki.
> Czytaj przed napisaniem nowego modułu lub drivera urządzenia i przed zmianą API istniejącego.
> Poprawiaj, gdy zmienisz sposób budowania modułów. Wygląd kodu jest w STYL.md, a przerwania i czas w EMBEDDED.md.

## Moduł jako uchwyt

- Trzymaj cały stan modułu w strukturze `Modul_t`. Przekazuj ją przez wskaźnik jako pierwszy argument każdej funkcji publicznej.
  `RollerCAN_Status RollerCAN_SetSpeed(RollerCAN_t* R, float Speed);`
- Startuj moduł funkcją `Modul_Init()`. Dostaje ona uchwyt, adres urządzenia i callbacki, a zwraca `Modul_Status`.
  `RollerCAN_Status RollerCAN_Init(RollerCAN_t* R, uint8_t CanId, RollerCAN_SendCallback SendCallback, RollerCAN_FilterCallback FilterCallback);`
- Trzymaj stałe protokołu (komendy, indeksy, rejestry) w `Modul_Def.h` i dołączaj go tylko w `.c` modułu.
  `#define ROLLERCAN_WRITE_CMD (0x12)` w `RollerCAN_Def.h`
- Buduj warstwy wewnątrz modułu: `static` wysłanie ramki, nad nim `static` odczyt i zapis parametru, nad nimi funkcje publiczne.
  `RollerCAN_SetSpeed()` → `RollerCAN_SetParameter()` → `RollerCAN_SendFrame()`
- Udostępniaj funkcje wejściowe dla zdarzeń sprzętowych. Pliki portu wołają je z callbacków HAL.
  `RollerCAN_ReadFrame(R, Identifier, Data, Length);`, `RollerCAN_TxComplete(R);`

## Dostęp do sprzętu

- Dołączaj `main.h` i wołaj HAL bezpośrednio tam, gdzie nie ma wyboru peryferium.
  `uint32_t start = HAL_GetTick();`
- Wstrzykuj callbackiem tylko to, co zależy od wybranego peryferium: wysłanie ramki, ustawienie filtra, wybór magistrali.
  `R->SendCallback(id, data);`
- Deklaruj typ każdego callbacku przez `typedef` w `.h` modułu i nigdy nie przekazuj go jako `void*`.
  `typedef void (*RollerCAN_SendCallback)(uint32_t Id, const uint8_t* Data);`

## Zapytanie i odpowiedź (asynchronicznie)

- Rozdzielaj odczyt na `Modul_RequestX()` i `Modul_GetX()`. Request wysyła zapytanie i od razu wraca. Get zwraca ostatnią odebraną wartość.
  ```c
  RollerCAN_RequestTemp(&RollerCAN);
  // later, in the main loop
  if(RollerCAN.DataReady == true)
  {
  	temp = RollerCAN_GetTemp(&RollerCAN);
  }
  ```
- Zapamiętuj w uchwycie, na co czekasz. Odpowiedź przyjmuj tylko wtedy, gdy zgadzają się typ ramki i indeks.
  `R->PendingIndex = ROLLERCAN_TEMP;` → w `ReadFrame`: `if(index == R->PendingIndex)`
- Gdy aplikacja chce reakcji zamiast odpytywania, daj opcjonalny callback odbioru danych w uchwycie.
  `R->DataCallback(R, ROLLERCAN_TEMP);`

## Wyniki i błędy

- Funkcje `Set…`, `Request…` i sterujące zwracają `Modul_Status`.
  `RollerCAN_Status RollerCAN_SetMode(RollerCAN_t* R, RollerCAN_Mode Mode);`
- Funkcje `Get…` zwracają wartość, a błąd zapisują w polu `R->LastError`.
  `float RollerCAN_GetTemp(RollerCAN_t* R); // on error: returns 0.0f, sets R->LastError`
- Definiuj w `Modul_Status` konkretne kody błędów, a `OK` zawsze ma wartość 0.
  `ROLLERCAN_OK = 0, ROLLERCAN_ERROR, ROLLERCAN_BUSY, ROLLERCAN_TIMEOUT`
- Na początku każdej funkcji publicznej sprawdzaj wskaźniki i przy NULL zwracaj błąd (w `Get…` zwracaj 0).
  ```c
  if(R == NULL)
  {
  	return ROLLERCAN_ERROR;
  }
  ```
- Sprawdzaj wynik każdego wywołania HAL i każdego `Modul_Init()`.
  ```c
  if(HAL_FDCAN_Start(&hfdcan1) != HAL_OK)
  {
  	Error_Handler();
  }
  ```
- Błąd przy inicjalizacji kończ `Error_Handler()`. Błąd w czasie pracy zgłaszaj przez `Status` i licznik `ErrorCount`, zapal diodę błędu i nigdy nie zatrzymuj programu.
  `R->ErrorCount++; HAL_GPIO_WritePin(LED_ERROR_GPIO_Port, LED_ERROR_Pin, GPIO_PIN_SET);`

## Znaczenie funkcji API

- Funkcja robi tylko to, co mówi jej nazwa. Nigdy nie zmieniaj po cichu trybu ani stanu urządzenia. Zmianę trybu woła aplikacja.
  `RollerCAN_SetMode(&RollerCAN, ROLLERCAN_MODE_ENCODER);` przed `RollerCAN_RequestEncoder()`, a nie wewnątrz niego
- Przyjmuj i zwracaj wartości w jednostkach fizycznych jako `float`. Konwertuj do formatu protokołu tylko w module, zawsze w obie strony tym samym współczynnikiem.
  `Set: raw = (int32_t)(Speed * 100.0f);`  `Get: return (float)raw / 100.0f;`

## Stałe

- Dawaj `#define` każdemu timeoutowi i ustawieniu modułu w jego `.h`.
  `#define ROLLERCAN_INIT_TIMEOUT_MS (10)`
- Współczynniki skali możesz wpisać w kodzie, ale z komentarzem o jednostce.
  `raw = (int32_t)(Speed * 100.0f); // protocol: 0.01 RPM`

## Ramki protokołu

- Opisuj układ ramek i identyfikatorów unią z bitfieldami i polem `Raw`. Zakładamy GCC na ARM, little-endian.
  ```c
  typedef union
  {
  	struct
  	{
  		uint32_t NodeId : 8;  // bits 0-7
  		uint32_t Option : 8;  // bits 8-15
  		uint32_t CmdPara : 8; // bits 16-23
  		uint32_t CmdId : 5;   // bits 24-28
  	} __attribute__((packed));
  	uint32_t Raw;
  }RollerCAN_ID_t;
  ```
