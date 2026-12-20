# OpenIPC on the Annke WZ500

A guide to replacing the stock (Tuya) firmware of the Annke WZ500 with
OpenIPC, including pan, tilt, zoom, focus, autofocus, presets and the IR-cut
filter.

> **Status:** tested on two cameras by their owner (one flashed with a
> programmer, one over UART). Not an official OpenIPC
> guide. You do this at your own risk; keep the backup from step 2 and you
> can always go back.

## 1. Is this your camera?

| | |
|---|---|
| sold as | Annke WZ500, 5 MP, 18x optical zoom, Wi-Fi PTZ |
| model (sticker / app) | `IPC-E2A5Z18-W-B-TY` |
| stock firmware | `V3.2.13-Tuya_231018` (other versions untested) |
| main board | `HC902-M16EV3-S335-V1.0`, variant `999B` |
| SoC / sensor | Goke GK7205V300 / Sony IMX335 |
| flash | FM25Q128A, 16 MB SPI NOR |
| motor driver | MS41959 |

If your board or flash chip differs, stop and ask in the OpenIPC community
first.

### Read this before you start

- **Wi-Fi under OpenIPC needs a driver built from source** (see `docs/05-wifi.md`,
  experimental); a cable is the reliable choice. It has no PoE: use its 12 V
  adapter, or a PoE splitter (802.3af, 12 V out, 5.5x2.1 mm plug), or a
  Wi-Fi client bridge / access point next to it.
- There is **no light sensor** fitted; day/night is decided from the picture,
  the sun's position or set times.
- The camera has to be **opened** (a few screws) for both methods below.

## 2. Back up the stock firmware first

The flash holds this camera's own data (MAC, calibration, cloud keys). Keep a
full 16 MB image of it before writing anything. It is the only way back.

**This image contains your Wi-Fi password, the camera's passwords and cloud
keys. Do not share it publicly.**

## 3a. Flash with a programmer (recommended, tested)

You need: a CH341A programmer (3.3 V; the black v1.7 board puts 5 V on the
data lines and needs a 3.3 V mod or adapter), a SOIC-8 clip, and software
such as NeoProgrammer, AsProgrammer or `flashrom`.

> **Warning: never put 5 V on the chip's VCC.** The chip stays on the board,
> so its VCC pin feeds the camera's whole 3.3 V rail, SoC included. If a
> CH341A modded to 3.3 V stops detecting the chip, fix the mod. Do **not**
> bridge 3.3 V to 5 V (a jumper or a wire) to "make it work": that powers
> the whole board from 5 V and can kill the SoC. On one camera this left a
> board that stops after `System startup` for good, on every U-Boot. An
> unmodded black CH341A (5 V on the data lines only) survived on another
> camera, but it is still out of spec. A known-good 3.3 V programmer is
> safest. Otherwise desolder the chip and program it off the board.

1. Unplug the camera. Clip onto the 8-pin chip marked `FM25Q128A`
   (on the sensor side of the main board), pin 1 to pin 1.
2. **Read** the chip twice and compare the two files: they must be identical.
   This is your backup.
3. Download the OpenIPC image for `gk7205v300`, NOR 16 MB, **ultimate**
   (openipc.org → firmware, or the full-image link from the installer there).
4. **Erase** the chip, then **blank check**. On this camera writing without a
   full erase fails.
5. **Write** the image and **verify**.
6. Remove the clip, connect Ethernet and power. The camera gets an address by
   DHCP: find it in your router. Web UI: `http://<camera>/`, user `root`,
   password `12345` (change it).

The first boot picks a random MAC address and stores it; every camera
flashed from the same image gets its own.

## 3b. Flash over UART (no programmer; tested on a second camera)

You need a USB-UART adapter at **3.3 V** (never 5 V), an Ethernet cable and
a TFTP server on your computer. The stock U-Boot waits 0 s, so instead of
interrupting it, load OpenIPC's U-Boot into RAM with
[defib](https://openipc.github.io/defib/) (a web page, Chrome/Edge/Opera).

1. The console is a row of three through-holes beside the Hi3881 Wi-Fi chip,
   on the CPU side of the main board (on the sensor side they sit next to
   the `HC902-M16EV3-S335` label). Counting from the end nearest the Wi-Fi
   antenna socket: **GND**, **camera RX** (to the adapter's TX), **camera
   TX** (to the adapter's RX). The mounting hole next to them is GND too and
   is easier to solder to. Leave the adapter's VCC unconnected. 115200 8N1.
   See `images/uart-pins-cpu-side.jpg`.
2. In defib choose `gk7205v300`, start, and power the camera on when asked.
   OpenIPC's U-Boot runs from RAM and gives you a console. Nothing is written
   to flash yet.
3. Backup. Do not use defib's *Dump Flash* button on this chip: it reads to
   RAM address `0x82000000`, but this SoC's RAM starts at `0x40000000`. The
   SD card does not work in this U-Boot either (`mmc write` and `fatload` time
   out). If you have no programmer, the practical backup is a programmer
   read later, or the defib command-line agent (`defib agent upload`, then
   `defib agent read`). Without a backup you cannot return this unit to the
   Tuya cloud; stock firmware itself is the same on every 999B board.
4. Start a TFTP server in the folder with the image, e.g. on Linux:

       sudo dnsmasq --no-daemon --port=0 --enable-tftp --tftp-root="$PWD"

5. In the console (use a free address for the camera, your computer's
   address as `serverip`):

       setenv ipaddr 192.168.1.201
       setenv netmask 255.255.255.0
       setenv serverip 192.168.1.2
       ping ${serverip}
       tftpboot 0x42000000 openipc-gk7205v300-ultimate-16MB.bin
       crc32 0x42000000 ${filesize}

   Check that the CRC matches your file, then:

       sf probe 0
       sf erase 0x0 0x1000000
       sf write 0x42000000 0x0 ${filesize}
       reset

   Do not cut power between `sf erase` and the end of `sf write`.

## 4. Add PTZ, zoom, focus and the IR-cut filter

Stock OpenIPC does not drive this camera's motors yet. Copy these files to
the camera (for example to `/root/ptz`) and run the installer:

| file | what |
|---|---|
| `install-ptz.sh` | installs everything below and sets majestic up |
| `majestic-af.so` | majestic plugin with the `ms419xx` motor backend |
| `spidev.ko` | SPI driver missing from the OpenIPC kernel |
| `webui-ptz.tar` | the web UI's PTZ controls (left out of this image) |
| `ms419xx.conf` | optional motor tuning, goes to `/etc/` |

    scp -O install-ptz.sh majestic-af.so spidev.ko webui-ptz.tar root@<camera>:/root/ptz/
    ssh root@<camera> sh /root/ptz/install-ptz.sh

After it, majestic homes the head (it runs into both end stops once and
rattles briefly: this is normal and what the stock firmware does at every
boot), then goes to preset 1 or the middle.

## 5. Settings

In the web UI (Settings):

- **Image**: hanging upside down, set both **flip** and **mirror** (a 180°
  turn). The PTZ arrows follow by themselves; do not use `panInvert` /
  `tiltInvert`.
- **Day / Night**:
  - pin **3** = *Night illuminator* (IR LEDs), pin **4** = *White light*;
  - mark pins **5, 10, 11, 14, 15, 30, 31** as *Don't try this one*;
  - leave the *IR-cut filter* coils **not set**, and **never run "Find them
    for me"**: the filter is on the motor chip, not on GPIO, and pins 10/11
    reset the motor chip. The red "cannot move the IR-cut filter" warning
    is expected; the plugin moves the filter.
  - switch day/night by **the sun's position** (enter your location) or set
    times: with no light sensor, switching back to day from the picture is
    unreliable at night.
  - white light: set it to *manual* to switch it from the web UI or the API.
- **Presets**: saved from the live view; they keep pan, tilt, zoom and focus. A
  go-to always arrives from the same side, so it lands where it was saved. After
  a reboot the camera homes the head and the lens (on the lens's own sensors)
  and returns to preset 1.

## 6. Home Assistant

Add the camera with the built-in **ONVIF** integration: video, PTZ and
presets (`onvif.ptz` with `move_mode: GotoPreset`). Sensors such as the CPU
temperature are on `http://<camera>/metrics`.

## 7. Known limits

- Wi-Fi works only with the driver built from source (see the Polish docs,
  `docs/05-wifi.md`); a cable or an outdoor Wi-Fi bridge is the reliable choice.
- The wide end of the zoom has to be measured once (`zoom_wide=` in
  `/etc/ms419xx.conf`); the tele end is the zoom sensor's edge.
- Night focus: infrared focuses elsewhere than daylight and the autofocus struggles
  in a noisy picture.
- Updating OpenIPC may need a matching `spidev.ko` until OpenIPC enables spidev for
  gk7205v300.

## 8. Going back to stock

Write your backup from step 2 the same way (erase, write, verify).
