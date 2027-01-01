# TECH-RS-Local

Własny firmware na moduł internetowy **TECH ST-5060 (WiFi RS)**. Listwa lub sterownik ogrzewania TECH z protokołem **TECH RS** działa z nim lokalnie w Home Assistant, bez chmury producenta.

*English: open replacement firmware for the TECH ST-5060 Wi-Fi module. It talks to TECH floor heating controllers that use the TECH RS protocol and exposes every zone to Home Assistant through the native ESPHome API, with no cloud. Docs are in Polish. Tested only on hardware revision 2 (MXCHIP EMW3162); other revisions may differ. Flashing permanently erases the original firmware.*

> **Uwaga: nie ma powrotu.** Oryginalny program jest zabezpieczony przed odczytem, a zdjęcie blokady kasuje go na zawsze. Nie ma kopii ani sposobu, żeby go przywrócić. Aplikacja i chmura TECH przestaną działać z tym modułem.

> **Uwaga: prąd.** W listwie jest 230 V, a w gnieździe RJ12 jest 12 V. Druty podłączaj przy odłączonym zasilaniu. Robisz to na własną odpowiedzialność.

## Co działa

- każda strefa jako termostat w Home Assistant: temperatura, nastawa, wyłączanie, harmonogram, informacja o grzaniu
- integracja przez wbudowane w HA **ESPHome** (port 6053), bez dodatków i brokera MQTT
- ekran, przyciski i brzęczyk modułu: zegar, lista stref, zmiana nastawy, ustawienia, ściemnianie po minucie
- aktualizacja przez sieć, podpisana kluczem, z automatycznym powrotem do poprzedniej wersji, gdy nowa nie wstanie

## Na czym sprawdzone

Jeden egzemplarz: ST-5060 (WiFi RS) w **rewizji 2**, z modułem MXCHIP EMW3162, i jedna listwa TECH z ośmioma strefami. Inne listwy TECH z protokołem TECH RS powinny działać tak samo, ale nie były sprawdzane. Odczyt i zmiana nastawy oraz powrót do harmonogramu są potwierdzone na sprzęcie. Wersja 0.5.12 przepracowała prawie cztery doby bez restartu i zerwania sieci. Wyłączanie i włączanie strefy **nie jest jeszcze sprawdzone**. Skrypty `tools/pierwsze-wgranie.sh` i `tools/wifi.sh` to uogólnione wersje tych, których użyłem, i w tej postaci też nie były jeszcze uruchamiane na sprzęcie.

**ST-5060 ma kilka rewizji.** Inne niż 2 nie były sprawdzane i mogą mieć inne piny albo inny procesor. Zanim cokolwiek skasujesz, otwórz obudowę i sprawdź, czy w środku jest EMW3162. Jeśli go nie ma, ten firmware nie jest dla Twojego modułu.

## Jak zacząć

1. [Instalacja](docs/instalacja.md): budowanie, druty, pierwsze wgranie, Home Assistant
2. [Sprzęt](docs/sprzet.md): piny, ekran, układ pamięci
3. [Uwagi o protokole](docs/protokol-uwagi.md): co wyszło w praniu ponad opis mdrobniu

## Bezpieczeństwo

API ESPHome działa tu **bez szyfrowania i bez hasła**, więc każdy w tej samej sieci może zmienić temperaturę. Trzymaj moduł w sieci domowej albo wydzielonej dla IoT i nie wystawiaj go do internetu. Hasło Wi-Fi leży w pamięci modułu otwartym tekstem i nie trafia do obrazu firmware. Klucz `ota.key` powstaje u Ciebie i nie należy go publikować.

## Podziękowania i licencje

- Protokół RS rozpracował [mdrobniu](https://github.com/mdrobniu/tech-l7-rs-protocol) (MIT). Bez tego projektu nie byłoby niczego powyżej.
- System: [Apache NuttX](https://nuttx.apache.org) 13.1.1 (Apache-2.0). `nuttx/nuttx-13.1.1.patch` zmienia jego pliki i pozostaje na tej samej licencji.
- Kod tego repozytorium: [MIT](LICENSE).
- Firmware radia BCM43362 należy do Broadcoma. Pobiera się razem z NuttX i nie ma go w tym repozytorium, dlatego nie ma tu gotowych obrazów do pobrania.

Projekt nie jest związany z firmą TECH Sterowniki. Nazwy należą do ich właścicieli.
