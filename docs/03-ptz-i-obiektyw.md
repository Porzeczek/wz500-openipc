# PTZ, zoom, ostrość: wtyczka `ms419xx`

OpenIPC steruje silnikami przez wtyczkę [majestic-af](https://github.com/OpenIPC/majestic-af)
(`/usr/lib/majestic-af.so`). W tym repo jest jej wersja z backendem **`ms419xx`** dla
tej kamery: `ptz/majestic-af.so` (gotowa) i `plugin-patches/` (źródła jako łatki).

## Instalacja

Wgraj na kamerę pliki z `ptz/` do jednego katalogu (panel WWW zapisuje wgrywane pliki
do `/`), potem:

```bash
sh install-ptz.sh
```

Instalator:
- kopiuje `spidev.ko` do modułów i ładuje go przy starcie;
- kopiuje wtyczkę do `/usr/lib/majestic-af.so`;
- ustawia `ptz.enabled=true`, `ptz.actuator=ms419xx`, kasuje `nightMode.irCutPin1/2`;
- dopisuje `ms419xx` do listy w panelu i dokłada pliki PTZ panelu (`webui-ptz.tar`),
  jeśli obraz ich nie ma.

Cofnięcie: `sh install-ptz.sh uninstall`.

### Podmiana samej wtyczki: zawsze przy zatrzymanym majestic

```bash
md5sum /nowa/majestic-af.so
/etc/init.d/S95majestic stop
cp /nowa/majestic-af.so /usr/lib/majestic-af.so
/etc/init.d/S95majestic start
```

**Nie nadpisuj `/usr/lib/majestic-af.so` przy działającym majestic.** `cp` najpierw
obcina plik do zera, działający program traci swój kod i potrafi zawiesić kamerę.

## Co robi przy starcie

1. Ustawia zegar, pady i reset kości, sprawdza rejestry po inicjalizacji.
2. **Bazuje obiektyw** (kilkanaście sekund): włącza diody czujników, zoom jedzie do
   krawędzi czujnika zooma, potem ostrość do krawędzi swojego; krawędź zawsze od tej
   samej strony. Pozycja 0 = krawędź.
3. **Bazuje głowicę** (~14 s): pan i tilt do lewego i dolnego oporu z nadmiarem (krótkie
   terkotanie, tak samo robi fabryka).
4. Jedzie do **presetu 1** (pan, tilt, zoom, ostrość), a bez presetu: środek głowicy,
   zoom na `zoom_wide`.

Pozycje są zapisywane w `/tmp/ms419xx.pos`, więc restart samego majestic nie bazuje
ponownie; restart kamery bazuje.

Wymuszenie bazowania bez restartu kamery:
```bash
rm -f /tmp/ms419xx.pos                       # wszystko
sed -i 's/ 1$/ 0/' /tmp/ms419xx.pos          # tylko obiektyw
/etc/init.d/S95majestic stop; /etc/init.d/S95majestic start
```

## Konfiguracja `/etc/ms419xx.conf`

Przykład: [ptz/ms419xx.conf](../ptz/ms419xx.conf). Zmiany działają po restarcie majestic.

| klucz | domyślnie | znaczenie |
|---|---|---|
| `zoom_wide` | brak | szeroki koniec zooma (ujemna liczba); **do zmierzenia** |
| `zoom_tele` | `0` | koniec tele (0 = krawędź czujnika, tuż przed oporem) |
| `focus_near` | `-2800` | limit ostrości „blisko” |
| `focus_far` | brak | limit ostrości „daleko” |
| `zoom_slow` | `35` | prędkość pan/tilt przy pełnym tele, % prędkości przy szerokim kącie |
| `farir_zoom` | `-3000` | dalekie diody IR w nocy dopiero od tej pozycji zooma (1 = nigdy) |
| `lens_home` | `1` | bazowanie obiektywu przy starcie (0 = wyłączone: brak limitów, presetów zooma i af3) |
| `pan_speed`, `tilt_speed`, `zoom_speed`, `focus_speed` | 64, 48, 48, 16 | mikrokroki na 25 ms |
| `pan_duty`, `tilt_duty` | `0x78` | prąd w ruchu (więcej = mniej gubienia kroków, więcej ciepła) |
| `ramp` | `3` | porcje rozpędzania |
| `fill` | `100` | wypełnienie okresu VD przez porcję kroków (%) |

## Kalibracja

**Szeroki koniec zooma** (konieczna, bez niej oddalanie do oporu rozjeżdża licznik):
1. Na czas pomiaru wyłącz autofokus: `cli -s .ptz.focusMode manual; killall -HUP majestic`.
2. Oddalaj krótkimi kliknięciami Wide, aż kolejne niczego nie zmieni (patrz na krawędź kadru).
3. `logread | grep "zoom " | tail -1` → np. `zoom -10488`.
4. Wpisz z zapasem 200 w stronę zera: `echo zoom_wide=-10300 >> /etc/ms419xx.conf`, restart majestic.
5. Przywróć AF: `cli -s .ptz.focusMode semi; killall -HUP majestic`.

Na jednej sztuce wyszło **-10300** dla szerokiego końca i **0** dla tele (przy 0
ostrość jeszcze łapie). Każdy obiektyw może się trochę różnić.

**Dalekie diody IR:** w nocy ustaw kilka zbliżeń, przy każdym przełącz ręcznie
`devmem 0x120B7080 32 0x20` / `0x00` i znajdź zoom, od którego pomagają. Wpisz jako `farir_zoom=`.

## Presety

Preset zapisuje **pan, tilt, zoom i ostrość** (`/etc/ms419xx.presets`, linia
`n pan tilt [zoom [ostrość]]`). Dojazd zawsze od tej samej strony (zbiera luz
przekładni), potem autofokus tylko dopracowuje ostrość.

Wywołanie:
- panel WWW (presety majestic);
- ONVIF: `GotoPreset` (Home Assistant: akcja `onvif.ptz`, `move_mode: GotoPreset`);
- HTTP (metodą POST):
  ```bash
  curl -X POST -u root:HASLO "http://KAMERA/ptz?preset=2&action=go"
  curl -X POST -u root:HASLO "http://KAMERA/ptz?preset=2&action=set&name=Brama"
  curl -X POST -u root:HASLO "http://KAMERA/ptz?preset=2&action=clear"
  ```

Ruch ręczny przez HTTP: `POST /ptz?move=left&ms=300` (też `right`, `up`, `down`,
`tele`, `wide`, `near`, `far`, `stop`).

Starszy panel presetów z `webui-ptz.tar` (`/cgi-bin/j/ptz_presets.cgi`,
`/etc/ptz_presets.tsv`) trzyma osobne presety odtwarzane czasem jazdy: mniej dokładne,
bez zooma i ostrości. Używaj presetów majestic.

## Autofokus

- Algorytm **af3** (krokowy): przesuwa ostrość o dokładne kroki, czeka na
  ustabilizowanie obrazu, zapamiętuje najlepszą pozycję i wraca na nią z poprawką na luz.
  Jednostka af3 = 2 mikrokroki (szczyt ostrości ma ~60 mikrokroków szerokości).
- Uruchamia się po zoomie (tryb `ptz.focusMode: semi`), po dojeździe do presetu i z panelu.
- **Ostrość wyuczona dla zooma:** przy każdej zmianie zooma wtyczka zapamiętuje, gdzie
  była ostrość dla poprzedniego zooma (przedziały po 512 kroków, `/etc/ms419xx.focus`,
  zapis najwyżej raz na minutę). Po zmianie zooma af3 startuje od wartości wyuczonej.
- Zapis przebiegu do analizy: `touch /tmp/af_trace.on`, uruchom AF, potem
  `cat /tmp/af_trace.csv` (pozycja, ostrość), na koniec `rm /tmp/af_trace.on`.

## Dzień, noc, światła

- Filtr IR-cut przestawia wtyczka według `picture_night` z `/metrics` majestic (co 2 s).
  Czerwone ostrzeżenie w panelu „cannot move the IR-cut filter” jest normalne.
- **Dalekie diody IR** świecą tylko gdy: noc **i** oświetlacz IR włączony
  (`light_enabled` z `/metrics`) **i** zoom ≥ `farir_zoom`. Inaczej przy szerokim kącie
  robią jasną plamę na środku obrazu.

## Log

```bash
logread | grep ms419xx | tail
```

Wpisy: bazowanie, pozycja po każdym ruchu głowicy lub zooma (`pan at … zoom … focus …`),
limity (`zoom at its limit`), IR-cut, stan oświetlacza (`night light on/off`), presety.
