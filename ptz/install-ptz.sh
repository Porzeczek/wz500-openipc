#!/bin/sh
# install-ptz.sh - instaluje sterowanie PTZ/zoom/ostrością WZ500 w OpenIPC.
#
#  - spidev.ko -> /lib/modules/<kernel>/extra, ładowany przy starcie (/etc/modules)
#  - majestic-af.so (z backendem ms419xx) -> /usr/lib/majestic-af.so
#  - majestic.yaml: ptz.enabled=true, ptz.actuator=ms419xx
#
# Pliki muszą leżeć obok skryptu. Uruchom: sh install-ptz.sh
# Cofnięcie: sh install-ptz.sh uninstall

set -e
DIR="$(cd "$(dirname "$0")" && pwd)"
KVER="$(uname -r)"
MODDIR="/lib/modules/$KVER/extra"

if [ "$1" = "uninstall" ]; then
    cli -s .ptz.enabled false || true
    fw_setenv ptz_control
    rm -f /usr/lib/majestic-af.so
    sed -i '/^spidev$/d' /etc/modules
    echo "Odinstalowano. Zrestartuj kamerę."
    exit 0
fi

for f in spidev.ko majestic-af.so; do
    [ -f "$DIR/$f" ] || { echo "brak $DIR/$f"; exit 1; }
done

# 1. spidev
mkdir -p "$MODDIR"
cp "$DIR/spidev.ko" "$MODDIR/spidev.ko"
grep -q "^extra/spidev.ko:" "/lib/modules/$KVER/modules.dep" ||
    echo "extra/spidev.ko:" >> "/lib/modules/$KVER/modules.dep"
grep -q "^spidev$" /etc/modules || echo "spidev" >> /etc/modules
lsmod | grep -q "^spidev" || modprobe spidev || insmod "$MODDIR/spidev.ko"
ls /dev/spidev1.0 >/dev/null || { echo "brak /dev/spidev1.0 po załadowaniu spidev"; exit 1; }

# 2. wtyczka
cp "$DIR/majestic-af.so" /usr/lib/majestic-af.so

# 3. konfiguracja majestic
cli -s .ptz.enabled true
cli -s .ptz.actuator ms419xx
# IR-cut w WZ500 jest na układzie silników, nie na GPIO. Domyślne piny IR-cut
# majestic (GPIO1_2/GPIO1_3) to linia resetu tego układu - muszą być puste.
cli -d .nightMode.irCutPin1 2>/dev/null || true
cli -d .nightMode.irCutPin2 2>/dev/null || true

# 4. interfejs WWW: pokazuje PTZ według ptz_control z env U-Boota i zna tylko
#    swoją listę sterowników - dopisujemy ms419xx (do czasu zmiany w OpenIPC)
fw_setenv ptz_control ms419xx
# Obraz gk7205v300 nie ma majestic-af, więc przy budowie usunięto z WebUI pliki
# PTZ (a motor.cgi wyczyszczono). webui-ptz.tar to te pliki z majestic-webui
# (dist), z ms419xx dopisanym do listy w j/ptz.cgi.
if [ -f "$DIR/webui-ptz.tar" ] && [ ! -s /var/www/cgi-bin/p/motor.cgi ]; then
    tar -xf "$DIR/webui-ptz.tar" -C /var && echo "Zainstalowano pliki PTZ interfejsu WWW"
fi
PTZCGI=/var/www/cgi-bin/j/ptz.cgi
[ -f "$PTZCGI" ] && ! grep -q "visca|ms419xx|" "$PTZCGI" &&
    sed -i 's/pelco-d|pelco-xm|ms41908|gpiostep|visca|/pelco-d|pelco-xm|ms41908|gpiostep|visca|ms419xx|/' "$PTZCGI"
CGI=/var/www/cgi-bin/p/common.cgi
grep -q "visca|ms419xx)" "$CGI" ||
    sed -i 's/pelco-d|pelco-xm|ms41908|gpiostep|visca)/pelco-d|pelco-xm|ms41908|gpiostep|visca|ms419xx)/' "$CGI"
grep -q "visca|ms419xx)" "$CGI" || echo "UWAGA: nie udało się dopisać ms419xx do $CGI"

echo "Zainstalowano. Restart majestic..."
/etc/init.d/S95majestic restart >/dev/null 2>&1 || killall -HUP majestic
sleep 3
logread 2>/dev/null | grep -iE "ms419xx|AF plugin|af plugin" | tail -10
