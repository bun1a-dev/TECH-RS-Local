# Instalacja

**Najpierw sprawdź rewizję.** Instrukcja dotyczy ST-5060 w rewizji 2, z modułem MXCHIP EMW3162. Na innej rewizji nie zdejmuj blokady, bo stracisz oryginalny program i możesz zostać z niedziałającym modułem.

Potrzebne: Linux, Raspberry Pi 4 (jako programator, 3,3 V) i trzy krótkie druty. Na Pi: OpenOCD z obsługą `bcm2835gpio` i logowanie przez SSH kluczem.

## 1. Budowanie

Pakiety: `git`, `python3` z venv, `make`, `gperf`, `arm-none-eabi-gcc` z newlib, `kbd` (czcionka `lat2-08`) i Liberation Sans.

```bash
./przygotuj.sh
```

```bash
./buduj.sh
```

Obrazy lądują w `build/out/`: `boot.bin`, `a.bin`, `b.bin`.

## 2. Druty

Wszystko **bez prądu**. Moduł EMW3162 trzymaj tak, żeby napis MXCHIP dało się czytać (antena po prawej).

| EMW3162 | Raspberry Pi 4 |
|---|---|
| SWDIO: dolny rząd, 3. od lewej | pin 36 (GPIO16) |
| SWCLK: górny rząd, 3. od lewej | pin 37 (GPIO26) |
| GND: dolny rząd, ostatni po prawej | pin 39 |

Pin 1 w Pi jest po przeciwnej stronie niż USB. Modułu nie zasilaj z Pi, ma mieć własne zasilanie. Styki muszą siedzieć pewnie, bo przerywający drut wygląda jak zepsuty układ.

## 3. Zdjęcie blokady: kasuje oryginał na zawsze

Skopiuj `tools/openocd-rpi4.cfg` na Pi i uruchom tam:

```bash
sudo openocd -f openocd-rpi4.cfg -c "init; halt; stm32f2x unlock 0; sleep 20000; shutdown"
```

Potem odłącz i podłącz zasilanie modułu.

## 4. Pierwsze wgranie i Wi-Fi

```bash
tools/pierwsze-wgranie.sh pi@ADRES_RASPBERRY
```

```bash
tools/wifi.sh pi@ADRES_RASPBERRY
```

Drugi skrypt pyta o sieć (2,4 GHz, WPA2), hasło i MAC z naklejki modułu, a przy pierwszym użyciu tworzy `ota.key`. **Zachowaj ten plik**: bez niego aktualizacja przez sieć nie zadziała i trzeba wrócić do drutów.

## 5. Podłączenie

Druty odepnij, a moduł podłącz do listwy tak, jak był. Po chwili w menu, w „Informacje”, pojawi się adres IP. Ustaw mu stały adres na routerze.

## 6. Home Assistant

Ustawienia, Urządzenia i usługi, Dodaj integrację, **ESPHome**: podaj adres modułu i port 6053. Moduł nie ogłasza się sam w sieci. Port otwiera się dopiero po zebraniu stref, zwykle po 30 do 60 sekundach od startu.

## Aktualizacje przez sieć

```bash
export TECH_HOST=ADRES_MODULU
```

```bash
tools/ota.py --rs-cisza
```

```bash
tools/ota.py
```

Sygnał Wi-Fi sprawdzisz w `tools/ota.py --log`, w linii „antena”. Celuj w -70 dBm lub lepiej, bo przy -88 moduł gubi sieć. Antena to ścieżka na krawędzi płytki EMW3162, więc nie kładź przy niej kabli ani metalu.

Nowa wersja ma trzy próby. Jeśli nie utrzyma się w sieci przez około 45 sekund, bootloader wraca do poprzedniej. Diagnostyka: `--info`, `--log`, `--strefy`, `--rs`.
