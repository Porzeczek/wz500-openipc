#!/bin/sh
# install-wifi.sh - Wi-Fi Hi3881 w Annke WZ500 pod OpenIPC (na stałe).
#
#  - hi3881.ko (zbudowany ze źródeł, github.com/themactep/wifi-hi3881 + łatka
#    pod Goke) -> /lib/modules/<kernel>/extra
#  - firmware układu i wifi_cfg -> /usr/share/hi3881
#  - /etc/wireless/sdio: nowe urządzenie "hi3881-wz500" (pady SDIO1, zasilanie
#    GPIO0_0, załadowanie sterownika)
#  - fw_setenv wlandev hi3881-wz500; sieć i hasło ustawiasz w panelu WWW
#
# Uruchom: sh install-wifi.sh      Cofnięcie: sh install-wifi.sh uninstall
set -e
DIR="$(cd "$(dirname "$0")" && pwd)"
KVER="$(uname -r)"
MODDIR="/lib/modules/$KVER/extra"
SDIO=/etc/wireless/sdio
TAG="# hi3881-wz500"

if [ "$1" = "uninstall" ]; then
    fw_setenv wlandev
    sed -i "/^$TAG begin/,/^$TAG end/d" "$SDIO"
    rm -f "$MODDIR/hi3881.ko"; rm -rf /usr/share/hi3881
    sed -i '/^extra\/hi3881.ko:/d' "/lib/modules/$KVER/modules.dep"
    echo "Odinstalowano. Zrestartuj kamerę."
    exit 0
fi

for f in hi3881.ko hi3881_fw.bin wifi_cfg; do
    [ -f "$DIR/$f" ] || { echo "brak $DIR/$f"; exit 1; }
done

mkdir -p "$MODDIR" /usr/share/hi3881
cp "$DIR/hi3881.ko" "$MODDIR/hi3881.ko"
grep -q "^extra/hi3881.ko:" "/lib/modules/$KVER/modules.dep" ||
    echo "extra/hi3881.ko:" >> "/lib/modules/$KVER/modules.dep"
cp "$DIR/hi3881_fw.bin" "$DIR/wifi_cfg" /usr/share/hi3881/

# blok w /etc/wireless/sdio, przed końcowym "exit 1"
sed -i "/^$TAG begin/,/^$TAG end/d" "$SDIO"
cat > /tmp/hi3881-block <<'B'
# hi3881-wz500 begin
if [ "$1" = "hi3881-wz500" ]; then
	for p in 0x100C0060:0x1D54 0x100C0064:0x1174 0x100C0068:0x1174 \
		0x100C006C:0x1174 0x100C0070:0x1174 0x100C0074:0x1174 0x100C0008:0x1D20; do
		devmem ${p%:*} 32 ${p#*:}
	done
	n=0
	for c in /sys/class/gpio/gpiochip*; do
		case "$(cat $c/label 2>/dev/null)" in *120b0000*) n=$(cat $c/base) ;; esac
	done
	g=/sys/class/gpio/gpio$n
	[ -d $g ] || echo $n > /sys/class/gpio/export
	echo out > $g/direction
	echo 0 > $g/value; sleep 1
	echo 1 > $g/value; sleep 1
	cp -f /usr/share/hi3881/wifi_cfg /tmp/wifi_cfg
	modprobe hi3881 || exit 1
	i=0
	while [ ! -e /sys/class/net/wlan0 ] && [ $i -lt 15 ]; do
		sleep 1
		i=$((i + 1))
	done
	[ -e /sys/class/net/wlan0 ]
	exit $?
fi
# hi3881-wz500 end
B
awk -v blk=/tmp/hi3881-block '
    { lines[NR] = $0 }
    END {
        last = 0
        for (i = NR; i > 0; i--) if (lines[i] == "exit 1") { last = i; break }
        for (i = 1; i <= NR; i++) {
            if (i == last) { while ((getline l < blk) > 0) print l; print "" }
            print lines[i]
        }
    }' "$SDIO" > /tmp/sdio.new
grep -q "hi3881-wz500 begin" /tmp/sdio.new || { echo "nie udało się dopisać do $SDIO"; exit 1; }
cat /tmp/sdio.new > "$SDIO"; rm -f /tmp/sdio.new /tmp/hi3881-block

fw_setenv wlandev hi3881-wz500

# stały adres MAC (inaczej sterownik może losować nowy przy każdym starcie)
if [ -z "$(fw_printenv -n wlanmac 2>/dev/null)" ]; then
    if [ ! -e /sys/class/net/wlan0 ]; then
        sh "$SDIO" hi3881-wz500 || { echo "sterownik nie wstał - sprawdź dmesg"; exit 1; }
    fi
    mac=$(cat /sys/class/net/wlan0/address)
    fw_setenv wlanmac "$mac"
    echo "Zapisano MAC Wi-Fi: $mac"
fi

echo "Zainstalowano. Ustaw sieć i hasło w panelu WWW (albo: fw_setenv wlanssid ...;"
echo "fw_setenv wlanpass ...) i zrestartuj kamerę."
