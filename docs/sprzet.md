# Sprzęt ST-5060, rewizja 2

Wszystko poniżej dotyczy rewizji 2. Inne rewizje nie były sprawdzane.

Moduł MXCHIP EMW3162: STM32F205RG (1 MB flash, 128 KB RAM) i radio BCM43362 na SDIO.

| Element | Piny |
|---|---|
| Ekran zgodny z ST7565, 128x64 | SCK PB3, MOSI PB5, CS PA15, A0 PA0, RST PA11 |
| Podświetlenie | PA3 (TIM2_CH4) |
| Brzęczyk | PB8 |
| Przyciski, wciśnięty = 0, wymagają pull-up | EXIT PC6, góra PB14, dół PC2, MENU PC7 |
| Port RS | USART1: PA9 TX, PA10 RX, 9600 8N1 |
| Wi-Fi | PC8 do PC12, PD2 |

Start ekranu: `40 A1 C0 A6 A2 2F F8 00 26 81 1A AC 00 A4 AF`, kontrast `1A`.

Port RS idzie przez dwa tranzystory NPN (odczytane ze zdjęcia płytki, nie miernikiem), a odwrócenie sygnału robi płytka. PA9 w stanie niskim oznacza, że moduł nie dotyka linii.

Rola PA12 (oryginał trzymał 0) i PB11 (oryginał trzymał 1) jest nieznana. Na PB6 i PB7 skonfigurowane było I2C1, urządzenie nieustalone.

## Układ pamięci

| Adres | Co |
|---|---|
| 0x08000000 | bootloader |
| 0x08004000 | sieć, hasło, klucz aktualizacji, MAC |
| 0x08008000 | dziennik wersji |
| 0x0800C000 | ustawienia ekranu |
| 0x08010000 | wersja A, 448 KB |
| 0x08080000 | wersja B, 448 KB |

## Poprawki do NuttX

Na tym egzemplarzu przerwania SDIO od radia potrafiły ginąć, więc sterownik dodatkowo odpytuje radio co 30 ms. NuttX daje EMW3162 tabelę radia (NVRAM) od Particle Photon, z odwrotnie ustawionym przełącznikiem antenowym, co kosztowało ok. 20 dB w obie strony. `przygotuj.sh` wstawia wartości MXCHIP dla EMW3162, po czym sygnał wzrósł z -88 do -62 dBm. Sterownik radia w NuttX 13.1.1 wczytywał ramkę dłuższą niż bufor (tu 850 bajtów) i dopiero potem sprawdzał jej rozmiar, więc jeden duży pakiet w sieci mógł zamazać pamięć i zawiesić moduł. Nasza łatka takie ramki wyrzuca, zostawia zapas na zaokrąglenie do 64 bajtów, a przed każdym transferem czeka, aż radio zwolni linię D0. Gdyby szyna mimo to stanęła, moduł od razu robi restart. Skutek uboczny: pakiety większe niż ok. 800 bajtów (np. duży ping) zostają bez odpowiedzi. Radio dostaje też 400 ms na rozładowanie przed startem, a MAC jest czytany z sektora ustawień. Konfiguracja radia deklaruje dwie ścieżki antenowe, więc po połączeniu firmware mierzy sygnał na obu i zostaje przy lepszej (wynik jest w `--log`). Na naszym egzemplarzu obie wychodzą tak samo. Odbiór RS idzie przez DMA, bo przy ruchu Wi-Fi gubiły się bajty.
