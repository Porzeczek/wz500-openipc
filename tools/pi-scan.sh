#!/bin/sh
# pi-scan.sh - szuka czujników krańcowych (PI) zooma i ostrości w WZ500.
# Jedzie zoomem (potem ostrością) w obie strony i po każdym kawałku odczytuje
# stan WSZYSTKICH pinów GPIO (tylko odczyt rejestrów). Wypisuje piny, które
# zmieniły stan. Majestic jest na czas testu zatrzymany, potem wraca.
# Jeśli obiektyw długo terkocze na końcu zakresu, przerwij Ctrl-C.
#
# Każdą jazdę powtarza z pinem 6, potem 52 ustawionym jako wyjście w zadanym
# stanie (te piny fabryczny program zapala przed odczytem czujników,
# zależnie od wersji płytki). Przy każdym kawałku czyta też oba kanały ADC.
#
# Użycie: sh pi-scan.sh [kawałki] ["pin:poziom ..."]
#   (domyślnie 30 kawałków po 480 mikrokroków, piny "6:0 52:0")
DIR="$(cd "$(dirname "$0")" && pwd)"
N=${1:-30}
T=$DIR/ms419xx

snap() {
    s=""
    for b in 0 1 2 3 4 5 6 7 8 9; do
        s="$s $(devmem 0x120B${b}3FC 32)"
    done
    echo $s
}


report() { # $1 opis, $2 stary, $3 nowy
    i=0
    for o in $2; do
        n=$(echo $3 | cut -d' ' -f$((i + 1)))
        x=$(( o ^ n ))
        if [ $x -ne 0 ]; then
            for bit in 0 1 2 3 4 5 6 7; do
                if [ $(( (x >> bit) & 1 )) -eq 1 ]; then
                    echo "  >>> $1: GPIO${i}_${bit} (pin $((i * 8 + bit))) $(( (o >> bit) & 1 )) -> $(( (n >> bit) & 1 ))"
                fi
            done
        fi
        i=$((i + 1))
    done
}

sweep() { # $1 kanał, $2 kierunek, $3 opis
    echo "== $3 =="
    prev=$(snap)
    k=1
    adc=""
    while [ $k -le $N ]; do
        $T move $1 $2 48 10 >/dev/null 2>&1
        cur=$(snap)
        [ "$cur" != "$prev" ] && report "$3, kawałek $k" "$prev" "$cur"
        prev=$cur
        a=$("$DIR/lsadc" 1 2>/dev/null | tail -1 | tr -s ' ')
        adc="$adc|$(echo $a | sed 's/kanał0=//; s/ kanał1=/,/')"
        k=$((k + 1))
    done
    echo "  ADC (kanał0,kanał1) po kolejnych kawałkach: $adc"
}

pin_on() { # $1 "pin:poziom" (pin = bank*8+bit) albo "-"
    [ "$1" = "-" ] && return
    lvl=${1#*:}; n=${1%:*}
    for c in /sys/class/gpio/gpiochip*; do
        case "$(cat $c/label 2>/dev/null)" in
            *"120b$(printf %x $((n / 8)))000"*) n=$(( $(cat $c/base) + n % 8 )) ;;
        esac
    done
    [ -d /sys/class/gpio/gpio$n ] || echo $n > /sys/class/gpio/export
    echo out > /sys/class/gpio/gpio$n/direction
    echo $lvl > /sys/class/gpio/gpio$n/value
    PINS_ON="$PINS_ON $n"
}

pins_off() {
    for n in $PINS_ON; do
        echo in > /sys/class/gpio/gpio$n/direction
    done
    PINS_ON=""
}

echo "Zatrzymuję majestic..."
/etc/init.d/S95majestic stop >/dev/null 2>&1; killall majestic 2>/dev/null; sleep 2
sh "$DIR/wz500-init.sh" apply >/dev/null 2>&1
$T init | tail -1
echo "stan startowy: $(snap)"

# Domyślnie piny 6 i 52 w stanie NISKIM (stan wysoki sprawdził już pierwszy
# test). Inny zestaw: sh pi-scan.sh 30 "6:1 52:1"
for P in ${2:-6:0 52:0}; do
    echo "######## zasilanie czujników: pin $P ########"
    pin_on $P; sleep 1
    sweep C 0 "zoom -> tele"
    sweep C 1 "zoom -> szeroko"
    sweep D 1 "ostrość -> daleko"
    sweep D 0 "ostrość -> blisko"
    pins_off
done

$T release >/dev/null 2>&1
echo "Koniec. Uruchamiam majestic..."
/etc/init.d/S95majestic start >/dev/null 2>&1
