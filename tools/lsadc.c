/* lsadc - odczyt przetwornika ADC (fotorezystor) przez /dev/lsadc (open_adc.ko).
 * Interfejs z openipc/openhisilicon kernel/adc/adc.h. Wypisuje kanały 0 i 1
 * co sekundę. Użycie: lsadc [liczba_odczytów]  (domyślnie 30)
 * Build: arm-linux-gnueabi-gcc -O2 -static -o lsadc lsadc.c */
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <unistd.h>

#define B 'A'
#define IOC_MODEL_SEL _IOWR(B, 0, int)
#define IOC_CHN_ENABLE _IOW(B, 1, int)
#define IOC_CHN_DISABLE _IOW(B, 2, int)
#define IOC_START _IO(B, 3)
#define IOC_STOP _IO(B, 4)
#define IOC_GET_CHNVAL _IOWR(B, 5, int)

int main(int argc, char **argv) {
    int n = argc > 1 ? atoi(argv[1]) : 30;
    int fd = open("/dev/lsadc", O_RDWR);
    if (fd < 0) { perror("/dev/lsadc (modprobe open_adc?)"); return 1; }
    int mode = 0; /* single step */
    if (ioctl(fd, IOC_MODEL_SEL, &mode) < 0) perror("model_sel");
    for (int c = 0; c < 2; c++) if (ioctl(fd, IOC_CHN_ENABLE, &c) < 0) perror("chn_enable");
    for (int i = 0; i < n; i++) {
        if (ioctl(fd, IOC_START) < 0) perror("start");
        usleep(20000);
        int c0 = 0, c1 = 1;
        int v0 = ioctl(fd, IOC_GET_CHNVAL, &c0);
        int v1 = ioctl(fd, IOC_GET_CHNVAL, &c1);
        ioctl(fd, IOC_STOP);
        printf("kanał0=%4d  kanał1=%4d\n", v0, v1);
        fflush(stdout);
        sleep(1);
    }
    for (int c = 0; c < 2; c++) ioctl(fd, IOC_CHN_DISABLE, &c);
    close(fd);
    return 0;
}
