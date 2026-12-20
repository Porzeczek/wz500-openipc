# Wgrywanie OpenIPC

Obraz: **OpenIPC `gk7205v300`, NOR 16 MB, `ultimate`** z [openipc.org](https://openipc.org).
Nowy U-Boot OpenIPC (2022.10) sam rozpoznaje układ partycji (kernel od `0x50000`).
Pierwszy start losuje adres MAC i go zapisuje, więc każdy egzemplarz dostaje własny.

## Najpierw kopia

Flash zawiera dane konkretnej sztuki: konfigurację, hasło Wi-Fi, klucze chmury Tuya.
Bez kopii nie wrócisz tej kamery do chmury producenta. Sam firmware fabryczny jest
taki sam na każdej płytce 999B, więc w razie czego wystarczy kopia z innej sztuki.
**Kopii nie udostępniaj publicznie.**

## Sposób 1: programator (kość na płytce)

Potrzebne: programator SPI 3,3 V, klips SOIC-8, NeoProgrammer / AsProgrammer / `flashrom`.

1. Odłącz zasilanie kamery. Klips na kość flash (strona sensora), pin 1 do pinu 1.
2. Odczytaj dwa razy, porównaj sumy. To jest kopia.
3. **Wymaż całą kość** i sprawdź, czy jest pusta. Na tej kamerze zapis bez pełnego
   wymazania się nie udaje.
4. Zapisz obraz i zweryfikuj.
5. Zdejmij klips, podłącz sieć i zasilanie. Adres z DHCP, panel `http://<kamera>/`,
   użytkownik `root`, hasło `12345` (zmień).

Programowanie w układzie bywa kapryśne (klips, zasilanie z programatora zasila całą
płytkę). W razie problemów kość można wylutować i zaprogramować poza płytką.

### Uwaga: CH341A i 5 V

Popularny czarny CH341A v1.7 podaje **3,3 V na zasilanie kości, ale 5 V na linie
danych**. Na jednej kamerze to przeszło. Po przeróbce programatora na 3,3 V przestał
wykrywać kość, więc założono zworkę 3,3 V–5 V. **To podało 5 V na zasilanie kości, a
przez nią na całą linię 3,3 V płytki.** Ta płytka (HC906) staje teraz na
`System startup` niezależnie od U-Boota, przy obecnych wszystkich napięciach:
procesor albo jego RAM nie przeżyły.

- Nigdy nie zwieraj 3,3 V z 5 V w programatorze.
- Jeśli po przeróbce programator nie wykrywa kości, popraw przeróbkę.
- Bezpieczniej: programator z natywnym 3,3 V (np. CH347, XGecu T48) albo
  wylutowanie kości.

## Sposób 2: przez UART (bez programatora)

Sprawdzone na drugiej sztuce. Potrzebne: konwerter USB-UART **3,3 V**, przewód
Ethernet, serwer TFTP na komputerze, przeglądarka Chrome/Edge/Opera.

1. Podłącz UART (piny: [01-sprzet](01-sprzet.md#konsola-uart)).
2. Otwórz [defib](https://openipc.github.io/defib/), wybierz `gk7205v300`, uruchom
   i włącz zasilanie kamery, kiedy każe. Do RAM trafia U-Boot OpenIPC, flash nie jest
   jeszcze ruszany. Dostajesz konsolę.
3. Uruchom serwer TFTP w katalogu z obrazem, np.:
   ```bash
   sudo dnsmasq --no-daemon --port=0 --enable-tftp --tftp-root="$PWD"
   ```
4. W konsoli (wolny adres dla kamery, adres komputera jako `serverip`):
   ```
   setenv ipaddr 192.168.1.201
   setenv netmask 255.255.255.0
   setenv serverip 192.168.1.2
   ping ${serverip}
   tftpboot 0x42000000 openipc-gk7205v300-ultimate-16MB.bin
   crc32 0x42000000 ${filesize}
   ```
   Porównaj CRC z plikiem, potem:
   ```
   sf probe 0
   sf erase 0x0 0x1000000
   sf write 0x42000000 0x0 ${filesize}
   reset
   ```
   Nie wyłączaj zasilania między `sf erase` a końcem `sf write`.

### Pułapki

- **Przycisk „Dump Flash” w defib nie działa na tym procesorze:** czyta do RAM pod
  `0x82000000`, a RAM gk7205v300 zaczyna się od `0x40000000`.
- **Karta SD w U-Boocie wgranym z RAM nie działa** (`mmc write` i `fatload` kończą się
  timeoutem), a `fatwrite` nie jest wkompilowany. Dlatego TFTP.
- Kopię flasha bez programatora zrobisz wersją CLI defib (`defib agent upload`, potem
  `defib agent read`), którą trzeba zainstalować ze źródeł.

## Po wgraniu

- Hasło roota zmień w panelu. To samo hasło sprawdza SSH, RTSP i (domyślnie) ONVIF.
- Aktualizacja OpenIPC z panelu zachowuje nakładkę z twoimi plikami (`/usr/lib`,
  `/etc`). Po aktualizacji sprawdź, czy PTZ i Wi-Fi wstały (zmiana kernela może
  wymagać nowych `spidev.ko` / `hi3881.ko`).

## Tryb awaryjny (failsafe)

OpenIPC liczy starty. Skrypt `S99bootok` zeruje licznik dopiero, gdy majestic działa
~16 s. Po kilku nieudanych startach z rzędu U-Boot uruchamia system z parametrem
`failsafe`: **tylko sieć i SSH, bez majestic**. Objawy: ping i SSH działają, panel nie,
`grep failsafe /proc/cmdline` coś znajduje, `/etc/crash/failsafe` ma `reason=bootlimit`.

W trybie awaryjnym licznik jest już wyzerowany: zbierz log (`/sys/fs/pstore/*`,
`/etc/crash/failsafe.log`), usuń przyczynę i zrób `reboot`. Typowa przyczyna:
zasilanie, które przy starcie siada (zob. [07-zasilanie-solarne](07-zasilanie-solarne.md)).
