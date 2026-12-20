# Wi-Fi Hi3881

**Status: działa, ale eksperymentalnie.** Do kamery na stałe polecany kabel, np. przez
zewnętrzny most Wi-Fi (CPE) na maszcie.

## Dlaczego fabryczny sterownik nie działa

Fabryczny `hi3881.ko` ładuje się pod OpenIPC i wgrywa firmware, ale nie tworzy
`wlan0`: kernel producenta nie ma IPv6, więc `net_device.dev_addr` leży u niego pod
offsetem 468, a w OpenIPC pod 472.

## Sterownik ze źródeł

Źródła: [themactep/wifi-hi3881](https://github.com/themactep/wifi-hi3881) (pełny
sterownik HiSilicon, przerobiony pod Ingenic T31). Łatka: [wifi/wifi-hi3881-goke.patch](../wifi/wifi-hi3881-goke.patch):

| zmiana | dlaczego |
|---|---|
| `jzmmc_manual_detect()` → `bsp_sdio_rescan()` | wykrywanie karty SDIO na Goke (kernel eksportuje tę funkcję) |
| usunięta wpisana na sztywno wersja kernela 3.10 | brane jest prawdziwe `LINUX_VERSION_CODE` |
| Wireless Extensions warunkowo | kernel OpenIPC ich nie ma; łączenie i tak idzie przez nl80211 |
| uśpienie układu przy bezczynności domyślnie wyłączone (`plat_pm=0`) | na płytce nie ma linii wybudzania; ginęły odpowiedzi, skakał ping |
| `get_station` nie czeka na odpowiedź układu | majestic pyta o sygnał w głównym wątku i wisiał po 5 s na każde pytanie (panel WWW stał, watchdog restartował) |

Budowa (kernel OpenIPC `goke-gk7205v200`, skonfigurowany jak obraz):
```bash
make -C driver ARCH=arm CROSS_COMPILE=arm-openipc-linux-musleabi- KDIR=<kernel> \
  WIFI_DRIVER_DIR=$PWD/driver COMPLIE_ROOT=$PWD PRJ_ROOT=$PWD SYSDIR=$PWD HISILICON_PLATFORM=HI3516EV300
```

## Instalacja

Pliki z `wifi/` do jednego katalogu na kamerze, potem:

```bash
sh install-wifi.sh
```

Instalator:
- kopiuje `hi3881.ko` do modułów, firmware i `wifi_cfg` do `/usr/share/hi3881`;
- dopisuje do `/etc/wireless/sdio` urządzenie `hi3881-wz500` (pady SDIO, zasilanie
  GPIO0_0, załadowanie sterownika);
- ustawia `wlandev=hi3881-wz500` i stały `wlanmac`.

Sieć i hasło ustawiasz potem w panelu (albo `fw_setenv wlanssid`/`wlanpass`), restart.
**Nie zmieniaj w panelu typu urządzenia Wi-Fi** i zostaw Ethernet włączony (tryb
podwójny): bez kabla ruch i tak przejmuje Wi-Fi, a z kablem masz zapasowy dostęp.
W trybie „tylko Wi-Fi” kabel dostaje awaryjny adres 192.168.2.10.

Cofnięcie: `sh install-wifi.sh uninstall`.

## Czego się spodziewać

- Hi3881: 2,4 GHz, jedna antena, kanał 20 MHz, łącze do 65 Mb/s, realnie kilkanaście
  Mbit/s, przy -70 dBm z dużymi wahaniami opóźnień (do ponad sekundy).
- Skutki: czkawka obrazu przy wysokim bitrate (ustaw 4 Mbit/s CBR), nierówna reakcja
  PTZ w przeglądarce (polecenia start/stop dochodzą z opóźnieniem; presety są odporne).
- Sygnał: `wpa_cli -i wlan0 signal_poll` (`iw` nie ma w obrazie).
- Antena: prawdziwa ma cienki przewód koncentryczny do złącza U.FL obok Hi3881;
  druga antena w obudowie to atrapa.

## Gdyby się zawiesiło

Główny wątek majestic, czekający w funkcji sterownika, rozpoznasz po `wchan`:
```bash
for t in /proc/$(pidof majestic)/task/*; do echo "$(cat $t/comm) $(cat $t/wchan) $(cut -d' ' -f3 $t/stat)"; done
```
Nazwy `wal_*`, `oal_*`, `hcc_*` w stanie `D` oznaczają sterownik Wi-Fi.
