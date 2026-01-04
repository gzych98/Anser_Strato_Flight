# Mobilna stacja meteorologiczna (RS POLSA) 

Repozytorium zawiera firmware na płytkę `Arduino UNO R4` (hardware V1) oraz notatki projektowe do mobilnej stacji pomiarowej dla lotu stratosferycznego.

- [Mobilna stacja meteorologiczna (RS POLSA)](#mobilna-stacja-meteorologiczna-rs-polsa)
  - [Opis](#opis)
    - [Założenia i cele misji](#założenia-i-cele-misji)
    - [Koncepcja realizacji](#koncepcja-realizacji)
  - [Software i hardware](#software-i-hardware)
    - [12-2025 — wydanie użyte w locie](#12-2025--wydanie-użyte-w-locie)
    - [Czujniki i moduły (flight 12-2025)](#czujniki-i-moduły-flight-12-2025)
    - [Biblioteki (Arduino)](#biblioteki-arduino)
    - [Podłączenia (skrót)](#podłączenia-skrót)
  - [Licencja](#licencja)
  - [Szybki start (Arduino IDE)](#szybki-start-arduino-ide)


## Opis

### Założenia i cele misji
Głównym celem misji było zaprojektowanie, zbudowanie i przetestowanie mobilnej stacji meteorologicznej do lotu stratosferycznego, zdolnej do pomiaru temperatury, ciśnienia, wilgotności i promieniowania UV w funkcji wysokości. Po realizacji lotu planowano opracowanie danych i przygotowanie pakietu dydaktycznego dla szkół.

Cele szczegółowe:
- opracowanie architektury systemu pomiarowego,
- implementacja oprogramowania,
- realizacja lotu stratosferycznego,
- opracowanie wyników pomiarów.

### Koncepcja realizacji
Projekt podzielono na trzy etapy:
1. Plan i integracja elektroniki oraz implementacja oprogramowania sterującego.
2. Przygotowanie misji (trajektoria, zgody, checklista), start, monitoring i odzysk gondoli.
3. Analiza danych oraz przygotowanie raportu.

## Software i hardware 

### 12-2025 — wydanie użyte w locie
- Logowanie na kartę SD do `datalog.csv` (CSV, separator `;`) + debug na Serial.
- Odczyt UV (ADC) z wejścia analogowego.
- Odczyt temperatury i wilgotności z SHT31 (I2C, `0x44`).
- Odczyt GPS z NMEA (`$GNRMC`) przez `Serial1` + zapis: fix/lat/lon/UTC.

### Czujniki i moduły (flight 12-2025)
- UV: czujnik analogowy (wejście `A0`).
- SHT31: temperatura i wilgotność (I2C, adres `0x44`).
- GPS: moduł L76X lub kompatybilny (UART `Serial1`, NMEA).
- SD: moduł karty SD po SPI (logowanie danych).

Uwaga: w założeniach misji był także pomiar ciśnienia — w obecnym firmware nie ma jeszcze obsługi czujnika ciśnienia.

### Biblioteki (Arduino)
- `Adafruit SHT31 Library` (oraz zależności, np. `Adafruit BusIO`)
- Biblioteki wbudowane Arduino: `Wire` (I2C), `SPI`, `SD`

### Podłączenia (skrót)
- UV → `A0`
- SHT31 → I2C: `SDA/SCL` (wg pinoutu UNO R4), adres `0x44`
- SD → SPI: `MISO/MOSI/SCK` (wg pinoutu UNO R4), `CS = 10` (konfiguracja w kodzie)
- GPS → `Serial1`: `D0` (RX) / `D1` (TX), `9600`

Szczegóły: format danych: `docs/DATA_FORMAT.md`.

## Licencja
Repo jest prywatne i przeznaczone do użytku naukowego/edukacyjnego w ramach projektu (w tym projekty/granty). Zakazane jest użycie komercyjne i publikacja kodu poza zespołem bez zgody autora. Szczegóły: `LICENSE`.

## Szybki start (Arduino IDE)
1. Otwórz szkic: `2025-12-10__ANSER_v1/2025-12-10__ANSER_v1.ino`
2. Zainstaluj bibliotekę: `Adafruit SHT31 Library`
3. Wybierz płytkę `Arduino UNO R4` (Minima/WiFi), port i wgraj
