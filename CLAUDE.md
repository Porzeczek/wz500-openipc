# Zasady pracy z tym repozytorium

Kamery Annke WZ500 (płytka HC902, wariant 999B) na OpenIPC. Rozmowa z właścicielem
po polsku. Spis dokumentacji jest w `README.md`; przed zmianami przeczytaj właściwy plik z `docs/`.

## Praca

- Każdą skończoną zmianę od razu commituj i wypychaj. Sesje w chmurze działają w
  kontenerze, którego dysk może zniknąć między wiadomościami.
- Nie dodawaj zrzutów flasha, fabrycznych logów, `ipctool.yml` ani konfiguracji z kamer:
  zawierają hasła Wi-Fi, klucze Tuya i adresy MAC.
- Claude nie ma dostępu do kamer. Polecenia uruchamia właściciel i wkleja wynik.
- Kamera nr 3 wisi na słupie, na Wi-Fi i akumulatorze: ryzykowne próby rób na innej.

## Kamera: czego nie robić

- Nigdy nie nadpisuj `/usr/lib/majestic-af.so` przy działającym majestic (zawiesza całą
  kamerę). Zawsze `S95majestic stop`, `cp`, `md5sum`, `S95majestic start`.
- Piny IR-cut w majestic (`nightMode.irCutPin1/2`) muszą być puste, a „Find them for me”
  nieużywane: domyślne GPIO1_2/GPIO1_3 resetują kość silników.
- Nie przestawiaj na ślepo funkcji pinów (rejestry `0x100C…`, `0x112C…`, `0x120C…`).
- W programatorze nigdy nie zwieraj 3,3 V z 5 V. Tak padła kamera nr 2.

## Pułapki

- Bez trzech zapisów zegara (`docs/01-sprzet.md`) MS41959 odpowiada na odczyty, ale po
  cichu ignoruje zapisy.
- Producent numeruje GPIO od 1, to repo od 0 (jego 6 to nasze GPIO0_5).
- GPIO0_5 to diody czujników obiektywu, świecą przy stanie niskim. Nie zasila kości silników.
- Panel WWW zapisuje wgrywane pliki do `/`, nie do `/root`. Przy testach nadawaj wtyczce
  nową nazwę i podawaj md5, bo łatwo zainstalować starą wersję.
- `ipctool` podaje 256 MB RAM; naprawdę jest 128 MB.

## Budowanie wtyczki

- Źródła to łatki `plugin-patches/`, nakładane przez `git am` na OpenIPC/majestic-af,
  commit `de28df2`. Po zmianie w źródłach zaktualizuj i łatki, i `ptz/majestic-af.so`.
- Toolchain `arm-openipc-linux-musleabi` (gcc 13.3), potem `strip`. Przed wysłaniem uruchom `ctest`.
- Moduły kernela muszą mieć vermagic `4.9.37 mod_unload ARMv7 p2v8`.
