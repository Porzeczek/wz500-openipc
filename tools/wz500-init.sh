#!/bin/sh
# wz500-init.sh - przygotowanie pinów i układu MS419xx w Annke WZ500 pod OpenIPC.
# Odtwarza to, co robi fabryczny sdk_app (ścieżka "gk7205v300_zoom") oraz
# skrypt autorun.sh przed sterowaniem silnikami. Nic nie rusza silnikami.
#
# Użycie:  sh wz500-init.sh          - pokaż stan (tylko odczyt)
#          sh wz500-init.sh apply    - ustaw piny i zresetuj układ

MODE="$1"

# --- rejestry pinmux zapisywane przez fabryczny firmware --------------------
# (adres wartość) - kolejność jak w logu fabrycznym. Pierwsze trzy wyprowadzają
# zegar dla MS419xx (pad 0x112C0048 funkcja 3 + CRG) - bez nich układ czyta
# wartości domyślne, ale nie przyjmuje zapisów.
PINMUX="
0x112C0048 0x1A03
0x12010108 0x00B00100
0x12010104 0x081B4E82
0x120C0018 0x1D02
0x120C001C 0x1402
0x12028000 0x00000008
0x100C008C 0x1001
0x100C0090 0x1001
0x100C0084 0x1001
0x100C0088 0x1001
0x100C0038 0x1000
0x100C003C 0x1000
"
# rejestry tylko do podglądu (fabrycznie nie zmieniane w tej ścieżce)
WATCH="0x120C0010 0x120C0014 0x120C0020"

# --- GPIO (bank, bit, kierunek, wartość startowa, opis) ----------------------
GPIOS="
1 3 out 1 MS419xx_RSTB
1 6 out 0 VD_1_(GPIO1_6)
1 7 out 0 VD_2_(GPIO1_7)
0 5 out 1 PI/LED_enable_(GPIO0_5)
3 6 in  - czujnik_1_(GPIO3_6)
3 7 in  - czujnik_2_(GPIO3_7)
"

command -v devmem >/dev/null 2>&1 || { echo "brak devmem w systemie"; exit 1; }

# numer linuksowy GPIO = base chipu PL061 o adresie 0x120B<bank>000 + bit
gpio_num() {
    want=$(printf "120b%x000" "$1")
    for c in /sys/class/gpio/gpiochip*; do
        lbl=$(cat "$c/label" 2>/dev/null)
        case "$lbl" in
            *"$want"*) echo $(( $(cat "$c/base") + $2 )); return ;;
        esac
    done
    echo $(( $1 * 8 + $2 ))   # zapasowo: typowa numeracja bank*8+bit
}

echo "== pinmux =="
echo "$PINMUX" | while read -r addr val; do
    [ -z "$addr" ] && continue
    cur=$(devmem "$addr" 32)
    if [ "$MODE" = "apply" ]; then
        devmem "$addr" 32 "$val"
        new=$(devmem "$addr" 32)
        echo "$addr: $cur -> $new"
    else
        echo "$addr: $cur (firmware fabryczny ustawia $val)"
    fi
done
for a in $WATCH; do echo "$a: $(devmem $a 32) (tylko podgląd)"; done

echo "== GPIO =="
echo "$GPIOS" | while read -r bank bit dir val desc; do
    [ -z "$bank" ] && continue
    n=$(gpio_num "$bank" "$bit")
    if [ "$MODE" = "apply" ]; then
        [ -d /sys/class/gpio/gpio$n ] || echo "$n" > /sys/class/gpio/export
        echo "$dir" > /sys/class/gpio/gpio$n/direction
        [ "$val" != "-" ] && echo "$val" > /sys/class/gpio/gpio$n/value
    fi
    if [ -d /sys/class/gpio/gpio$n ]; then
        echo "GPIO${bank}_${bit} = gpio$n  $desc  dir=$(cat /sys/class/gpio/gpio$n/direction) val=$(cat /sys/class/gpio/gpio$n/value)"
    else
        echo "GPIO${bank}_${bit} = gpio$n  $desc  (nie wyeksportowany)"
    fi
done

if [ "$MODE" = "apply" ]; then
    # reset układu jak MS419XX_Rest: 1 -> 0 -> 1, po 10 ms
    r=$(gpio_num 1 3)
    echo 1 > /sys/class/gpio/gpio$r/value; usleep 10000
    echo 0 > /sys/class/gpio/gpio$r/value; usleep 10000
    echo 1 > /sys/class/gpio/gpio$r/value; usleep 10000
    echo "== reset MS419xx wykonany (gpio$r) =="
    # numery do użycia z ms419xx move:
    echo "VD: GPIO1_6 = gpio$(gpio_num 1 6), GPIO1_7 = gpio$(gpio_num 1 7)"
fi

echo "== SPI =="
if [ "$MODE" = "apply" ] && ! ls /dev/spidev* >/dev/null 2>&1; then
    # OpenIPC nie ma spidev w kernelu - ładujemy moduł zbudowany pod 4.9.37 goke
    KO="$(dirname "$0")/spidev.ko"
    if [ -f "$KO" ]; then
        insmod "$KO" && echo "załadowano $KO"
        sleep 1
    else
        echo "brak $KO - skopiuj spidev.ko obok tego skryptu"
    fi
fi
ls -l /dev/spidev* 2>/dev/null || echo "BRAK /dev/spidev* - uruchom: sh $0 apply"
