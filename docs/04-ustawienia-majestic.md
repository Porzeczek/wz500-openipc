# Ustawienia majestic dla WZ500

## Obraz

- Kamera zawieszona do góry nogami: **flip + mirror** (obrót o 180°). Strzałki PTZ
  dostosują się same, nie używaj `panInvert`/`tiltInvert`.
- Profil sensora (ISP/Exposure): zostaw domyślny (`imx335_i2c_5M.ini`, wykrywany sam).
  Niepasujący profil może dać czarny obraz; powrót: `cli -d .isp.sensorConfig`.
- **Iris type: none.** Obiektyw nie ma regulowanej przysłony.

## Dzień / noc (Settings → Day / Night)

| pin | ustawienie |
|---|---|
| 3 | *Night illuminator* (IR) |
| 4 | *White light* |
| 5, 10, 11, 14, 15, 30, 31 | *Don't try this one* |
| cewki IR-cut | **zostaw puste** |

- **Nigdy nie klikaj „Find them for me”**: test pinów 10/11 resetuje kość silników.
- Przełączanie: **według słońca** (wpisz współrzędne) albo godzin. Bez czujnika światła
  przełączanie „z obrazu” w nocy nie wraca pewnie do dnia. Ręczne też działa.
- IR-cut filter: *Follows day/night* (wtyczka i tak przestawia filtr sama).
- Białe światło: **Manual**, jeśli ma być tylko na żądanie
  (z API: `POST /night/white`).

### Regulowany IR (PWM)

- *PWM channel for the IR lamp*: kanał pinu 3 (PWM0). Pad musi mieć funkcję PWM
  (`devmem 0x100C000C` → `0x1001`).
- Różnicy prawie nie widać aż do niskiego maksimum: przy słabszym IR automatyka
  ekspozycji podnosi wzmocnienie sensora, a dopiero przy ~20% obraz zaczyna szumieć.
- Rozsądnie: **maksimum 50–100%** (mniej = mniejszy pobór prądu), **minimum 30–40%**
  (za niskie minimum = szum w nocy). *Clipping backs off at* 2–5%, gdy coś jasnego jest
  blisko kamery.
- Białe światło zostaw bez PWM (`none`), wtedy działa jako włącz/wyłącz.

## Strumienie

Wi-Fi tej kamery realnie przenosi kilkanaście Mbit/s, więc:

```bash
cli -s .video0.bitrate 4096       # główny strumień H.265, 5 MP
cli -s .video0.fps 20             # maks. przy 2592x1944
cli -s .video0.rcMode cbr
```

- Na Wi-Fi każdy klient (przeglądarka, HA, rejestrator) dostaje osobną kopię strumienia.
  Do podglądu używaj strumienia pomocniczego.
- **MJPEG w pełnej rozdzielczości to 20–30 Mbit/s.** Wyłącz, jeśli nikt go nie używa
  (`cli -s .mjpeg.enabled false`). Uwaga: przy wyłączonym `jpeg.enabled` nie działa też
  `/image.jpg` (miniatury w HA): `cli -s .jpeg.enabled true`.
- Mikrofon: `cli -s .audio.enabled false`, jeśli niepotrzebny.

## ONVIF i Home Assistant

- Domyślnie ONVIF sprawdza użytkownika `root` i hasło roota, ale **tylko jako tekst
  jawny (PasswordText)**. Klienci używający digest (Home Assistant, większość
  rejestratorów) potrzebują osobnego hasła:
  ```bash
  cli -s .onvif.username onvif
  cli -s .onvif.password HASLO      # zapisane jawnie w /etc/majestic.yaml
  /etc/init.d/S95majestic restart
  ```
- **Home Assistant dodaje kamerę tylko z profilem H.264.** Najprościej: strumień
  pomocniczy w H.264, główny w H.265:
  ```bash
  cli -s .video1.enabled true
  cli -s .video1.codec h264
  ```
- PTZ i presety w HA: integracja ONVIF, akcja `onvif.ptz` (`move_mode: GotoPreset`).
- Zegar: ustaw strefę czasową i NTP. Różnica > 5 min między kamerą a klientem
  (`wsu:Created drift`) blokuje logowanie WSSE.

## Inne

- Log: mniej szczegółowy `cli -s .system.logLevel info` (inaczej co sekundę
  `set_gpio(4, 0)` przy białym świetle w trybie ręcznym).
- Watchdog majestic: domyślnie 300 s. Krótszy (`watchdog.timeout`) szybciej podnosi
  zawieszoną kamerę, ale szybciej też wpędza ją w tryb awaryjny.
- Zakładka **Calibration** (wysokość, pochylenie, współrzędne, ogniskowe, sąsiednie
  kamery) służy analityce i współpracy kamer. Do zwykłej pracy niepotrzebna. Sekcja
  ogniskowych wymaga powiększenia z `/zoom`, którego wtyczka jeszcze nie zgłasza.
