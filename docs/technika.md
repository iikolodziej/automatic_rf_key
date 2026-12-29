# Tor radiowy i organizacja oprogramowania

## Sesja CC1101

Sterownik używa dedykowanej magistrali [SPI2](https://docs.espressif.com/projects/esp-idf/en/v5.5.3/esp32c6/api-reference/peripherals/spi_master.html). Konfiguracja pochodzi z [karty CC1101, SWRS061I](https://www.ti.com/lit/ds/symlink/cc1101.pdf), w szczególności rozdziałów 10, 17, 19, 24, 27 i 29, oraz [noty TI DN022 o OOK/ASK](https://www.ti.com/lit/an/swra215e/swra215e.pdf).

1. `cc_init` wykonuje sekwencję stanów SCLK, SI i CSn przed przejęciem linii przez SPI. Krótkie odstępy 2 i 45 µs oraz 2 µs po SRES są realizowane lokalnie. Oczekiwanie na SO i kontrola stanu oddają czas procesora FreeRTOS.
2. `cc_probe` wysyła SRES, sprawdza IDLE, PARTNUM i VERSION oraz weryfikuje zapis wzorca 0x55 do CHANNR i przywrócenie zera. Każda transakcja czeka na niski poziom SO po opuszczeniu CSn, z limitem 10 ms. Rejestry statusowe są odczytywane ze znacznikiem BURST. Stan MARCSTATE wymaga dwóch zgodnych odczytów, z limitem pętli 20 ms i osobnym limitem gotowości na transakcję.
3. `cc_configure` programuje radio dla jednej operacji. Po SPWD wpisy PATABLE poza pierwszym mogą być utracone, dlatego sterownik ładuje je przed każdą sesją. Wartości zapisane przez SPI są sprawdzane odczytem.
4. `cc_start` uruchamia SRX lub STX z kalibracją przy wyjściu z IDLE. Po TX radio wraca do IDLE przed zwolnieniem wyjścia RMT. Sprzątanie sesji obejmuje SIDLE i SPWD. Gdy przejście do snu zawiedzie, kod próbuje resetu i ponownego uśpienia. Po błędzie operacji wykonaj `probe`. Przy fizycznej awarii magistrali oprogramowanie nie może zagwarantować wyłączenia nadajnika. W razie utrzymującej się emisji odłącz zasilanie stanowiska.

### Parametry początkowe

| Parametr | Wartość i uzasadnienie |
| --- | --- |
| Synteza częstotliwości | `FREQ = round(hz × 65536 / 26000000)`, CHANNR i FSCTRL0 równe zero. Dla 433,92 MHz wynik to `0x10B071`. Krok ok. 396,73 Hz, bez kompensacji tolerancji kwarcu |
| Tryb | PKTCTRL0 = 0x32, asynchroniczny strumień bez synchronizacji pakietowej. GDO0 w wysokiej impedancji przed TX, GDO2 jako wyjście danych RX |
| Filtr i modem | MDMCFG4 = 0xC8, MDMCFG3 = 0x83, ok. 101,56 kHz i 9,596 kBd. Modem próbkuje asynchroniczne wejście TX osiem razy na okres symbolu. Parametr `us` określa czasy RMT, nie zmienia tego zegara |
| OOK | MDMCFG2 = 0x30, PATABLE = 00 / 34, FREND0 = 0x11 |
| ASK | Ten sam demodulator amplitudy, PATABLE = 12 / 34. Oba poziomy mają niezerową amplitudę |
| 2-FSK | MDMCFG2 = 0x00, FREND0 = 0x10, DEVIATN = 0x35, dewiacja ok. ±20,63 kHz |
| Moc odniesienia | Wartości heksadecymalne 0x12 i 0x34 odpowiadają orientacyjnie −30 i −10 dBm dla referencyjnego toru TI 433 MHz. Moc rzeczywista zależy od modułu, dopasowania i anteny |
| RSSI | Rejestr zinterpretowany jako liczba ze znakiem, podzielony przez dwa, pomniejszony o typowy offset 74 dB. Wynik przybliżony z rozdzielczością 0,5 dB |

W ASK stan niski ma mniejszą moc, a w FSK reprezentuje jeden z tonów. Wypełnienie logiczne z RMT nie jest miarą czasu obecności nośnej. Przy pomiarach uwzględnij też czas między STX, początkiem przebiegu i SIDLE. Ustawienia AGC i filtru wymagają pomiaru dla konkretnego sprzętu.

## Ramki

Oba formaty używają pary stanów wysoki/niski, jednostki T z profilu i transmisji od najstarszego bitu słowa podanego w kolejności radiowej. Bit 0 trwa `T / 3T`, bit 1 trwa `3T / T`. Każda ramka jest budowana wyłącznie z jawnych parametrów profilu.

| Format | Początek | Treść | Koniec | Czas jednej ramki |
| --- | --- | --- | --- | --- |
| `lab` | 5T / T | 0xA7, ID 20 bitów, komenda 4 bity | T / 10T | 145T |
| `ev1527` | T / 31T | C0…C19, D0…D3 | Po ostatnim bicie | 128T |

W profilu `ev1527` C0 odpowiada bitowi 19 wartości `id`, D0 odpowiada bitowi 3 wartości `cmd`. Sprawdź konwencję numeracji w dokumentacji odbiornika. Dla `us=800` najdłuższy odcinek wynosi 24 800 µs. Maksymalny czas bufora TX wynosi 696 ms. Limit oczekiwania na zakończenie transmisji wynosi 850 ms. Układ nie obsługuje nadawania ciągłego ani wczytywania surowych nagrań.

## Analiza RX

[RMT ESP32-C6](https://docs.espressif.com/projects/esp-idf/en/v5.5.3/esp32c6/api-reference/peripherals/rmt.html) pracuje z rozdzielczością 1 MHz. Sterownik używa API kanałowego, 48 symboli i trybu częściowego odbioru bez DMA. Przerwanie kopiuje do kolejki maksymalnie 48 symboli naraz. Kolejka mieści osiem bloków. Dane nie są przetwarzane po przepełnieniu jako wiarygodny raport.

- Próg sprzętowego filtru krótkich impulsów wynosi 1 µs. Poziom trwający 6T kończy odbiór grupy. Ponowne uzbrojenie RX może zgubić początek kolejnego przebiegu.
- Grupę tworzą co najmniej cztery pełne pary wysoki/niski. Porównanie wymaga takiej samej liczby par i różnicy do ±25% dla każdego odcinka względem poprzedniej grupy. Trzy zgodne grupy dają dwa powtórzenia. Wynik nie identyfikuje protokołu i nie rozstrzyga, czy nadajnik używa kodu zmiennego.
- Wzorzec `lab` obejmuje nagłówek i 32 bity. Końcowy separator może zostać obcięty przez próg bezczynności, dlatego nie bierze udziału w dopasowaniu. Wzorzec lokalny `ref` obejmuje pełny separator w statystykach.
- Po 64 parach analizator zachowuje okno przesuwne na potrzeby wzorca, a po przerwie oznacza przepełnioną grupę jako obciętą. Grupa otwarta w chwili upływu czasu pomiaru nie zwiększa licznika zamkniętych grup.
- RSSI jest próbkowane po odczekaniu 5 ms na stabilizację, a w diagnostyce ponownie co około 20 ms. Wynik dotyczy całego okna. Bez sygnału występują losowe przejścia demodulatora. Brak dopasowania może wynikać z szumu, przesterowania, dryftu kwarcu, niewłaściwego T albo konfiguracji AGC.

## Trwałość i energia

W [NVS](https://docs.espressif.com/projects/esp-idf/en/v5.5.3/esp32c6/api-reference/storage/nvs_flash.html) aplikacja wykorzystuje przestrzeń `rf_key` i klucz `profiles`. Wersja 1 ma 148 bajtów, w tym 4 bajty wersji i cztery rekordy po 36 bajtów w układzie little-endian. Zmiana układu wymaga nowej wersji i przygotowania migracji. Brak klucza uruchamia inicjalizację. Nieprawidłowy rozmiar, wersja lub błąd NVS blokuje operacje profilowe. Kod nie kasuje całej partycji w odpowiedzi na błąd.

Mutex obejmuje dostęp CLI i przycisków do profili oraz sprzętu. Zadanie przycisków czeka na przerwanie GPIO, po 30 ms odczytuje stan, ignoruje kombinacje i czeka na zwolnienie. Po starcie i po wybudzeniu wymaga puszczenia przycisków. [EXT1](https://docs.espressif.com/projects/esp-idf/en/v5.5.3/esp32c6/api-reference/system/sleep_modes.html) korzysta z trybu ANY_LOW. W czasie snu [USB Serial/JTAG](https://docs.espressif.com/projects/esp-idf/en/stable/esp32c6/api-guides/usb-serial-jtag-console.html) może zniknąć lub wymagać ponownego podłączenia. W prototypie zasilanym bateryjnie sprawdź prądy upływu na wszystkich GPIO, stabilność CSn i podciąganie przycisków również podczas resetu.
