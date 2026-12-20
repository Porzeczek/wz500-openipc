# Otwarte sprawy

## Do zbadania

- **Zawieszenia przy ciemnym, zaszumionym obrazie.** Kamera „wariuje”, czasem do
  restartu, gdy obraz jest zaszumiony (wyłączony IR, nieudany autofokus). Jeden raport:
  majestic stanął przy starcie, w trakcie zakładania kanału encodera, przy maksymalnym
  wzmocnieniu sensora, przed załadowaniem wtyczki. Mogło to być też zasilanie. Przy
  następnym razie zebrać `top`, `wchan` wątków majestic i `pstore`.
- **Ostrość w nocy.** Podczerwień ogniskuje się gdzie indziej niż światło widzialne,
  a w szumie autofokus nie znajduje szczytu. Pomysł: osobne wartości ostrości dzień/noc
  (w presetach i tabeli), w nocy AF tylko w wąskim zakresie wokół wartości wyuczonej.
- **Ostrość w trakcie zoomowania.** Fabryka przesuwała ostrość po krzywej w czasie jazdy
  zooma. Tabela wyuczona (`/etc/ms419xx.focus`) pozwala zrobić to samo.
- **Powtarzalność presetów pan/tilt.** Pomysły: hamowanie przed celem, nocne ponowne
  bazowanie jak w fabryce. Pomiar: kilka razy preset 1 → 2 → 1 i obserwacja, czy błąd rośnie.
- **Powiększenie (`/zoom`).** Przeliczenie pozycji zooma na krotność; potrzebne m.in. do
  zakładki Calibration i do progu dalekich diod w „x”.
- **Płytka HC906 / wariant 999** (trzecia sztuka): uszkodzona, piny VD wg fabrycznego
  `motor.ko` mogą się różnić (pan GPIO1_5, tilt GPIO1_4?), niezweryfikowane.

## Do zgłoszenia w OpenIPC

- [OpenIPC/majestic-af](https://github.com/OpenIPC/majestic-af): backend `ms419xx`
  (`plugin-patches/`, 15 łatek na `de28df2`).
- Firmware: `CONFIG_SPI_SPIDEV=m` dla gk7205v300 i `majestic-af` w obrazie.
- Panel WWW: `ms419xx` na liście sterowników PTZ.
- [themactep/wifi-hi3881](https://github.com/themactep/wifi-hi3881): łatka Goke
  (`wifi/wifi-hi3881-goke.patch`).
- defib: „Dump Flash” używa adresu `0x82000000`, poza RAM gk7205v300.
- ipctool: podaje 256 MB RAM na tej płytce (jest 128 MB).
- Katalog płytek: poprawki zgłoszenia płytki (zoom 20x, RAM 128 MB, piny UART,
  wgrywanie przez UART, GPIO 5 w `possible-IR-cut-GPIO` to diody czujników obiektywu).

## Porządki

- `ptz/webui-ptz.tar` dokłada stary panel PTZ z osobnymi presetami czasowymi; nowy
  panel majestic go nie potrzebuje. Do usunięcia z instalatora.
- Wi-Fi: przy kablowym moście na maszcie odinstalować sterownik (`install-wifi.sh uninstall`).
