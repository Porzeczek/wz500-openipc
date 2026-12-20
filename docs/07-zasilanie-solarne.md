# Zasilanie z akumulatora (solar)

Pomiar na sterowniku solarnym: kamera bierze **0,7–0,8 A przy 12 V** (≈ 9–10 W) w nocy,
z włączonym IR. Najwięcej pobierają diody IR, potem procesor z Wi-Fi; silniki tylko w ruchu.

## Bilans nocy

| | |
|---|---|
| ciemność w grudniu | ~15 h |
| pobór | ~0,8 A |
| potrzeba | **~12 Ah** |
| akumulator 17 Ah kwasowy przy -5 °C | realnie 70–80% pojemności, czyli 12–13 Ah |
| odcięcie przez sterownik (LVD) | zwykle ok. 11 V, przed pełnym rozładowaniem |

Wychodzi na styk albo poniżej, zwłaszcza z niedoładowanym akumulatorem.

## Co się dzieje, gdy zabraknie

1. Nad ranem sterownik odcina kamerę.
2. Rano słońce podładowuje akumulator, sterownik włącza zasilanie.
3. Przy starcie wszystko naraz chce prądu (procesor, sensor, Wi-Fi, bazowanie silników,
   IR na pełnej mocy w półmroku). Napięcie siada, majestic staje w trakcie startu,
   sterownik znów odcina i podłącza.
4. Po kilku nieudanych startach U-Boot uruchamia [tryb awaryjny](02-wgrywanie.md#tryb-awaryjny-failsafe):
   tylko sieć i SSH, bez obrazu. Pomaga zwykły `reboot`.

Ślad w logu: zegar sprzętowy nieczytelny (`hctosys: unable to read`), karta SD
niepoprawnie odmontowana, majestic urywa się w trakcie startu.

## Jak oszczędzić

- **Maksymalna jasność IR 50–60%** zamiast 100%: na obrazie prawie bez różnicy
  (automatyka ekspozycji wyrównuje), a to największy odbiornik.
- Dalekie diody IR tylko przy dużym zbliżeniu (`farir_zoom`, domyślnie tak jest).
- Mniej strumieni i klientów, wyłączony MJPEG i mikrofon.
- Most Wi-Fi na maszcie zamiast Wi-Fi kamery dokłada swój pobór (zwykle 2–4 W).

## Sterownik solarny

- **Próg ponownego załączenia (LVR)** ustaw wyżej, np. 12,6–12,8 V, żeby rano zasilanie
  nie „mrugało” przy słabym akumulatorze.
- Sprawdzaj napięcie akumulatora rano przed wschodem słońca: tyle zostaje zapasu po nocy.
