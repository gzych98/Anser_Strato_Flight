# Format danych (CSV)

Plik: `datalog.csv`  
Separator: `;`

Nagłówek:
`czas_ms;uv_raw;uv_V;temp_C;wilgotnosc_procent;gps_fix;lat;lon;utc_time`

Znaczenie pól:
- `czas_ms` — `millis()`
- `uv_raw` — surowy odczyt ADC
- `uv_V` — napięcie przeliczone z ADC (wg `ADC_REF_V` i `ADC_RES`)
- `temp_C` — temperatura z SHT31
- `wilgotnosc_procent` — wilgotność z SHT31
- `gps_fix` — `A` (fix) lub `V` (brak fixa), wg `$GNRMC`
- `lat`, `lon` — stopnie dziesiętne (0 gdy brak fixa)
- `utc_time` — czas UTC `hh:mm:ss`

