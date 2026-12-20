/*
 * ms419xx - narzędzie testowe dla 4-kanałowego sterownika silników MS419xx
 * w kamerze Annke WZ500 (IPC-E2A5Z18-W-B-TY, GK7205V300, płytka 999B)
 * pod OpenIPC.
 *
 * Wszystkie wartości odtworzone z fabrycznego firmware (sdk_app V3.2.13):
 *   - SPI: /dev/spidev1.0, mode 3 + LSB first (0x0B), 8 bit, 1 MHz
 *   - ramka zapisu: [reg, lo, hi], odczyt: [reg|0x40, x, x] -> lo, hi
 *   - zegar dla układu: pad 0x112C0048=0x1A03, CRG 0x12010108/0x12010104
 *     (ustawia wz500-init.sh; bez niego zapisy nie działają)
 *   - reset układu: GPIO1_3 (1 -> 0 -> 1, po 10 ms)
 * Potwierdzone na sprzęcie:
 *   A = 0x24/0x25 tilt  (1 = w górę),  VD GPIO1_6 (gpio14), PPW 0x0C0C/0x7878
 *   B = 0x29/0x2A pan   (0 = w prawo), VD GPIO1_7 (gpio15), PPW 0x0C0C/0x7878
 *   C = 0x04/0x05 zoom  (1 = oddala),  VD GPIO1_6 (gpio14), PPW 0x8A8A
 *   D = 0x09/0x0A focus,               VD GPIO1_7 (gpio15), PPW 0x8A8A
 *
 * Build: arm-linux-gnueabi-gcc -O2 -static -o ms419xx ms419xx.c
 */
#include <errno.h>
#include <fcntl.h>
#include <linux/spi/spidev.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

static const char *spidev = "/dev/spidev1.0";
static int spi_fd = -1;
static int sw_lsb = 0; /* odwracanie bitów programowo, gdy sterownik nie zna LSB_FIRST */
static int cs_change = 0; /* 1 = jak sdk_app; w OpenIPC trzyma CS po ramce i blokuje zapis */
static int cs_high = 0;
static unsigned spi_hz = 1000000;

static uint8_t rev8(uint8_t b) {
    b = (b & 0xF0) >> 4 | (b & 0x0F) << 4;
    b = (b & 0xCC) >> 2 | (b & 0x33) << 2;
    b = (b & 0xAA) >> 1 | (b & 0x55) << 1;
    return b;
}

static void die(const char *m) {
    fprintf(stderr, "BŁĄD: %s: %s\n", m, strerror(errno));
    exit(1);
}

static int spi_set(int lsb_hw, int csh) {
    uint8_t mode = SPI_MODE_3 | (lsb_hw ? SPI_LSB_FIRST : 0) | (csh ? SPI_CS_HIGH : 0), bits = 8;
    if (ioctl(spi_fd, SPI_IOC_WR_MODE, &mode) < 0) return -1;
    if (ioctl(spi_fd, SPI_IOC_WR_BITS_PER_WORD, &bits) < 0) return -1;
    if (ioctl(spi_fd, SPI_IOC_WR_MAX_SPEED_HZ, &spi_hz) < 0) return -1;
    return 0;
}

static void spi_open(void) {
    spi_fd = open(spidev, O_RDWR);
    if (spi_fd < 0) die(spidev);
    if (spi_set(!sw_lsb, cs_high) < 0) {
        if (sw_lsb || spi_set(0, cs_high) < 0) die("SPI setup");
        sw_lsb = 1;
        fprintf(stderr, "uwaga: sterownik nie obsługuje LSB_FIRST, odwracam bity programowo\n");
    }
}

static void xfer(uint8_t *tx, uint8_t *rx) {
    uint8_t t[3], r[3] = {0};
    for (int i = 0; i < 3; i++) t[i] = sw_lsb ? rev8(tx[i]) : tx[i];
    struct spi_ioc_transfer tr;
    memset(&tr, 0, sizeof tr);
    tr.tx_buf = (unsigned long)t;
    tr.rx_buf = (unsigned long)r;
    tr.len = 3;
    tr.speed_hz = spi_hz;
    tr.bits_per_word = 8;
    tr.cs_change = cs_change;
    if (ioctl(spi_fd, SPI_IOC_MESSAGE(1), &tr) < 1) die("SPI_IOC_MESSAGE");
    if (rx)
        for (int i = 0; i < 3; i++) rx[i] = sw_lsb ? rev8(r[i]) : r[i];
}

static void wr(uint8_t reg, uint16_t val) {
    uint8_t tx[3] = {reg & 0x3F, val & 0xFF, val >> 8};
    xfer(tx, NULL);
}

static uint16_t rd(uint8_t reg) {
    uint8_t tx[3] = {(reg & 0x3F) | 0x40, 0, 0}, rx[3];
    xfer(tx, rx);
    return rx[1] | rx[2] << 8;
}

/* ---- GPIO przez sysfs (numer liniowy linuksa, np. 14 = GPIO1_6) ---- */
static void gpio_write(int n, int v) {
    char p[64];
    snprintf(p, sizeof p, "/sys/class/gpio/gpio%d/value", n);
    int fd = open(p, O_WRONLY);
    if (fd < 0) {
        fprintf(stderr, "BŁĄD: %s nie istnieje - uruchom najpierw wz500-init.sh\n", p);
        exit(1);
    }
    if (write(fd, v ? "1" : "0", 1) != 1) die(p);
    close(fd);
}

static void sleep_us(long us) {
    struct timespec ts = {us / 1000000, (us % 1000000) * 1000};
    nanosleep(&ts, NULL);
}

/* ---- dane układu ---- */
struct init_reg { uint8_t r; uint16_t v; };
/* dokładna kolejność z MS419XX_Init_Register (sdk_app 0x1bf608) */
static const struct init_reg init_seq[] = {
    {0x20, 0x0F02}, {0x23, 0x0C0C}, {0x28, 0x0C0C}, {0x22, 0x0003},
    {0x27, 0x0003}, {0x24, 0x3600}, {0x29, 0x3600}, {0x25, 0x1AB5},
    {0x2A, 0x1AB5}, {0x00, 0x0F02}, {0x03, 0x8A8A}, {0x08, 0x8A8A},
    {0x02, 0x0001}, {0x07, 0x0001}, {0x04, 0x3600}, {0x09, 0x3600},
    {0x05, 0x1AB5}, {0x0A, 0x1AB5},
};
/* wartości odczytane po inicjalizacji w logu z fabrycznego firmware */
static const uint8_t dump_regs[] = {0x00, 0x02, 0x03, 0x04, 0x05, 0x07, 0x08, 0x09, 0x0A,
                                    0x20, 0x22, 0x23, 0x24, 0x25, 0x27, 0x28, 0x29, 0x2A};

/* mapa potwierdzona na sprzęcie (WZ500):
 *   A = tilt  (DIR 1 = w górę),   VD gpio14 (GPIO1_6)
 *   B = pan   (DIR 0 = w prawo),  VD gpio15 (GPIO1_7)
 *   C = zoom  (DIR 1 = oddala),   VD gpio14
 *   D = focus,                    VD gpio15 */
struct chan { char name; uint8_t psum, intct, ppw; int vd; const char *what; };
static const struct chan chans[] = {
    {'A', 0x24, 0x25, 0x23, 14, "tilt"}, {'B', 0x29, 0x2A, 0x28, 15, "pan"},
    {'C', 0x04, 0x05, 0x03, 14, "zoom"}, {'D', 0x09, 0x0A, 0x08, 15, "focus"},
};

static const struct chan *find_chan(const char *s) {
    for (unsigned i = 0; i < 4; i++)
        if ((s[0] | 0x20) == (chans[i].name | 0x20)) return &chans[i];
    fprintf(stderr, "nieznany kanał '%s' (A, B, C lub D)\n", s);
    exit(1);
}

static void vd_pulse(int n);
static int vd_on_init = 1;
static void cmd_init(void) {
    for (unsigned i = 0; i < sizeof init_seq / sizeof *init_seq; i++) wr(init_seq[i].r, init_seq[i].v);
    if (vd_on_init) { vd_pulse(14); vd_pulse(15); } /* przejęcie buforowanych rejestrów */
    int bad = 0;
    for (unsigned i = 0; i < sizeof init_seq / sizeof *init_seq; i++) {
        uint16_t v = rd(init_seq[i].r);
        int ok = v == init_seq[i].v;
        bad += !ok;
        printf("reg 0x%02X = 0x%04X  (fabrycznie 0x%04X) %s\n", init_seq[i].r, v, init_seq[i].v,
               ok ? "OK" : "<-- RÓŻNICA");
    }
    printf(bad ? "\nINIT: %d różnic - komunikacja SPI nie działa poprawnie.\n"
               : "\nINIT: wszystkie rejestry zgodne z fabrycznym firmware.\n", bad);
}

static void cmd_dump(void) {
    for (unsigned i = 0; i < sizeof dump_regs; i++) printf("reg 0x%02X = 0x%04X\n", dump_regs[i], rd(dump_regs[i]));
}

/* zeruje PSUM na wszystkich kanałach, żeby impuls VD nie ruszył innych silników */
static void all_idle(void) {
    for (unsigned i = 0; i < 4; i++) wr(chans[i].psum, 0x3400);
}

/* Ruch jak ms419xx_set_psum_icnt_register (sdk_app 0x1c0644):
 * PSUM = kroki na jeden impuls VD, INTCT = 25000 / kroki, a dla kanałów pan/tilt
 * (A, B) prąd 0x7878 na czas ruchu i 0x0C0C po nim.
 * vd = 0 oznacza impuls na obu liniach (gpio14 i gpio15). */
static void cmd_move(const struct chan *c, int dir, int steps, int bursts, int vd, long period_us,
                     int intct_arg) {
    if (steps < 1 || steps > 255) { fprintf(stderr, "steps: 1..255\n"); exit(1); }
    if (bursts < 1 || bursts > 2000) { fprintf(stderr, "bursts: 1..2000\n"); exit(1); }
    uint16_t intct = intct_arg > 0 ? (uint16_t)intct_arg : (uint16_t)(25000 / steps);
    int boost = c->name == 'A' || c->name == 'B'; /* pan/tilt: prąd 0x7878 na czas ruchu, jak sdk_app */
    all_idle();
    if (boost) wr(c->ppw, 0x7878);
    wr(c->intct, intct);
    uint16_t val = 0x3400 | (dir ? 0x0100 : 0) | (uint16_t)steps;
    printf("kanał %c: reg 0x%02X=0x%04X, 0x%02X=0x%04X (PPW 0x%04X), (%s), %d x co %ld us\n", c->name,
           c->psum, val, c->intct, intct, rd(c->ppw), c->what, bursts,
           period_us);
    wr(c->psum, val);
    if (!vd) vd = c->vd;
    for (int i = 0; i < bursts; i++) {
        gpio_write(vd, 1);
        sleep_us(100);
        gpio_write(vd, 0);
        sleep_us(period_us - 100);
    }
    all_idle();
    if (boost) wr(c->ppw, 0x0C0C);
    printf("koniec ruchu, 0x%02X=0x%04X\n", c->psum, rd(c->psum));
}

static void cmd_release(void) {
    /* wartości "silnik wyłączony" z sdk_app (0x1c039c..0x1c0440) */
    wr(0x23, 0x0C0C); wr(0x24, 0x0500);
    wr(0x28, 0x0C0C); wr(0x29, 0x0500);
    wr(0x03, 0x0C0C); wr(0x04, 0x0500);
    wr(0x08, 0x0C0C); wr(0x09, 0x0500);
    printf("wszystkie silniki zwolnione (prąd zmniejszony)\n");
}

/* próbuje kombinacji ustawień SPI; zapisuje tylko rejestry prądu (PPW).
 * W układach AN41908/MS419xx rejestry silników są buforowane i przejmowane
 * dopiero na zboczu VD, więc po zapisie dajemy impuls VD na obu liniach. */
static void vd_pulse(int n) {
    gpio_write(n, 1); sleep_us(200); gpio_write(n, 0); sleep_us(2000);
}
static void cmd_probe(void) {
    int ok_any = 0;
    for (int csc = 0; csc < 2; csc++)
        for (int csh = 0; csh < 2; csh++) {
            cs_change = csc; sw_lsb = 0;
            if (spi_set(1, csh) < 0) { printf("cs_change=%d cs_high=%d: tryb odrzucony\n", csc, csh); continue; }
            wr(0x23, 0x0C0C); wr(0x28, 0x0A0A); wr(0x03, 0x0C0C); wr(0x08, 0x0A0A);
            uint16_t r0 = rd(0x23);
            vd_pulse(14);
            uint16_t r1 = rd(0x23), r1b = rd(0x03);
            vd_pulse(15);
            uint16_t r2 = rd(0x23), r2b = rd(0x03), r2c = rd(0x28), r2d = rd(0x08);
            int ok = r2 == 0x0C0C || r2b == 0x0C0C || r1 == 0x0C0C || r1b == 0x0C0C;
            ok_any |= ok;
            printf("cs_change=%d cs_high=%d: bez VD 0x23=%04X | po VD gpio14: 0x23=%04X 0x03=%04X | "
                   "po VD gpio15: 0x23=%04X 0x03=%04X 0x28=%04X 0x08=%04X %s\n",
                   csc, csh, r0, r1, r1b, r2, r2b, r2c, r2d, ok ? "<-- DZIAŁA" : "");
        }
    puts(ok_any ? "\nZnaleziono działające ustawienie (patrz DZIAŁA)." : "\nŻadna kombinacja nie zadziałała.");
}

static void usage(void) {
    puts("użycie: ms419xx [-D /dev/spidevX.Y] [-c] [-H] [-s] KOMENDA\n"
         "  -c = cs_change jak w sdk_app, -H = CS aktywne wysokim, -s = LSB programowo\n"
         "  probe                    znajdź działające ustawienia SPI\n"
         "  init                     wpisz fabryczną inicjalizację i sprawdź odczyt\n"
         "  dump                     pokaż rejestry\n"
         "  read REG                 odczytaj rejestr (hex)\n"
         "  write REG VAL            zapisz rejestr (hex)  - ostrożnie\n"
         "  kanały: A=tilt (1=góra), B=pan (0=prawo), C=zoom (1=oddal), D=focus\n"
         "  move KANAŁ DIR [STEPS] [BURSTS] [VD_GPIO] [PERIOD_US] [INTCT]\n"
         "                           KANAŁ=A|B|C|D, DIR=0|1, domyślnie 64 kroki x 20,\n"
         "                           VD=0 (właściwa dla kanału: A,C=14, B,D=15), okres 25000 us,\n"
         "                           INTCT=25000/kroki (jak firmware fabryczny)\n"
         "  stop                     wyzeruj liczniki kroków\n"
         "  ircut 1|2                przełącz filtr IR-cut w jedną (1) lub drugą (2) stronę\n"
         "  vd GPIO [N]              same impulsy VD (bez zapisów), diagnostyka\n"
         "  release                  zwolnij silniki (jak fabryczne 'off')");
}

int main(int argc, char **argv) {
    int a = 1;
    for (;;) {
        if (a + 1 < argc && !strcmp(argv[a], "-D")) { spidev = argv[a + 1]; a += 2; }
        else if (a < argc && !strcmp(argv[a], "-c")) { cs_change = 1; a++; }
        else if (a < argc && !strcmp(argv[a], "-H")) { cs_high = 1; a++; }
        else if (a < argc && !strcmp(argv[a], "-s")) { sw_lsb = 1; a++; }
        else if (a < argc && !strcmp(argv[a], "-n")) { vd_on_init = 0; a++; }
        else break;
    }
    if (a >= argc) { usage(); return 1; }
    const char *cmd = argv[a++];
    spi_open();
    if (!strcmp(cmd, "probe")) cmd_probe();
    else if (!strcmp(cmd, "init")) cmd_init();
    else if (!strcmp(cmd, "dump")) cmd_dump();
    else if (!strcmp(cmd, "read") && a < argc) {
        uint8_t r = strtoul(argv[a], 0, 16);
        printf("reg 0x%02X = 0x%04X\n", r, rd(r));
    } else if (!strcmp(cmd, "write") && a + 1 < argc) {
        uint8_t r = strtoul(argv[a], 0, 16);
        uint16_t v = strtoul(argv[a + 1], 0, 16);
        wr(r, v);
        printf("reg 0x%02X <- 0x%04X, odczyt 0x%04X\n", r, v, rd(r));
    } else if (!strcmp(cmd, "move") && a + 1 < argc) {
        const struct chan *c = find_chan(argv[a]);
        int dir = atoi(argv[a + 1]);
        int steps = a + 2 < argc ? atoi(argv[a + 2]) : 64;
        int bursts = a + 3 < argc ? atoi(argv[a + 3]) : 20;
        int vd = a + 4 < argc ? atoi(argv[a + 4]) : 0;
        long per = a + 5 < argc ? atol(argv[a + 5]) : 25000;
        int intct = a + 6 < argc ? (int)strtoul(argv[a + 6], 0, 16) : 0;
        if (per < 1000) per = 1000;
        cmd_move(c, dir, steps, bursts, vd, per, intct);
    } else if (!strcmp(cmd, "stop")) { all_idle(); puts("stop"); }
    else if (!strcmp(cmd, "ircut") && a < argc) {
        /* filtr IR-cut na mostku H układu (rejestr 0x2C), jak sdk_app:
         * 0x6 albo 0x5 przez 250 ms, potem 0x4 (spoczynek) */
        int v = atoi(argv[a]) == 1 ? 0x6 : 0x5;
        wr(0x2C, 0x4); wr(0x2C, v); sleep_us(250000); wr(0x2C, 0x4);
        printf("IR-cut: impuls 0x%X\n", v);
    }
    else if (!strcmp(cmd, "vd") && a < argc) {
        /* same impulsy VD, bez zapisu rejestrów - diagnostyka */
        int n = atoi(argv[a]), cnt = a + 1 < argc ? atoi(argv[a + 1]) : 20;
        for (int i = 0; i < cnt; i++) { gpio_write(n, 1); sleep_us(100); gpio_write(n, 0); sleep_us(24900); }
        printf("%d impulsów VD na gpio%d\n", cnt, n);
    }
    else if (!strcmp(cmd, "release")) cmd_release();
    else { usage(); return 1; }
    return 0;
}
