# Rejestracja w odbiorniku bramy

## Jak ustalić zgodność

Nie podano modelu odbiornika, rewizji centrali ani instrukcji producenta. Nie potwierdzono, że ten zestaw może sterować konkretną bramą. Radio bywa osobnym modułem wpiętym do centrali. Odczytaj oznaczenie tego modułu, jeżeli jest widoczne bez ingerencji w instalację. Czynności serwisowe zleć instalatorowi.

| Dane potrzebne przed rejestracją | Gdzie je sprawdzić |
| --- | --- |
| Model, wersja modułu, region | Tabliczka znamionowa lub dokumentacja montażowa |
| Rodziny dopuszczonych pilotów i kodowanie | Lista zgodności producenta odbiornika |
| Częstotliwość, modulacja, czasy i kolejność bitów | Dokumentacja konkretnego protokołu i odbiornika |
| Sposób nadawania nowych ID | Dokumentacja urządzenia lub administrator instalacji |
| Kanał, funkcja, sposób dodania i potwierdzenie | Rozdział instrukcji o rejestracji nowego nadajnika |
| Usunięcie tylko nowego pilota | Instrukcja zarządzania pamięcią nadajników |

Sformułowania „433 MHz” i „learning code” nie wystarczają do wyboru EV1527. Jeżeli producent wspiera tylko własne modele, wymaga kluczy, zmiennego kodu albo parowania określonym narzędziem, użyj jego oficjalnego pilota lub udokumentowanego interfejsu. Profil `rolling` służy wyłącznie do opisu i diagnostyki odbioru.

## Procedura dla udokumentowanego odbiornika EV1527

Poniższa lista określa miejsce tego firmware w procedurze producenta. Nie stanowi instrukcji dla konkretnej centrali.

1. Potwierdź zgodność z wariantem [EV1527](https://components101.com/sites/default/files/component_datasheet/EV1527-Datasheet.pdf) opisanym w [dokumentacji formatu](technika.md). Sprawdź, czy właściciel lub administrator może samodzielnie przypisać nowe ID.
2. Przygotuj wolny profil i użyj **nowego, autoryzowanego identyfikatora** dla własnego nadajnika. Nie przenoś danych z istniejącego pilota. Zapisz lokalnie parametry przydzielone do tej instalacji. W poniższym wzorze podstaw liczby dziesiętne zgodne z dokumentacją. Nawiasy ostre są oznaczeniami pól, urządzenie nie przyjmuje ich dosłownie.

```text
set 1 name=Brama proto=ev1527 mod=ook hz=<Hz> id=<ID> cmd=<komenda> us=<T> repeat=<liczba> button=0
show 1
```

3. Najpierw sprawdź generowany sygnał na odizolowanym stanowisku. Samo `set` nie powoduje transmisji. `button=0` odłącza fizyczny przycisk na czas konfiguracji.
4. Zabezpiecz obszar ruchu bramy zgodnie z jej instrukcją. Wybierz przewidziany przez producenta sposób **dodania pojedynczego nadajnika** i właściwy kanał. Nie używaj funkcji czyszczenia pamięci. Jeżeli procedura wymaga instalatora, przekaż mu konfigurację.
5. Gdy instrukcja wymaga aktywacji nowego pilota, `tx 1` wysyła jedną ograniczoną serię. Jeśli wymaga innego przebiegu, dłuższego przytrzymania, transmisji dwukierunkowej lub zatwierdzonego urządzenia, przerwij próbę i użyj obsługiwanego pilota.
6. Zarejestruj wynik podany przez **odbiornik**. Zakończ tryb programowania według instrukcji. Potwierdź przypisanie kanału i działanie poprzednich pilotów w warunkach podanych przez producenta. Dopiero wtedy ustaw `set 1 button=1` i przetestuj działanie samodzielne.

Usunięcie profilu z ESP32-C6 nie cofa jego rejestracji w centrali. W razie utraty pilota usuń jego uprawnienia procedurą odbiornika. W repozytorium i zgłoszeniach usterek nie umieszczaj rzeczywistych ID, danych dostępowych ani logów z prywatną konfiguracją.
