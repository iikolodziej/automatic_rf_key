# Automatic RF Key

Programowalny pilot i stanowisko do testów radiowych 433 MHz na **ESP32-C6 i CC1101**. Oprogramowanie napisano w C dla ESP-IDF 5.5.3. Przez USB można skonfigurować cztery profile, sprawdzić radio, zmierzyć RSSI i czasy impulsów oraz wysłać własną ramkę. W wariancie z przyciskami wystarczy później samo zasilanie.

**Stan projektu** · Obie konfiguracje przeszły kompilację dla ESP32-C6. Testy kodu przenośnego na komputerze zakończyły się powodzeniem. Sprzętu i konkretnej centrali nie przetestowano. Wersja podstawowa ma wyłączone przyciski. Żadna wersja nie nadaje przy starcie.

| Zastosowanie | Co działa w firmware |
| --- | --- |
| Testy laboratoryjne | Format `lab`, modulacje OOK, dwupoziomowa ASK i 2-FSK, 1–6 ramek w serii |
| Diagnostyka | Odczyt RSSI, czasy i wypełnienie impulsów, podobieństwo kolejnych grup, porównanie ze wzorcem `lab` |
| Odbiornik stałokodowy | Nadajnik `ev1527` OOK z ręcznie przypisanym identyfikatorem i komendą, wyłącznie dla zgodnych odbiorników |
| System zmiennokodowy | Profil informacyjny `rolling`. Próba nadania kończy się błędem `ESP_ERR_NOT_SUPPORTED` |

**Przed użyciem z bramą** ustal model i rewizję odbiornika radiowego, dopuszczone nadajniki i oficjalny sposób dodawania pilota. Sama częstotliwość 433,92 MHz nie oznacza zgodności. [Procedura weryfikacji i rejestracji](docs/rejestracja.md) wskazuje, które informacje trzeba odczytać z instrukcji centrali. Projekt nie implementuje kopiowania transmisji, pozyskiwania kluczy ani obchodzenia rejestracji.

## Sprzęt

- ESP32-C6 z wyprowadzonym natywnym USB Serial/JTAG i dostępnymi GPIO z tabeli albo ich zamiennikami.
- Moduł CC1101 z kwarcem **26 MHz**, dopasowaniem na 433 MHz, liniami GDO0 i GDO2 oraz anteną dla tego pasma lub odpowiednim obciążeniem pomiarowym.
- Stabilne zasilanie 3,3 V dla modułu radiowego, wspólna masa, krótkie przewody SPI, odsprzęganie przy module. Sprawdź wydajność regulatora płytki.
- Przewód USB z liniami danych. Opcjonalnie zwykła dioda LED z rezystorem szeregowym, np. 1 kΩ, i cztery przyciski chwilowe NO.
- Do walidacji przydają się drugi zestaw, analizator logiczny i przyrząd do pomiaru widma lub mocy.

```mermaid
flowchart LR
    PC[Terminal lub esptool] <-->|USB Serial/JTAG| MCU[ESP32-C6]
    BTN[4 przyciski opcjonalne] -->|GPIO i EXT1| MCU
    MCU --> LED[LED stanu]
    MCU <--> NVS[Profile NVS]
    MCU <-->|SPI2| RF[CC1101]
    MCU -->|RMT TX do GDO0| RF
    RF -->|GDO2 do RMT RX| MCU
    RF <--> ANT[Antena 433 MHz lub tor pomiarowy]
    V[Zasilanie 3,3 V] --> RF
    V --> MCU
```

### Domyślne połączenia

Liczby oznaczają **numery GPIO układu**, a nie pozycje na złączu płytki. Przed podłączeniem porównaj schemat i opis wyprowadzeń swojego modułu z [kartą ESP32-C6](https://documentation.espressif.com/esp32-c6_datasheet_en.pdf) i [tabelą GPIO Espressif](https://docs.espressif.com/projects/esp-idf/en/v5.5.3/esp32c6/api-reference/peripherals/gpio.html).

| Sygnał | ESP32-C6 | Druga strona | Uwagi |
| --- | --- | --- | --- |
| Zasilanie | 3V3 | VCC CC1101 | Nie podawaj 5 V na CC1101 ani jego wejścia |
| Masa | GND | GND CC1101 | Wspólna masa dla wszystkich sygnałów |
| SCLK | GPIO18 | SCK | SPI2, 2 MHz, tryb 0 |
| MOSI | GPIO19 | SI | Dane do radia |
| MISO | GPIO20 | SO / GDO1 | Dane i sygnał gotowości CHIP_RDYn |
| CS | GPIO21 | CSn | Aktywny niski, zalecane podciągnięcie do 3,3 V |
| TX | GPIO22 | GDO0 | Dane z RMT do radia, wejście tylko podczas TX |
| RX | GPIO23 | GDO2 | Zdemodulowany przebieg do RMT |
| LED | GPIO6 | Rezystor, LED, GND | Domyślnie aktywna stanem wysokim, bez obsługi WS2812 |
| Przyciski 1–4 | GPIO0, GPIO1, GPIO2, GPIO3 | Każdy zwiera własne wejście do GND | Podciąganie wewnętrzne, dla snu zalecane też zewnętrzne, np. 10 kΩ |
| USB | GPIO12 D−, GPIO13 D+ | Natywny port USB płytki | Zarezerwowany dla USB Serial/JTAG |

W `idf.py menuconfig` otwórz **Automatic RF Key**. Możesz zmienić każdy pin aplikacji, włączyć przyciski, odwrócić polaryzację LED lub wyłączyć ją przez `-1`. USB używa sprzętowo przypisanych linii. Zmiany GPIO wymagają ponownej kompilacji.

Program dopuszcza GPIO0–3, 6, 7 i 18–23. Dla przycisków wybierz 0–3, 6 lub 7 z domeny LP. Walidator odrzuca kolizje przed uruchomieniem radia. Pula omija piny startowe 4, 5, 8, 9, 15, piny USB 12 i 13, UART0 16 i 17, flash 24–30 i zależne od obudowy 10, 11, 14. Sprawdź lokalne połączenia płytki, zwłaszcza rezonator 32 kHz na GPIO0/1 i ewentualne zewnętrzne JTAG. Projekt nie zakłada modelu DevKit.

## Instalacja i pierwsze uruchomienie

1. Zainstaluj Git i [ESP-IDF dla ESP32-C6](https://docs.espressif.com/projects/esp-idf/en/v5.5.3/esp32c6/get-started/index.html). W Windows wybierz instalator Espressif i wersję 5.5.3 z narzędziami RISC-V. Otwórz przypisany do niej **ESP-IDF Command Prompt**. W Linux lub macOS po instalacji narzędzi systemowych z instrukcji Espressif możesz użyć poniższych poleceń.

```sh
git clone --branch v5.5.3 --recursive https://github.com/espressif/esp-idf.git
cd esp-idf
./install.sh esp32c6
. ./export.sh
```

2. Przejdź do katalogu projektu zawierającego `CMakeLists.txt`, `main/` i `components/`. W nowym terminalu zawsze aktywuj środowisko. Sprawdź `idf.py --version`.
3. Dla świeżej kopii ustaw cel i sprawdź konfigurację. Projekt domyślnie wybiera ESP32-C6. `set-target` odtwarza konfigurację, więc nie powtarzaj go przy zwykłej aktualizacji.

```sh
idf.py set-target esp32c6
idf.py menuconfig
idf.py build
```

4. Porównaj rozmiar i tryb flash z dokumentacją płytki. Domyślna kompilacja korzysta z 2 MB, DIO i 80 MHz. Zamknij inne terminale zajmujące port. Podstaw właściwy port zamiast `COM7` (np. `/dev/ttyACM0` na Linuksie).

```sh
idf.py -p COM7 flash
idf.py -p COM7 monitor
```

5. Otwórz port **natywnego USB**. Jeżeli płytka ma osobny mostek USB–UART, pokazuje on logi systemowe UART0 przy 115200 bit/s. CLI działa na USB Serial/JTAG, nawet gdy oprogramowanie wgrano przez mostek. Do wpisywania poleceń użyj terminala szeregowego z lokalnym echem, bez kontroli przepływu. W monitorze IDF wyjście to `Ctrl+]`.
6. Wpisz `help`, `status`, `probe`, `profiles` i `ref 1`. W ten sposób sprawdzisz interfejs i tor cyfrowy bez nadawania. Po podłączeniu terminala baner może być już niewidoczny.

**Wariant samodzielny** włącza się w menu przez `Enable four active-low buttons and EXT1 wake-up`. Gotowy zestaw ustawień dla świeżego, osobnego katalogu kompilacji można też zbudować poleceniem poniżej. Cudzysłów zachowuje listę plików w PowerShell i powłokach POSIX.

```sh
idf.py -B build-buttons -DSDKCONFIG=build-buttons/sdkconfig "-DSDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.buttons" build
idf.py -B build-buttons -p COM7 flash
```

**Aktualizacja przez USB** przy niezmienionym układzie partycji wymaga `idf.py build` i `idf.py -p COM7 app-flash` w tym samym wariancie (dla przycisków dodaj `-B build-buttons`). Zwykła aktualizacja aplikacji zachowuje partycję NVS. Wersja 0.1.0 używa pojedynczej partycji aplikacji bez OTA. Nie kasuj flash podczas zwykłej aktualizacji.

## CLI przez USB

Polecenia rozróżniają wielkość liter. Wpisuj jedną linię ASCII do 191 znaków, zakończ CR, LF albo CRLF. Terminal nie otrzymuje echa wpisywanych znaków. Poczekaj na `OK` lub `ERR` i następny znak `>`. Indeks `N` zawsze mieści się w zakresie 1–4.

| Polecenie | Wynik |
| --- | --- |
| `help` | Składnia i zakresy pól |
| `status` | Wersja, stan radia i NVS, wynik ostatniego użycia przycisku, przyczyna wybudzenia. Początkowe `last_button=ESP_ERR_NOT_FOUND` oznacza brak wyniku |
| `probe` | Reset CC1101, PARTNUM, VERSION, próba zapisu i odczytu CHANNR, powrót do uśpienia |
| `profiles` / `show N` | Lista profili lub szczegóły slotu, łącznie z ID |
| `create N pole=wartość ...` | Wypełnienie pustego slotu na bazie profilu laboratoryjnego bez przycisku |
| `set N pole=wartość ...` | Zmiana jednego lub kilku pól istniejącego profilu w jednym zapisie |
| `delete N` | Usunięcie profilu i zwolnienie jego przycisku |
| `ref N` | Symulacja profilu `lab` w pamięci, bez włączania toru RF |
| `rssi N` | Pomiar poziomu sygnału na częstotliwości profilu |
| `diag N S` | Odbiór przez `S` od 1 do 10 sekund, raport po zakończeniu |
| `tx N` | Jedna seria ramek danego profilu. To polecenie **włącza nadajnik** |
| `sleep radio` | Przejście CC1101 przez IDLE do SPWD. Kolejna operacja budzi radio |
| `sleep light` | Lekki sen MCU z wybudzeniem dowolnym przyciskiem |
| `sleep deep` | Głęboki sen MCU z ponownym startem po naciśnięciu przycisku |
| `defaults CONFIRM` | Zastąpienie wszystkich czterech profili domyślnymi danymi laboratoryjnymi. Pozostałe przestrzenie NVS nie są kasowane |

### Konfiguracja profili

Początkowo zajęte są wszystkie sloty. Każdy ma osobną nazwę `Lab1` do `Lab4`, syntetyczne ID, komendę 1, 2, 4 lub 8 i przypisany odpowiedni przycisk. Wspólne parametry początkowe to 433 920 000 Hz, OOK, 350 µs i 3 ramki. Liczby podawaj dziesiętnie, bez jednostki i bez spacji wewnątrz wartości.

| Pole | Dopuszczalne wartości |
| --- | --- |
| `name` | 1–19 drukowalnych znaków ASCII bez spacji i znaku równości |
| `hz` | 433150000–434690000 Hz. To zakres oprogramowania, bez gwarancji zgodności emisji z przepisami |
| `mod` | `ook`, `ask` lub `fsk` (2-FSK) |
| `proto` | `lab`, `ev1527` lub `rolling` |
| `id` | 0–1048575, 20 bitów. Wejście w tryb EV1527 wymaga jawnego, niezerowego ID w tym samym poleceniu |
| `cmd` | 0–15, cztery bity danych. EV1527 wymaga 1–15 i modulacji `ook` |
| `us` | 200–800 µs na jednostkę czasu T |
| `repeat` | 1–6 ramek łącznie w jednej serii |
| `button` | 0 odłącza przycisk, 1–4 przypisuje go wyłącznie do jednego profilu |

Przykład konfiguracji laboratoryjnej bez nadawania, przeznaczony dla nowej instalacji. Ostatnie trzy polecenia zastępują profil czwarty.

```text
set 1 name=TestOOK proto=lab mod=ook hz=433920000 id=12345 cmd=1 us=350 repeat=3
show 1
ref 1
set 2 name=TestASK mod=ask
set 3 name=TestFSK mod=fsk
delete 4
create 4 name=Rezerwa button=4 proto=lab id=12348 cmd=8
profiles
```

Przed przeniesieniem przycisku zwolnij go przez `set 1 button=0`. Zapis przechodzi walidację całego zestawu. Błąd w jednym polu odrzuca całe polecenie. Aplikacja publikuje zmienione profile w RAM dopiero po powodzeniu `nvs_commit`. Po restarcie sprawdza długość, wersję i pola rekordu. Dane są jawne w NVS i przez USB. Nie udostępniaj zrzutów flash, logów z identyfikatorami ani plików zawierających dane pilota.

## Test sprzętu i interpretacja wyników

1. **Bez zasilania** sprawdź orientację złączy modułu, masę i napięcie zasilania. Przed nadawaniem przygotuj właściwy tor antenowy lub obciążenie i tłumienie. Próby prowadź na własnym stanowisku, zgodnie z lokalnymi ograniczeniami mocy, pasma i czasu zajęcia kanału. Firmware nie mierzy mocy wypromieniowanej ani nie egzekwuje limitu czasu emisji w skali godziny.
2. **SPI** wykonaj `probe`. Oczekuj `part=00`, wersji różnej od 00 i FF i `SPI readback OK`. Odłączone radio powinno zgłosić błąd bez utraty dostępu do edycji profili.
3. **Wzorzec** dla domyślnego `ref 1` oczekuj 204 odcinków, `min_us=350`, `max_us=3500`, `total_us=152250`, `bursts=3`, `repeats=2` i `lab_matches=3`. To wynik obliczeń bez anteny.
4. **RX** sprawdź `rssi 1` i `diag 1 5`. W czasie pomiaru wyślij `tx 1` z drugiego, tak samo skonfigurowanego zestawu w kontrolowanym torze. Porównaj `peak_rssi`, `lab_matches` i `repeats` z pomiarem tła. Powtórz osobno dla ASK i FSK. Nie łącz wyjść antenowych bezpośrednio.
5. **TX** analizatorem logicznym zmierz GDO0. Dla domyślnego profilu początek ma 1750 µs stanu wysokiego i 350 µs niskiego. Potwierdź częstotliwość, moc, odchyłkę i koniec emisji miernikiem RF. `OK` oznacza ukończenie lokalnej operacji, nie potwierdzenie przez odbiornik.
6. **Praca autonomiczna** w wariancie z przyciskami odłącz komputer i zasil układ niezależnie. LED świeci podczas sesji TX lub pomiaru. Sprawdź jedno wysłanie na naciśnięcie, brak następnych serii przy przytrzymaniu i zachowanie ustawień po zaniku zasilania.
7. **Energia** sprawdź `sleep light` i `sleep deep` z puszczonymi przyciskami. Pierwsze naciśnięcie budzi układ. Puść i naciśnij ponownie, żeby wysłać. Po śnie port USB może wymagać ponownego podłączenia. Zmierz prąd całej płytki, w tym regulatora i mostka USB.

`pulses` liczy odcinki obu poziomów, `high` jest udziałem stanu wysokiego w czasie zarejestrowanych odcinków. `bursts` liczy grupy co najmniej czterech pełnych par impulsów, `repeats` zlicza podobieństwa do poprzedniej grupy, a `truncated` grupy przekraczające bufor analizy. Próbki RSSI są okresowe. Szczyt może wypaść między próbkami. Szum demodulatora również tworzy impulsy. [Szczegóły metody i ograniczenia](docs/technika.md).

## Kod stały, kod zmienny i rejestracja

W systemie **fixed code** ta sama komenda nadaje tę samą informację. W obsługiwanym wariancie EV1527 odbiornik musi zaakceptować nowy identyfikator. Samo ustawienie ID nie rejestruje pilota. W systemie **rolling code** dane autoryzacyjne zmieniają się między transmisjami, a odbiornik weryfikuje je zgodnie z protokołem producenta. Stały identyfikator nie wystarcza do wygenerowania prawidłowej ramki. Użyj zatwierdzonego nadajnika i procedury producenta. Bez oznaczenia centrali nie można bezpiecznie określić przycisku programowania, czasu ani sposobu potwierdzenia.

## Architektura

| Katalog | Odpowiedzialność |
| --- | --- |
| `main/` | Uruchomienie, walidacja GPIO, opcje Kconfig |
| `components/cc1101/` | SPI, reset, rejestry modemu, RSSI, kontrola stanu |
| `components/radio/` | Ograniczone czasowo sesje RMT TX/RX i powrót radia do snu |
| `components/rf_protocols/` | Typy danych, walidacja i kodowanie ramek |
| `components/rf_analyzer/` | Statystyki, porównanie czasów i weryfikacja wzorca |
| `components/profile_manager/` | Edycja, unikatowość przycisków i zapis rekordu NVS |
| `components/cli/` | Terminal USB, walidacja linii i wspólna blokada dostępu do radia |
| `components/power_manager/` | LED, przerwania GPIO, eliminacja drgań styków i wybudzanie EXT1 |
| `tests/` | Testy C11 na komputerze, atrapy NVS i SPI |
| `docs/` | [Opis techniczny](docs/technika.md), [rejestracja](docs/rejestracja.md) i [weryfikacja](docs/weryfikacja.md) |

Przerwanie RMT przekazuje kopię próbek przez kolejkę FreeRTOS. Zadanie analizuje dane poza przerwaniem. Polecenia CLI są wykonywane kolejno. W trakcie pomiaru terminal czeka na wynik, a obsługa przycisku nie kolejkuje transmisji za zajętą sesją. Radio przechodzi do SPWD po operacji. MCU zasypia na jawne polecenie.

## Testy na komputerze

Wymagany jest Python 3 i kompilator C11, np. GCC z MSYS2 UCRT64 w Windows. Z katalogu głównego uruchom `python tests/run.py` lub `python3 tests/run.py`. Zmienna `CC` może wskazywać inny kompilator hosta. Testy nie wymagają podłączonego radia. Zakres kontroli opisano w [raporcie](docs/weryfikacja.md).

## Rozwiązywanie problemów

| Objaw | Co sprawdzić |
| --- | --- |
| Brak portu albo same logi | Użyj przewodu z danymi i natywnego USB D−/D+. Zweryfikuj schemat płytki. Po śnie odłącz i podłącz USB |
| Brak widocznych wpisywanych znaków | Włącz lokalne echo terminala. Zakończ polecenie CR lub LF |
| Błąd GPIO w logu UART0 | Sprawdź duplikaty, listę dozwolonych GPIO i domenę LP przycisków w `menuconfig` |
| `ESP_ERR_TIMEOUT` lub `ESP_ERR_INVALID_RESPONSE` przy `probe` | Sprawdź zasilanie, masę, SO/SI, CSn i SCLK. Zmierz SO po opuszczeniu CSn. Po korekcie ponów `probe` |
| `ESP_ERR_INVALID_STATE` przy TX/RX | Sprawdź `status`, potem `probe`. Błąd sesji blokuje kolejne operacje do udanego testu |
| `ESP_ERR_INVALID_ARG` | Sprawdź składnię, zakresy, duplikaty pól, zajęty przycisk i to, czy slot istnieje |
| `ESP_ERR_NOT_SUPPORTED` | Sprawdź typ protokołu, dostępność przycisków lub użycie `ref` poza `lab` |
| Brak dopasowań, wysoki `truncated` lub `ESP_ERR_NO_MEM` w RX | Zweryfikuj GDO2, parametry obu profili, zakłócenia i odstęp od nadajnika. Przepełnienie kolejki unieważnia pomiar |
| Błąd NVS | Odczytaj `status`. Sprawdź zgodność schematu i partycji. Po świadomej decyzji o utracie profili użyj `defaults CONFIRM`. Błąd inicjalizacji samej partycji wymaga osobnej diagnostyki |
| Kompilacja zatrzymuje się w `ccache` | Spróbuj `idf.py --no-ccache -DCCACHE_ENABLE=0 build` w aktywnym środowisku IDF |

## PCB w KiCadzie i dalszy rozwój

W pierwszej rewizji przewidź złącze programowania, dostęp do BOOT i RESET, punkty pomiarowe SPI, GDO, 3V3 i masy oraz zworkę do pomiaru prądu. Zaplanuj odsprzęganie, krótki powrót prądu do masy, ochronę ESD USB i prowadzenie pary różnicowej według wytycznych Espressif. Oddziel część cyfrową od toru antenowego. Zachowaj strefy wolne od miedzi wymagane przez anteny modułów. Dla własnego toru 433 MHz uzgodnij impedancję z producentem PCB i użyj projektu odniesienia TI dla tego pasma. Dobierz regulator o małym prądzie spoczynkowym i zabezpieczenia właściwe dla wybranego ogniwa. Projekt nie zawiera jeszcze plików PCB.

Kolejne etapy to pomiary czułości i mocy na docelowych modułach, walidacja zgodności z oznaczonym odbiornikiem, pomiary energii i dobór automatycznego usypiania. Przed wdrożeniem produkcyjnym warto rozważyć ochronę ustawień, ograniczenie dostępu do CLI i podpisane aktualizacje z możliwością powrotu do poprzedniej wersji.
