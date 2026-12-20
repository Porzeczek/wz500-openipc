# Diagnostyka

## Podstawy

```bash
uptime; free; pidof majestic
logread | tail -50                      # log bieżącego uruchomienia
logread | grep ms419xx | tail           # wtyczka PTZ
dmesg | tail -30                        # kernel: segfault, brak pamięci, sterowniki
md5sum /usr/lib/majestic-af.so          # która wersja wtyczki naprawdę jest w systemie
```

## Log z poprzedniego uruchomienia

OpenIPC zachowuje w RAM log, który przeżywa restart (nie odłączenie zasilania):

```bash
tail -80 /sys/fs/pstore/pmsg-ramoops-0       # syslog sprzed restartu
tail -40 /sys/fs/pstore/console-ramoops-0    # konsola kernela
```

Panel WWW po takim zdarzeniu pokazuje „This camera recovered from a crash” i pozwala
pobrać raport.

## Panel nie odpowiada, ping działa

Panel WWW obsługuje sam majestic. Kolejka połączeń na porcie 80:

```bash
netstat -tln | grep ':80 '
```

Liczba większa niż 0 w pierwszej kolumnie = majestic nie odbiera połączeń. Na czym
czekają jego wątki:

```bash
for t in /proc/$(pidof majestic)/task/*; do echo "$(cat $t/comm) $(cat $t/wchan) $(cut -d' ' -f3 $t/stat)"; done
top -n 1 | head -12
```

Stan `D` + nazwa funkcji sterownika wskazują winowajcę (tak znaleziono blokadę w
sterowniku Wi-Fi). Watchdog majestic (300 s) restartuje kamerę tylko wtedy, gdy stanie
cały majestic; zawieszony sam panel albo sieć nie powodują restartu.

## Zawieszenie po podmianie pliku

Nadpisanie `/usr/lib/majestic-af.so` albo innej biblioteki **przy działającym
majestic** zawiesza go (plik jest obcinany pod działającym programem). Zawsze:
`S95majestic stop` → `cp` → `S95majestic start`. Pliki wgrywane przez panel lądują w `/`.

## Tryb awaryjny

Zob. [02-wgrywanie](02-wgrywanie.md#tryb-awaryjny-failsafe). Rozpoznanie:
`grep -c failsafe /proc/cmdline`, `cat /etc/crash/failsafe`.

## Silniki i czujniki z konsoli

Narzędzia w `tools/` (zatrzymaj wcześniej majestic):

```bash
/etc/init.d/S95majestic stop
sh wz500-init.sh apply           # pady, zegar, reset kości, spidev
./ms419xx init                   # inicjalizacja i sprawdzenie rejestrów
./ms419xx move C 1 48 20         # zoom szeroko: kanał C, kierunek 1, 48 kroków x 20 porcji
./ms419xx ircut 1                # filtr IR-cut
./ms419xx release                # zwolnij silniki
sh pi-scan.sh 30 "5:0"           # przejazd zoomem i ostrością, zmiany stanu GPIO i ADC
/etc/init.d/S95majestic start
```

`pi-scan.sh` z parametrem `"5:0"` (diody czujników włączone) pokazuje przełączanie
GPIO3_6 (zoom) i GPIO3_7 (ostrość).

## Autofokus

```bash
touch /tmp/af_trace.on           # następny przebieg AF zapisze się do /tmp/af_trace.csv
logread | grep -i -E "focus|autofocus" | tail
```

## Znane objawy

| objaw | przyczyna |
|---|---|
| PTZ „rusza się”, a nic się nie dzieje | piny IR-cut majestic ustawione na GPIO1_2/1_3 resetują kość |
| zapisy do kości nie działają, odczyt daje wartości domyślne | brak zegara kości (3 rejestry z [01-sprzet](01-sprzet.md)) |
| ostrość po AF chwilę ostra, potem rozmyta | stary autofokus czasowy (af2); obecna wtyczka używa af3 |
| plama na środku obrazu w nocy | dalekie diody IR przy szerokim kącie; ustaw `farir_zoom` |
| czkawka obrazu na Wi-Fi | za wysoki bitrate / MJPEG; zob. [04-ustawienia](04-ustawienia-majestic.md) |
| kamera stoi rano po nocy na akumulatorze | zasilanie; zob. [07-zasilanie-solarne](07-zasilanie-solarne.md) |
