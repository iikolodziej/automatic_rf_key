# Weryfikacja wersji 0.1.0

## Wykonane kontrole

| Kontrola | Wynik |
| --- | --- |
| ESP-IDF 5.5.3, `esp32c6`, Windows, ustawienia podstawowe | Kompilacja i linkowanie zakończone powodzeniem. Obraz aplikacji 207 184 B |
| Ten sam cel, `sdkconfig.buttons`, `CONFIG_KEY_BUTTONS=y` | Kompilacja i linkowanie zakończone powodzeniem. Obraz aplikacji 207 232 B |
| Rozmiary obrazów | Oba mieszczą się w partycji aplikacji 1 MiB. Końcowe kompilacje bez ostrzeżeń kompilatora |
| `python tests/run.py`, GCC 15.2.0 UCRT64 | Osiem grup testów zakończonych powodzeniem, `-std=c11 -O2 -Wall -Wextra -Werror -pedantic` |

Aby odtworzyć kontrole, aktywuj środowisko IDF, upewnij się, że kompilator hosta jest w PATH, i wykonaj poniższe polecenia w czystym katalogu źródeł.

```sh
python tests/run.py
idf.py --no-ccache -DCCACHE_ENABLE=0 build
idf.py -B build-buttons -DSDKCONFIG=build-buttons/sdkconfig "-DSDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.buttons" --no-ccache -DCCACHE_ENABLE=0 build
```

Wyłączono lokalną pamięć podręczną kompilatora po zatrzymaniu pierwszego procesu w `ccache`. Rozmiary mogą różnić się przy zmianie wersji narzędzi i ustawień.

## Co rzeczywiście sprawdzają testy

1. Liczby dziesiętne, przepełnienia i dolne oraz górne granice.
2. Tworzenie, edycja i usuwanie profili, kolizje przypisań, błędne pola i zachowanie danych przy błędzie.
3. Wektory czasowe `lab` i EV1527, kolejność bitów i odmowa kodowania profilu `rolling`.
4. Zaokrąglenie słowa częstotliwości w krokach co 1 kHz, trzy konfiguracje modemu i wynik RSSI po obu stronach granicy znaku.
5. Statystyki wzorca, niewielkie odchylenia impulsów, odmienna grupa i obcięcie długiej grupy.
6. Odbiór linii CLI, CRLF, backspace, nadmiar argumentów, niedozwolone bajty i odrzucenie za długiej linii.
7. Adapter NVS z atrapą pamięci. Pierwsze uruchomienie, odczyt po zapisie, niespójny rozmiar, obca wersja, błędy inicjalizacji i zatwierdzenia.
8. Sterownik CC1101 z atrapami SPI, GPIO i zegara. Sekwencja stanów, adresowanie statusów, odtwarzanie PATABLE, brak gotowości, nieprawidłowy odczyt, awaria SPI, przekroczenie czasu i ponowna próba.

Testy nie uruchamiają FreeRTOS, RMT ani USB na komputerze. Atrapy służą do kontroli logiki i żądań sterownika. Nie modelują fizycznych właściwości pamięci flash, toru radiowego ani błędów elektrycznych.

## Do wykonania na sprzęcie

| Próba | Kryterium odbioru |
| --- | --- |
| Schemat płytki i zasilanie | Wszystkie piny faktycznie wyprowadzone i wolne, 3,3 V stabilne również przy TX |
| Start, USB i SPI | Terminal przyjmuje polecenia, `probe` przechodzi przy sprawnym radiu, po błędzie nadal działa `status` |
| NVS | Zmieniony profil przetrwa odłączenie zasilania oraz aktualizację samej aplikacji |
| RMT TX/RX | Czasy zmierzone na GDO0 zgodne z profilem, drugi zestaw wykrywa wzorzec z GDO2 dla każdej modulacji |
| Widmo i moc | Pomiar na wyjściu RF potwierdza częstotliwość, poziomy ASK, dewiację FSK, pasmo zajęte i ustanie emisji |
| Przyciski | Jedna seria na naciśnięcie, brak transmisji przy starcie, po wybudzeniu i przy przytrzymaniu |
| Zasilanie bateryjne | Oba tryby snu, pobór prądu, powtarzalność wybudzenia, ponowne połączenie USB |
| Brama | Potwierdzona zgodność odbiornika, rejestracja i próba według instrukcji producenta |

Przed próbami uzupełnij oznaczenia płytki, modułu radiowego i centrali, wersję oprogramowania oraz dane przyrządów. Przebieg prób opisuje [README](../README.md).
