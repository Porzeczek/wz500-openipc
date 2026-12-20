# Sprzęt

## Kamera

| | |
|---|---|
| sprzedawana jako | Annke WZ500, 5 MP PTZ Wi-Fi (na pudełku 18x, firmware ustawia 20x) |
| model | `IPC-E2A5Z18-W-B-TY` |
| fabryczny firmware | `V3.2.13-Tuya_231018` (producent płytki: Hank / "Hankvision") |
| procesor | Goke **GK7205V300** (bliźniak Hi3516EV300), 900 MHz |
| RAM | **128 MB** (U-Boot i kernel wykrywają 128 MiB; `ipctool` błędnie podaje 256M) |
| sensor | Sony **IMX335**, 5 MP, MIPI 4 linie |
| flash | 16 MB SPI NOR: FM25Q128A (dwie sztuki), XM25QH128C (trzecia) |
| silniki | **MS41959** (rodzina AN41908): 4 kanały krokowe + mostek filtra IR-cut, SPI |
| blok zoomu | `HK-8520A-MT-C048` z dwoma fotoprzerywaczami |
| płytka lamp | `XZ-079-02`, trzy sterowniki LED PT4115 |
| pierścień IR | `XKQJ-1023-04` |
| Wi-Fi | Hisilicon **Hi3881** na SDIO1, 2,4 GHz, 1x1 |
| Ethernet | 100 Mb, magnetyki `TMK 2250E`, **bez PoE** (zasilanie 12 V) |
| czujnik światła | **brak** (pole `CDS` puste) |

### Płytki

| płytka | wariant | uwagi |
|---|---|---|
| `HC902-M16EV3-S335 V1.0` | `999B` | dwie działające sztuki, wszystko w tym repo dotyczy tej płytki |
| `HC906-M16EV3-S335 REV1.0` | `999` | trzecia sztuka, uszkodzona (5 V z programatora), pinów nie weryfikowano |

Zdjęcia: [images/](../images).

## Konsola UART

Trzy otwory przelotowe obok układu Hi3881 (strona z procesorem). Po stronie sensora
leżą obok napisu `HC902-M16EV3-S335`. Licząc od strony gniazda anteny:

| otwór | sygnał | do konwertera |
|---|---|---|
| 1 | GND | GND |
| 2 | RX kamery | TX |
| 3 | TX kamery | RX |

Pobliski otwór montażowy też jest masą (łatwiej przylutować). **3,3 V, 115200 8N1**,
VCC konwertera zostaw niepodłączone. Zdjęcie: [images/uart-pins-cpu-side.jpg](../images/uart-pins-cpu-side.jpg).

Fabryczny U-Boot ma `bootdelay=0`, więc łatwiej zamiast niego wgrać do RAM U-Boota
OpenIPC przez [defib](https://openipc.github.io/defib/), zob. [02-wgrywanie](02-wgrywanie.md).

## Kość silników MS41959

### Interfejs

- `/dev/spidev1.0` (SPI1, kontroler `12071000.spi`), **tryb 3, LSB first, 1 MHz**.
- Ramka 3 bajty `[rejestr, lo, hi]`; odczyt: `rejestr | 0x40`.
- Kernel OpenIPC dla gk7205v300 nie ma `CONFIG_SPI_SPIDEV`; device tree ma już
  `spidev@0/1`. Moduł `spidev.ko` jest w `ptz/`.

### Uruchomienie (kolejność jak w fabryce)

| co | adres | wartość |
|---|---|---|
| zegar dla kości: pad | `0x112C0048` | `0x1A03` |
| zegar: CRG | `0x12010108` | `0x00B00100` |
| zegar: dzielnik | `0x12010104` | `0x081B4E82` |
| pady SPI1 | `0x120C0018` / `0x120C001C` | `0x1D02` / `0x1402` |
| chip select SPI1 | `0x12028000` | `0x8` |
| pady | `0x100C0084`..`0x100C0090` | `0x1001` |
| pady VD (GPIO1_6, GPIO1_7) | `0x100C0038` / `0x100C003C` | `0x1000` |

**Bez trzech pierwszych zapisów kość odpowiada wartościami domyślnymi, ale po cichu
ignoruje każdy zapis.** Tego nie widać w zrzucie rejestrów; to kosztowało najwięcej czasu.

Reset: **RSTB = GPIO1_3**, impuls wysoki–niski–wysoki po 10 ms.

Rejestry po inicjalizacji (fabryczne `MS419XX_Init_Register`):
```
0x20=0x0F02 0x23=0x0C0C 0x28=0x0C0C 0x22=0x0003 0x27=0x0003 0x24=0x3600
0x29=0x3600 0x25=0x1AB5 0x2A=0x1AB5 0x00=0x0F02 0x03=0x8A8A 0x08=0x8A8A
0x02=0x0001 0x07=0x0001 0x04=0x3600 0x09=0x3600 0x05=0x1AB5 0x0A=0x1AB5
```

### Kanały (kamera stojąca; zawieszona do góry nogami: majestic odwraca osie sam przy flip+mirror)

| kanał | rejestry PPW / PSUM / INTCT | oś | kierunek bitu | linia VD |
|---|---|---|---|---|
| A | `0x23` / `0x24` / `0x25` | tilt | 0 = góra | GPIO1_6 |
| B | `0x28` / `0x29` / `0x2A` | pan | 1 = prawo | GPIO1_7 |
| C | `0x03` / `0x04` / `0x05` | zoom | 1 = szeroko | GPIO1_6 |
| D | `0x08` / `0x09` / `0x0A` | ostrość | 0 = daleko | GPIO1_7 |

- Ruch to porcja kroków na każdy impuls VD (25 ms): `PSUM = 0x3400 | kierunek<<8 | kroki`,
  `INTCT = 25000 / kroki`, potem zbocze narastające na linii VD kanału.
- Wypełnienie (prąd): pan/tilt `0x7878` w ruchu, `0x0C0C` w spoczynku; obiektyw `0x8A8A`.
- Zakres: **pan 13280**, **tilt 4840** mikrokroków od oporu do oporu (głowica nie ma
  czujników, bazuje do mechanicznego oporu).

### Filtr IR-cut

Cewka filtra wisi na mostku MS41959, **rejestr `0x2C`**: `0x6` noc (filtr zdjęty),
`0x5` dzień, przez 250 ms, potem `0x4` (spoczynek). Żaden pin GPIO nim nie rusza.
**Domyślne piny IR-cut majestic (GPIO1_2/GPIO1_3) trafiają w reset kości silników:
muszą zostać puste.**

## Czujniki obiektywu

Blok zoomu ma dwa fotoprzerywacze (oba z tyłu bloku, przy sensorze):

| czujnik | GPIO | stan |
|---|---|---|
| zoom | **GPIO3_6** (pin 30) | 1 po stronie szerokiej; krawędź tuż przed oporem tele |
| ostrość | **GPIO3_7** (pin 31) | 1 po stronie „daleko”; krawędź ~2900–3300 mikrokroków przed oporem „blisko” |
| diody czujników | **GPIO0_5** | **stan niski = świecą** |

Taśma obiektywu ma 24 styki: 3 osobne ścieżki, 8 nieużywanych styków zwartych w
pole, 13 osobnych ścieżek. 16 sygnałów = 2 silniki × 4 + 2 czujniki × 4.

Producent numeruje GPIO **od 1** (jego „31, 32 i 6” to GPIO3_6, GPIO3_7, GPIO0_5).

## Światła

| co | pin | sterowanie |
|---|---|---|
| oświetlacz IR (pierścień) | GPIO0_3 (pin 3) | PWM0 (`0x12080000`), pad `0x100C000C = 0x1001` = funkcja PWM |
| białe światło | GPIO0_4 (pin 4) | PWM1, pad `0x100C0010` (`0x1001` = PWM, `0x1000` = GPIO) |
| dalekie diody IR (para u góry) | GPIO7_5 (pin 61) | stan wysoki = świecą |

Diody zasilają trzy PT4115 z wejściem ściemniania PWM. Rejestry PWM0:
`+0x0` okres, `+0x4` wypełnienie, `+0xC` sterowanie (`0x5` = włączony, ciągły).

## Wi-Fi Hi3881

- Zasilanie modułu: **GPIO0_0** w stanie wysokim (pad `0x100C0008 = 0x1D20`).
- Pady SDIO1, których U-Boot OpenIPC nie ustawia: `0x100C0060 = 0x1D54`,
  `0x100C0064`..`0x100C0074 = 0x1174`. Z nimi karta SDIO się wykrywa.
- Sterownik: [05-wifi](05-wifi.md).

## Piny, których nie ruszać

| pin | co |
|---|---|
| 0 | zasilanie Wi-Fi |
| 5 | diody czujników obiektywu |
| 10, 11 | GPIO1_2, GPIO1_3: reset kości silników |
| 14, 15 | linie VD silników |
| 30, 31 | czujniki obiektywu |
| 61 | dalekie diody IR (steruje nimi wtyczka) |

## Układ partycji fabrycznych

`sfc:192K(boot),64K(bootargs),1920K(kernel),1408K(rootfs),384K(config),11392K(data),1024K(huiyun)`
