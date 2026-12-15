# LED Cube 8×8×8 na AVR

Program uruchamia się autonomicznie od efektu deszczu. AVR oblicza obraz, jasność każdego z 512 wokseli i przebiegi BAM. Projekt używa C11, AVR-GCC i PlatformIO. Nie wymaga Arduino Core, komputera ani ESP32.

**Przed wgraniem potwierdź na PCB połączenie PB3 z /OE, PC0–PC7 z warstwami i częstotliwość kwarcu 14,7456 MHz.** Plik `LED Cube.brd` w archiwum przedstawia inne połączenia niż `cube8/main.h`. Firmware odpowiada mapie z nagłówka. [Różnice sprzętowe i analiza kodu](docs/ANALIZA.md).

## Budowanie

W terminalu PlatformIO w katalogu projektu można wykonać poniższe polecenia. Każde z nich tylko kompiluje program.

```sh
pio run
pio run -e ATmega1284P
pio run -e ATmega644PA
pio run -e ATmega32A-diag
pio run -e ATmega32A-uart
```

| Profil | Układ TQFP44 | Tryb po uruchomieniu | Flash | SRAM statyczny |
|---|---|---|---:|---:|
| `ATmega32A`, domyślny | ATmega32A-AU | BAM, sekwencja | 9414 B | 630 B |
| `ATmega32`, zachowana nazwa | ATmega32A-AU | jak wyżej | 9414 B | 630 B |
| `ATmega1284P` | ATmega1284P-AU | BAM, sekwencja | 9524 B | 630 B |
| `ATmega644PA` | ATmega644PA-AU | BAM, sekwencja | 9490 B | 630 B |
| `ATmega32A-diag` | ATmega32A-AU | 1 bit, wszystkie LED zgaszone | 8806 B | 234 B |
| `ATmega32A-uart` | ATmega32A-AU | BAM, opcjonalne polecenia RX | 9492 B | 631 B |

Wyniki dotyczą PlatformIO Atmel AVR 5.1.0 i AVR-GCC 7.3.0. Pliki wynikowe znajdują się w `.pio/build/<profil>/firmware.hex`. `platformio.ini` wybiera jednocześnie `board_build.mcu` i makro `CUBE_MCU`. Parametr `-D` jest równoważny dyrektywie `#define`. Samo makro nie wybiera plików startowych ani mapy pamięci linkera. `src/target.h` odrzuca błędne pary oraz nieobsługiwany zegar.

W konfiguracji pozostał USBasp z weryfikacją sygnatury i zapisu Flash. Nie ustawiono wartości fuse. Przed programowaniem zweryfikuj dostępność AVRDUDE i jego pliku konfiguracyjnego, właściwy zegar, dzielnik zegara oraz ewentualny bootloader. Kasowanie układu przez ISP może usunąć bootloader i zawartość EEPROM. Wgrywania nie testowano.

## Przyciski i diagnostyka

- PB4 wybiera kolejny efekt lub test.
- PD5 przełącza między animacjami i diagnostyką. Pierwszy test wygasza obraz.
- Jednoczesne naciśnięcie obu przycisków wstrzymuje lub wznawia animację. Odświeżanie pracuje dalej.
- PD2 sygnalizuje pauzę lub wygaszenie, PD3 pracę automatyczną, PD4 diagnostykę.

Testy przełączają się ręcznie w kolejności z `src/effects.h`. Są to kolejno wygaszenie, pełne światło, 512 punktów, 64 kolumny, osiem warstw, osiem rzędów zatrzasków, 16 poziomów, gradient, naprzemienne punkty do oceny poświaty oraz osie X/Y/Z o długości 8/6/4. Testy jasności wymagają profilu BAM. W profilu 1-bitowym każda wartość dodatnia zapala LED. Przed testem pełnego światła sprawdź wydajność zasilania i ograniczenie prądu.

## Opcjonalny UART

Domyślnie UART jest wyłączony. Profil `ATmega32A-uart` lub flaga `-DCUBE_UART=1` w wybranym profilu uruchamia odbiór na PD0, 38400 Bd, 8N1. Wejście ma podciąganie. Poziomy napięć modułu muszą być zgodne z AVR. PD1 jest zarezerwowany. Interfejs przyjmuje pojedyncze znaki, bez potwierdzeń. Przerwanie zapisuje ostatni znak do odczytu przez aplikację. Dla niezawodnego ręcznego sterowania wysyłaj pojedyncze polecenia z odstępem większym od czasu jednej aktualizacji. Nie ma trybu transmisji surowych klatek starego programu.

| Znak | Działanie |
|---|---|
| `n` / `p` | Następna / poprzednia animacja lub test |
| `A`–`Z`, `0`–`7` | Wybór efektów 0–25, 26–33 według tabeli w analizie |
| `s` / `r` / `l` | Sekwencja / losowanie / powtarzanie jednego efektu |
| spacja / `b` / `d` | Pauza / wygaszenie / diagnostyka. Powtórzenie wyłącza dany tryb |
| `+` / `-` | Jasność co 5 punktów procentowych, od następnej generowanej klatki |
| `>` / `<` | Szybciej / wolniej, cztery nastawy |

## Założenia programistyczne

1. Bez aktywnego oczekiwania, pętli opóźniających i blokujących odczytów UART. Bezczynny AVR przechodzi w Idle.
2. Timer1 obsługuje skanowanie. Timer2 dostarcza takt 10 ms. Terminy klatki, zakończenia animacji i eliminację drgań styków realizują liczniki programowe.
3. Dopuszczamy odczyt okresowy tylko wtedy, gdy osobne przerwanie i stos kosztowałyby więcej czasu i RAM, lub gdy pin nie ma odpowiedniego przerwania. Odczyt przycisków odbywa się raz na takt Timer2. Szczegóły kosztu są w analizie.
4. Operacje bitowe zapisujemy przez `1 << bit` lub `wartość >> bit`. W stałych liczbowych nie używamy przyrostka oznaczającego typ bez znaku. Przy większych obliczeniach dobieramy szerokość jawnie przed operacją.
5. Kod aplikacji nie zapisuje rejestrów AVR. Każda aktualizacja rysuje tylko jedną klatkę. `hal_acquire()` daje prawo zapisu, `hal_show()` je przekazuje. Nie wolno modyfikować przekazanego bufora.

## Testy

```sh
pio run -e ATmega32A -e ATmega1284P -e ATmega644PA -e ATmega32 -e ATmega32A-diag -e ATmega32A-uart
python tests/avr.py
python tests/timing.py
```

`tests/avr.py` używa symulatora CPU w AVR-GDB. `tests/timing.py` sprawdza kod maszynowy timerów w sześciu plikach ELF. Testy rdzenia można też wykonać natywnie przy użyciu kompilatora C11.

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -Isrc tests/core.c src/frame.c src/effects.c src/diagnostic.c src/player.c src/scan.c -o test-core
./test-core
```

Dla wersji 1-bitowej dodaj `-DCUBE_PLANES=1`. Oryginały, stary Makefile, plik licencji i wcześniejsza konfiguracja PlatformIO są w `legacy/cube8/` poza aktywną kompilacją.
