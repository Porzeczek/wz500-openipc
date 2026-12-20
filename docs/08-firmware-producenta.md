# Co wyczytano z fabrycznego firmware

Fabryczny program to `sdk_app` (gałąź `gk7205v300_sdk_app_zoom`, Hank). Steruje
MS41959 sam, przez `/dev/spidev1.0`; `motor.ko` obsługuje tylko pan/tilt.

## Numeracja GPIO

Producent numeruje GPIO **od 1**: grupa = `(n-1)/8`, bit = `(n-1)%8` (funkcja
przeliczająca w `sdk_app`). Każdą liczbę z jego tabel trzeba więc pomniejszyć o 1.
Jego sterownik `gk_gpio.ko` tylko czyta i zapisuje rejestry PL061, funkcji pinów nie zmienia.

## Tabele pinów obiektywu (dwie wersje płytek)

| zmienna | wersja A | wersja B (WZ500 999B) |
|---|---|---|
| zasilanie diod czujników | 52 → GPIO6_3 | **6 → GPIO0_5** |
| czujnik 1 | 71 → GPIO8_6 | **31 → GPIO3_6** (zoom) |
| czujnik 2 | 69 → GPIO8_4 | **32 → GPIO3_7** (ostrość) |
| inne | 54, 55, 17 | 29, 30, 12 (12 → GPIO1_3 = RSTB) |

Diody czujników świecą przy stanie niskim na tej płytce. Sprawdzono testem
(`tools/pi-scan.sh 30 "5:0"`).

## Obiektyw

- Przy starcie: „lens initing” → sprawdzenie czujników (`PI check error`, gdy nie
  przejdą dwie próby) → „Lens init over”.
- Pozycje zooma i ostrości trzymane we flashu: `MotorzfLocation`, `MotorPosition`
  (zoom liczony od 10000), a presety w `PresetInfo` razem z zoomem i ostrością.
- Codzienne ponowne bazowanie o stałych godzinach: „PTZF RESET” (głowica i obiektyw,
  ok. 1:00), „F RESET” (ostrość, 7:00 i 19:00), „ZF RESET” (zoom i ostrość, 13:00).
- Krzywa ostrości dla nieskończoności (`MotorFocusline`): 93 punkty wzdłuż zooma, od
  12336 (szeroko) przez maksimum 14836 w połowie do 10962 (tele). Na wtyczce ten sam
  kształt wychodzi z odwrotnym znakiem: ostrość ~+500 przy szerokim kącie, ~-1100 przy
  środkowym zoomie, ~+1600 przy tele.
- `ZM_Tele_Limit`: zoom ma limit tele przed mechanicznym oporem (ostatni kawałek nie
  daje się wyostrzyć).
- Dalekie diody IR (`whelp_neg`, GPIO 62 od 1 = GPIO7_5) zapalane dopiero od ~7x
  (`afmultiple_level1=7`).

## Konfiguracja głowicy (`dome json`)

`hmaxstep=13280`, `vmaxstep=4840`, `hspeed=60`, `vspeed=50`, `hdir=0`, `vdir=1`.
Głowica bazuje do oporu przy każdym starcie (`hoptocoupler=0 voptocoupler=0`, brak czujników).

## Światła

`pwm_ctrl:[0-100]`: IR (PWM0) i białe (PWM1) w skali 0–100. Fabryka zapala IR od razu
na 100%. Pady `0x100C000C` / `0x100C0010` przestawia na funkcję PWM (`0x1001`).

## Wi-Fi

Fabryczny skrypt włącza zasilanie modułu (GPIO0_0, pad `0x100C0008 = 0x1D20`), U-Boot
ustawia pady SDIO1. Kalibracja radia jest w efuse układu Hi3881, nie we flashu.
