# Annke WZ500 na OpenIPC

Kamera PTZ **Annke WZ500** (5 MP, zoom optyczny 20x, Wi-Fi, fabrycznie chmura Tuya)
przeniesiona na otwarte oprogramowanie [OpenIPC](https://openipc.org). Działa:

- obraz z sensora IMX335, nagrywanie, RTSP, ONVIF (także Home Assistant);
- **pan / tilt / zoom / ostrość** z panelu WWW, ONVIF i HTTP, z bazowaniem przy starcie;
- **bazowanie obiektywu na jego czujnikach krańcowych**, limity zooma, presety
  zapamiętujące pan, tilt, zoom i ostrość;
- **autofokus krokowy** (af3) i ostrość wyuczona dla każdego zooma;
- **filtr IR-cut** (siedzi na kości silników, a nie na GPIO);
- oświetlacz IR (z regulacją PWM), białe światło, dalekie diody IR tylko przy dużym zbliżeniu;
- **Wi-Fi Hi3881** ze sterownika zbudowanego ze źródeł (eksperymentalnie);
- wgrywanie programatorem albo przez sam UART (bez lutowania przy flashu).

Wszystko przetestowane na dwóch egzemplarzach z płytką `HC902-M16EV3-S335` (wariant
`999B`). Trzeci egzemplarz (`HC906`, wariant `999`) uszkodziło przepięcie z
programatora: zob. [ostrzeżenie o CH341A](docs/02-wgrywanie.md#uwaga-ch341a-i-5-v).

> **Nie jest to oficjalny projekt OpenIPC.** Robisz to na własną odpowiedzialność.
> Zrób kopię fabrycznego firmware, zanim cokolwiek zapiszesz.

## Dokumentacja

| plik | o czym |
|---|---|
| [docs/01-sprzet.md](docs/01-sprzet.md) | płytki, układy, mapa pinów, rejestry, czujniki obiektywu, UART |
| [docs/02-wgrywanie.md](docs/02-wgrywanie.md) | kopia, wgranie OpenIPC programatorem lub przez UART, tryb awaryjny |
| [docs/03-ptz-i-obiektyw.md](docs/03-ptz-i-obiektyw.md) | wtyczka `ms419xx`: instalacja, kalibracja, presety, autofokus, API |
| [docs/04-ustawienia-majestic.md](docs/04-ustawienia-majestic.md) | dzień/noc, IR, ONVIF i Home Assistant, strumienie, przydatne opcje |
| [docs/05-wifi.md](docs/05-wifi.md) | sterownik Hi3881: budowa, instalacja, znane problemy |
| [docs/06-diagnostyka.md](docs/06-diagnostyka.md) | logi, zawieszenia, tryb awaryjny, bezpieczna podmiana plików |
| [docs/07-zasilanie-solarne.md](docs/07-zasilanie-solarne.md) | bilans energii przy zasilaniu z akumulatora |
| [docs/08-firmware-producenta.md](docs/08-firmware-producenta.md) | co wyczytano z fabrycznego oprogramowania |
| [docs/09-otwarte-sprawy.md](docs/09-otwarte-sprawy.md) | czego jeszcze brakuje, pomysły, zgłoszenia do OpenIPC |
| [docs/guide-en.md](docs/guide-en.md) | krótki poradnik po angielsku |
| [docs/board-report-en.md](docs/board-report-en.md) | notatka do katalogu płytek OpenIPC (po angielsku) |

## Pliki

| katalog | zawartość |
|---|---|
| `ptz/` | instalator PTZ, gotowa wtyczka `majestic-af.so`, `spidev.ko`, przykładowy `ms419xx.conf` |
| `wifi/` | sterownik `hi3881.ko`, firmware układu, instalator, łatka do źródeł |
| `tools/` | narzędzia diagnostyczne: `ms419xx` (sterowanie kością z konsoli), `pi-scan.sh`, `lsadc`, `wz500-init.sh` |
| `plugin-patches/` | zmiany wtyczki jako łatki do [OpenIPC/majestic-af](https://github.com/OpenIPC/majestic-af) |
| `images/` | zdjęcia płytek i oznaczenie pinów UART |

Binaria są zbudowane dla `gk7205v300`, kernel `4.9.37` OpenIPC (toolchain
`arm-openipc-linux-musleabi`, gcc 13.3).

## Szybki start

1. Wgraj OpenIPC `gk7205v300` **ultimate** (NOR 16 MB), zob. [02-wgrywanie](docs/02-wgrywanie.md).
2. Wgraj na kamerę zawartość `ptz/` i uruchom `sh install-ptz.sh`, zob. [03-ptz](docs/03-ptz-i-obiektyw.md).
3. Ustaw piny dzień/noc w panelu, zob. [04-ustawienia](docs/04-ustawienia-majestic.md).
4. Skalibruj szeroki koniec zooma (`zoom_wide=` w `/etc/ms419xx.conf`).
5. Opcjonalnie: Wi-Fi, zob. [05-wifi](docs/05-wifi.md).

## Czego tu celowo nie ma

Zrzutów flasha, fabrycznych logów i konfiguracji: zawierają hasło Wi-Fi,
klucze chmury Tuya i adresy MAC konkretnych egzemplarzy. Obraz OpenIPC pobierz
z [openipc.org](https://openipc.org) (gk7205v300, NOR 16 MB, ultimate).
