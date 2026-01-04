#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include <SD.h>
#include <Adafruit_SHT31.h>

// -------------------- UV --------------------
const int   UV_PIN      = A0;
const float ADC_REF_V   = 5.0;    // Zakładane 5V referencji ADC
const int   ADC_RES     = 1023;   // Dla UNO classic; dla UNO R4 można zmienić na 4095

// -------------------- SD --------------------
const int chipSelect = 10;                // USTAW odpowiedni pin CS modułu SD (4 lub 10)
const char *LOG_FILENAME = "datalog.csv";

File myFile;
bool sdOK = false;

const unsigned long LOG_INTERVAL_MS = 1000;  // co ile logujemy (ms)
unsigned long lastLogTime = 0;

// -------------------- SHT3xDIS --------------------
Adafruit_SHT31 sht31 = Adafruit_SHT31();
bool shtOK = false;

// -------------------- GPS L76X --------------------
// Bufor NMEA
char nmeaSentence[100];
int  nmeaIndex = 0;

// Ostatnie poprawne dane GPS
char   lastUtcTime[10] = "00:00:00";
char   lastFixStatus   = 'V';   // 'A' = fix, 'V' = brak fixa
double lastLat         = 0.0;
double lastLon         = 0.0;

// Pomocnicze zmienne do debugowania GPS (opcjonalne)
unsigned long lastGpsPrintMs = 0;
const unsigned long GPS_PRINT_INTERVAL_MS = 1000;

// Proste parsowanie pola NMEA (numerowane od 0)
String getField(const String &s, int fieldIndex) {
  int start = 0;
  int currentField = 0;
  for (int i = 0; i < (int)s.length(); i++) {
    if (s[i] == ',' || s[i] == '*') {
      if (currentField == fieldIndex) {
        return s.substring(start, i);
      }
      currentField++;
      start = i + 1;
    }
  }
  // ostatnie pole
  if (currentField == fieldIndex && start < (int)s.length()) {
    return s.substring(start);
  }
  return "";
}

// Konwersja formatu ddmm.mmmm (np. 5212.3456) + N/S/E/W -> stopnie dziesiętne
double convertDegMinToDecDeg(const String &degMin, const String &dir) {
  if (degMin.length() < 3) return 0.0;

  int dotPos = degMin.indexOf('.');
  if (dotPos < 0) return 0.0;

  int degDigits = (dotPos > 4) ? 3 : 2; // long może mieć 3 cyfry; lat zwykle 2

  double deg = degMin.substring(0, degDigits).toDouble();
  double min = degMin.substring(degDigits).toDouble();

  double decDeg = deg + (min / 60.0);

  if (dir == "S" || dir == "W") {
    decDeg = -decDeg;
  }
  return decDeg;
}

// Obsługa danych z GPS – wywoływana w każdej iteracji loop()
void handleGPS() {
  while (Serial1.available() > 0) {
    char c = Serial1.read();

    if (c == '\r') {
      // ignorujemy CR
      continue;
    }

    if (c == '\n') {
      // Koniec linii – terminujemy i przetwarzamy
      nmeaSentence[nmeaIndex] = '\0';
      String sentence = String(nmeaSentence);
      nmeaIndex = 0;  // reset bufora

      // Interesuje nas tylko $GNRMC
      if (sentence.startsWith("$GNRMC")) {
        // Pola:
        // 0: $GNRMC
        // 1: czas UTC hhmmss.sss
        // 2: status (A=fix, V=brak fixa)
        // 3: lat ddmm.mmmm
        // 4: N/S
        // 5: lon dddmm.mmmm
        // 6: E/W

        String timeUTC = getField(sentence, 1);
        String status  = getField(sentence, 2);
        String latStr  = getField(sentence, 3);
        String latDir  = getField(sentence, 4);
        String lonStr  = getField(sentence, 5);
        String lonDir  = getField(sentence, 6);

        // Formatowanie czasu hhmmss -> hh:mm:ss
        char timeFormatted[10] = "00:00:00";
        if (timeUTC.length() >= 6) {
          int hh = timeUTC.substring(0, 2).toInt();
          int mm = timeUTC.substring(2, 4).toInt();
          int ss = timeUTC.substring(4, 6).toInt();
          sprintf(timeFormatted, "%02d:%02d:%02d", hh, mm, ss);
        }

        double lat = 0.0;
        double lon = 0.0;
        char fixStatusChar = 'V';

        if (status == "A") {
          lat = convertDegMinToDecDeg(latStr, latDir);
          lon = convertDegMinToDecDeg(lonStr, lonDir);
          fixStatusChar = 'A';
        } else {
          fixStatusChar = 'V';
        }

        // Zapisujemy ostatnie poprawne odczyty w zmiennych globalnych
        lastFixStatus = fixStatusChar;
        lastLat       = lat;
        lastLon       = lon;
        strncpy(lastUtcTime, timeFormatted, sizeof(lastUtcTime));
        lastUtcTime[sizeof(lastUtcTime) - 1] = '\0';

        // Opcjonalny debug GPS co 1s
        unsigned long now = millis();
        if (now - lastGpsPrintMs >= GPS_PRINT_INTERVAL_MS) {
          lastGpsPrintMs = now;
          Serial.println("=== GPS UPDATE (GNRMC) ===");
          Serial.print("UTC: ");
          Serial.println(lastUtcTime);
          Serial.print("Fix: ");
          Serial.println(lastFixStatus);
          if (lastFixStatus == 'A') {
            Serial.print("LAT: ");
            Serial.println(lastLat, 7);
            Serial.print("LON: ");
            Serial.println(lastLon, 7);
          } else {
            Serial.println("Brak fixa – LAT/LON = 0.");
          }
          Serial.println("==========================");
        }
      }

    } else {
      // Zbieramy do bufora, pilnujemy rozmiaru
      if (nmeaIndex < (int)sizeof(nmeaSentence) - 1) {
        nmeaSentence[nmeaIndex++] = c;
      } else {
        // Przepełnienie – reset bufora
        nmeaIndex = 0;
      }
    }
  }
}

void setup() {
  Serial.begin(115200);
  // Dla niektórych płytek (np. UNO R4) można chwilę odczekać:
  delay(1000);

  Serial.println();
  Serial.println(F("--- START SYSTEMU: UV + SHT3xDIS + GPS + SD ---"));

  pinMode(UV_PIN, INPUT);

  // ---------- SD ----------
  Serial.print(F("Inicjalizacja karty SD... "));
  if (SD.begin(chipSelect)) {
    sdOK = true;
    Serial.println(F("OK"));

    // Jeśli plik nie istnieje – utwórz go z nagłówkiem
    if (!SD.exists(LOG_FILENAME)) {
      Serial.println(F("Tworzenie nowego pliku CSV z naglowkiem..."));
      myFile = SD.open(LOG_FILENAME, FILE_WRITE);
      if (myFile) {
        // Nagłówek CSV – dopasuj wg potrzeb
        myFile.println(
          "czas_ms;uv_raw;uv_V;temp_C;wilgotnosc_procent;gps_fix;lat;lon;utc_time"
        );
        myFile.close();
        Serial.println(F("Naglowek zapisany."));
      } else {
        Serial.println(F("BLAD: nie mozna otworzyc pliku do zapisu naglowka!"));
        sdOK = false; // skoro nie można było zapisać, traktujemy SD jako niedostępne
      }
    } else {
      Serial.println(F("Plik CSV juz istnieje – dopisywanie danych."));
    }
  } else {
    Serial.println(F("BLAD inicjalizacji SD – logowanie do pliku wylaczone, reszta dziala."));
    sdOK = false;
  }

  // ---------- SHT3xDIS ----------
  Serial.print(F("Inicjalizacja SHT3xDIS (0x44)... "));
  if (sht31.begin(0x44)) {
    shtOK = true;
    Serial.println(F("OK"));
  } else {
    Serial.println(F("BLAD: nie wykryto SHT3xDIS! Temp/Wilgotnosc beda = 0."));
    shtOK = false;
  }

  // ---------- GPS ----------
  Serial.println(F("Inicjalizacja GPS na Serial1 (9600)..."));
  Serial1.begin(9600);

  lastLogTime = millis();

  // Dla czytelności w Serialu:
  Serial.println(F("Kolumny CSV:"));
  Serial.println(F("czas_ms;uv_raw;uv_V;temp_C;wilgotnosc_procent;gps_fix;lat;lon;utc_time"));
  Serial.println(F("--------------------------------------------------------------"));
}

void loop() {
  // ZAWSZE obsługujemy GPS na bieżąco:
  handleGPS();

  unsigned long now = millis();

  // Co LOG_INTERVAL_MS robimy odczyt i logowanie
  if (now - lastLogTime >= LOG_INTERVAL_MS) {
    lastLogTime = now;

    // --------- UV ----------
    int   uvRaw     = analogRead(UV_PIN);
    float uvVoltage = (float)uvRaw * ADC_REF_V / (float)ADC_RES;

    // --------- SHT3xDIS ----------
    float tempC = 0.0;
    float hum   = 0.0;

    if (shtOK) {
      float t = sht31.readTemperature();
      float h = sht31.readHumidity();

      if (!isnan(t) && !isnan(h)) {
        tempC = t;
        hum   = h;
      } else {
        // Błąd odczytu – trzymamy 0 i wypisujemy ostrzeżenie
        Serial.println(F("UWAGA: blad odczytu z SHT3xDIS – wpisuje 0."));
        tempC = 0.0;
        hum   = 0.0;
      }
    } else {
      // SHT3xDIS nie zainicjowany – 0
      tempC = 0.0;
      hum   = 0.0;
    }

    // --------- GPS ----------
    // Używamy ostatnio zaktualizowanych zmiennych globalnych:
    char   fixChar = lastFixStatus; // 'A' lub 'V'
    double lat     = lastLat;
    double lon     = lastLon;
    char   utcBuf[10];
    strncpy(utcBuf, lastUtcTime, sizeof(utcBuf));
    utcBuf[sizeof(utcBuf) - 1] = '\0';

    // --------- Budowa linii CSV ----------
    // Uwaga: String jest ok na start; jak chcesz ultra-stabilnie, można zamienić na sprintf.
    String line = "";
    line.reserve(100);

    line += String(now);           // czas_ms
    line += ";";
    line += String(uvRaw);         // uv_raw
    line += ";";
    line += String(uvVoltage, 3);  // uv_V
    line += ";";
    line += String(tempC, 2);      // temp_C
    line += ";";
    line += String(hum, 2);        // wilgotnosc_procent
    line += ";";
    line += fixChar;               // gps_fix ('A' lub 'V')
    line += ";";
    line += String(lat, 7);        // lat
    line += ";";
    line += String(lon, 7);        // lon
    line += ";";
    line += utcBuf;                // utc_time hh:mm:ss

    // --------- Zapis na SD (jeśli dostępne) ----------
    if (sdOK) {
      myFile = SD.open(LOG_FILENAME, FILE_WRITE);
      if (myFile) {
        myFile.println(line);
        myFile.close();
        Serial.print(F("LOG: "));
        Serial.println(line);
      } else {
        Serial.println(F("BLAD: nie mozna otworzyc pliku CSV do zapisu!"));
        // Nie blokujemy – kolejne próby w następnych cyklach
      }
    } else {
      // SD niedostępne – tylko debug na Serial
      Serial.print(F("LOG (tylko Serial, brak SD): "));
      Serial.println(line);
    }
  }

  // Brak delay() – pełna prędkość, GPS czytany na bieżąco
}
