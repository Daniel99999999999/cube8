# Analiza LED Cube 8×8×8

## Płytka, obudowa i porty

Sprawdziłem rysunki wyprowadzeń TQFP44 dla [ATmega32A, DS40002072A, s. 10](https://ww1.microchip.com/downloads/en/DeviceDoc/ATmega32A-DataSheet-Complete-DS40002072A.pdf#page=10) i [ATmega644PA oraz ATmega1284P, DS40002070B, s. 11](https://www.microchip.com/content/dam/mchp/documents/MCU08/ProductDocuments/DataSheets/ATmega164A_PA-324A_PA-644A_PA-1284_P_Data-Sheet-40002070B.pdf#page=11). Dla wariantów AU zgadzają się pozycje PA–PD, zasilania, RESET i oscylatora. Dostępność funkcji alternatywnych zależy od układu.

| Port / sygnał | Nóżki TQFP44 | Funkcja wg `legacy/cube8/main.h` i nowego HAL |
|---|---|---|
| PA0–PA7 | 37–30 malejąco | Magistrala danych D0–D7, bit x |
| PB0–PB2 | 40–42 | Adres zatrzasku y na wejściach dekodera 138 |
| PB3 | 43 | /OE, jedynka wygasza wyjścia |
| PB4 | 44 | Przycisk główny, aktywny stan niski |
| PB5–PB7 | 1–3 | MOSI, MISO, SCK. W aplikacji wejścia |
| PC0–PC7 | 19–26 | Bezpośrednie sterowanie warstwami z, jedynka włącza |
| PD0–PD1 | 9–10 | RXD, TXD lub RXD0, TXD0 |
| PD2–PD4 | 11–13 | LED czerwona, zielona, program |
| PD5 | 14 | Drugi przycisk, dawniej RS232 |
| PD6–PD7 | 15–16 | Nieużywane wejścia |
| RESET, XTAL2, XTAL1 | 4, 7, 8 | Zachowane funkcje dedykowane |
| VCC, GND, AVCC, AREF | 5/17/38, 6/18/28/39, 27, 29 | AVCC zasila również port A |

Bilans 32 GPIO obejmuje 20 linii wyświetlacza, pięć linii przycisków i LED, dwie linie UART, trzy ISP oraz dwa wolne wejścia. HAL najpierw ustawia /OE w stanie wysokim i wyłącza warstwy. Dwa kolejne zapisy JTD przy wyłączonych przerwaniach zwalniają PC2–PC5 z JTAG do resetu. W czasie resetu i ISP bezpieczeństwo zapewnia sprzęt. Należy potwierdzić podciągnięcie /OE do zasilania oraz rezystory ściągające linie sterujące warstw do masy.

**Istotna rozbieżność w ZIP.** W `cube/cube8/LED Cube.brd` znajduje się strona HTML z 5853 wierszami XML EAGLE. Z odczytanej listy sieci wynika, że IC2–IC9 to 74HC573D z pinem 1 na GND. Linie LE biegną do PB1, PB2 i PC2–PC7 układu IC14. Rezystory R2–R9 łączą się z PD7–PD2 i PB4–PB3. Są też drugi AVR, FT232RL i osiem IRF530. Taki układ jest niezgodny z mapą firmware. Na zdjęciach `cube_led_pcb_1.jpg` i `cube_led_pcb_2.jpg` widać inną płytkę z polami ROW0–ROW7, LAYER_SELECT i miejscem na dekoder. Zdjęcia nie potwierdzają typu zamontowanych układów ani ciągłości wszystkich ścieżek. Mapę z oryginalnego programu należy sprawdzić na egzemplarzu przed wgraniem.

## Co pokazała kompilacja pierwotnego projektu

Odtworzyłem kompilację starego środowiska `ATmega32` w osobnym katalogu. Zajętość wynosiła 10 742 B Flash i 184 B statycznego SRAM. Dziesięć komunikatów dotyczyło dziewięciu wystąpień w źródłach.

| Plik oryginalny i linie | Komunikaty | Ryzyko i sposób usunięcia w aktywnym kodzie |
|---|---:|---|
| `effect.c:593–597` | 2 | Przy i=0 następuje odczyt `snake[-1]`. LTO powtarza ostrzeżenie. Przesunięcie ogona w `trail` kończy się przy i=1. |
| `draw.c:419,506,529,549` | 5 | `memcpy` pomija kwalifikator volatile, w pierwszym wywołaniu dla obu argumentów. Kopiowanie do czytanego bufora grozi zmieszaniem dwóch klatek. Rozdzielono własność stron, a zamiana następuje w ISR co pełny cykl. |
| `draw.c:354` | 2 | Nieużywane lasty i lastz. Nowa linia całkowitoliczbowa obsługuje wszystkie kierunki i odcinek o zerowej długości. |
| `effect.c:1229` | 1 | Nieużywana zmienna z. Spirala korzysta z fazy i tablicy w pamięci programu. |

Osobno sprawdziłem błędy, których ta kompilacja nie sygnalizowała.

- `effect.c:1231–1239` przekazuje 16-elementową ścieżkę jako 28-elementową. W nowej wersji indeks fazy jest ograniczony maską do 32 elementów LUT.
- `effect.c:395,525` używa OR zamiast testu bitu, więc oba warunki są zawsze prawdziwe. `effect.c:634` kończy wypełnianie po 511 punktach i wielokrotnie losuje już zajęte pozycje. Nowy efekt odwiedza pełne 512 pozycji poprzez permutację.
- `draw.c:369–383` może dzielić przez zero przy stałym x. `gameoflife.c:100–102` otrzymuje ujemne reszty przy przejściu przez zero. Testy obejmują pionową linię i sąsiadów po drugiej stronie wszystkich trzech osi.
- `main.c:115–120` włącza wyjście RXD i początkowo wystawia niskie /OE. `bootwait` czeka na przycisk, a `main.c:215,235` aktywnie czeka na UART. `draw.c:404` implementuje nieskalibrowaną zwłokę, a `effect.c:131` wyłącza przerwania podczas rysowania. Usunięto te zależności z aktywnego programu.
- Definicje globalne w `cube.h:16,22` i `main.h:40–41` wymagały `-fcommon`. Dane należą teraz do konkretnych modułów. Stara czcionka i bitmapy wymagały zaprogramowania EEPROM. Nowy napis i wzory są w Flash.

Oryginalne pliki zachowały zawartość bajt po bajcie. Porównanie lokalnych źródeł z ZIP wykazało różnice zakończeń wierszy. Nowy projekt kompiluje wyłącznie `src/`, z `-fno-common`, `-Wall`, `-Wextra`, `-Wconversion`, `-Wsign-conversion` i `-Werror`. Wyłączenie LTO umożliwia kontrolę ramek stosu w plikach `.su`. Oryginał można odtworzyć poleceniem `pio run -d legacy/cube8 -e ATmega32`.

## Sterownik, czas i pamięć

| Układ | Flash / SRAM / EEPROM | Timer1 | Timer2 | JTD | Wolne timery |
|---|---|---|---|---|---|
| ATmega32A | 32 / 2 / 1 KiB | TIMSK, TIFR | TCCR2, OCR2, TIMER2_COMP | MCUCSR | 0 |
| ATmega1284P | 128 / 16 / 4 KiB | TIMSK1, TIFR1 | TCCR2A/B, OCR2A, TIMER2_COMPA | MCUCR | 0, 3 |
| ATmega644PA | 64 / 4 / 2 KiB | jak 1284P | jak 1284P | MCUCR | 0 |

`src/target.h` wybiera rodzinę rejestrów i kontroluje zgodność z kompilatorem. `src/hal.c` zawiera GPIO, timery, opcjonalne przerwanie USART i usypianie. W ATmega32A maski przerwań timerów współdzielą TIMSK, więc włączenie Timer2 zachowuje bity Timer1. USART ma rejestry bez cyfry i wymaga URSEL przy zapisie UCSRC. W rozszerzonych układach używany jest USART0. Wyjścia OC pozostają odłączone od pinów.

`src/frame.c` operuje na tablicy `bits[p][z][y]`, bit 0 oznacza x=0. Klatka BAM ma 256 B, monochromatyczna 64 B. `src/scan.h` utrzymuje dwie strony z czasami włączenia. Pętla główna zapisuje wyłącznie wolną stronę. Po barierze kompilatora ustawia jednobajtową flagę. ISR przełącza strony tylko przed p=0 i z=0. Do tego czasu kolejna próba pobrania zwraca pusty wskaźnik.

Timer1 pracuje w CTC bez preskalera. COMPA podnosi /OE, zeruje PC, wybiera stronę, ustawia następne terminy i przeładowuje osiem zatrzasków. Obliczenia adresów wykorzystują pierwszą część wygaszenia. Przejścia 0→1→3→2→6→7→5→4→0 zmieniają po jednym bicie adresu dekodera 138. Zbocze narastające opuszczanego wyjścia zapisuje odpowiadający mu wiersz. COMPB ustawia pojedynczą warstwę i dopiero potem opuszcza /OE. Przy jasności zero maska warstw zostaje zerowa, a /OE wysokie.

| Waga | Cykle świecenia przy 100% | Czas nominalny | OCR1A |
|---:|---:|---:|---:|
| 1 | 423 | 28,69 µs | 678 |
| 2 | 846 | 57,37 µs | 1101 |
| 4 | 1692 | 114,75 µs | 1947 |
| 8 | 3384 | 229,49 µs | 3639 |

Pełny cykl to `8 × (4 × 256 + 15 × 423) = 58 952` takty, czyli **250,13 Hz** przy 14,7456 MHz. Wygaszenie 256 taktów zajmuje 17,36 µs. Pierwotne 10 µs dawałoby ok. 147 taktów, za mało na najdłuższą ścieżkę COMPA. W trybie 1-bitowym osiem okresów po 7373 takty daje 249,99 Hz.

Od 25 do 100% przesuwa się termin COMPB, zachowując wagi 1/2/4/8. Poniżej 25% obraz jest dodatkowo przeliczany przed publikacją. Zmniejsza to liczbę rozróżnialnych poziomów, ale utrzymuje minimalny niezerowy impuls BAM na poziomie 106 taktów, około 7,19 µs. Nie stosowano pomijania całych klatek.

| Profil BAM | COMPA maks. | COMPB | Timer2 | Szacowane obciążenie timerami |
|---|---:|---:|---:|---:|
| ATmega32A | 201 taktów | 36 | 47 | 12,90% |
| ATmega1284P | 211 taktów | 36 | 47 | 13,44% |
| ATmega644PA | 205 taktów | 36 | 47 | 13,11% |

`tests/timing.py` liczy ścieżki z listingu AVR, wraz z wejściem sprzętowym, skokiem i RETI. Podane obciążenie nie uwzględnia wybudzeń, aplikacji ani opcjonalnego UART. Korekcja OCR1B wynosi 14 taktów dla 32A/644PA i 17 dla 1284P ze względu na zapis RAMPZ w COMPA. Po zmianie kompilatora trzeba ponownie sprawdzić listing. Kolizje przerwań i wybudzanie mogą zmieniać szerokość rzeczywistych impulsów.

Timer2 liczy `14 745 600 / 1024 / 144 = 100 Hz`. Terminy programowe są liczone z uwzględnieniem przepełnienia 16-bitowego licznika. Gdy animacja trwa dłużej niż jeden takt, program nie odtwarza serii zaległych klatek. Przyciski PB4 i PD5 są próbkowane po zdarzeniu zegara. Na ATmega32A na tych liniach brak PCINT. W pozostałych układach odczyt obu stanów zajmuje około 12–14 taktów plus wywołanie. Osobny ISR wymagałby również zapisu kontekstu, powrotu i pamięci stosu, a styki nadal wymagałyby filtracji czasowej. Wspólny filtr uznaje trzy zgodne próbki. Żadna pętla nie czeka aktywnie na pin, UART ani zwolnienie bufora.

ATmega32A ma po odjęciu 630 B danych statycznych 1418 B na stos i zapas. Suma raportów `.su` dla ścieżki main → player_render → effect_render → frame_box → frame_line → frame_set to 106 B. Z ISR COMPA daje 121 B. Orientacyjny budżet 256 B na stos pozostawia 1162 B rezerwy. To oszacowanie, bez pomiaru maksymalnego zajęcia stosu na fizycznym układzie. Nie ma zagnieżdżania ISR ani alokacji dynamicznej.

## Archiwum i efekty

Przejrzano osiem projektów i dwa zdjęcia. Liczby wpisów ZIP zawierają katalogi oraz materiały pomocnicze. Informacje o autorstwie i licencjach pochodzą z nagłówków i plików w ZIP.

| Katalog | Wpisy | Zawartość i powtórzenia | Autor i informacje o użyciu |
|---|---:|---|---|
| cube8 | 21 | AVR, efekty, rysowanie, czcionka, 27 pozycji sekwencji, HEX/EEP, tar.gz, zapis strony PCB | Christian Moen i Ståle Kristoffersen, 2011, [CC BY-NC-SA 3.0](../legacy/cube8/lisence.txt) |
| cube_pc | 20 | Wersja C z pthread, obsługa portu, powtórzone efekty cube8, dodatkowe funkcje 3D i fajerwerki | Brak osobnej deklaracji w sprawdzonych źródłach |
| CubeApp | 83 | Win32, port szeregowy, bitmapy, fala, spirala, wąż, tekst, zegar, mysz | Nicholas K. Schulze, brak jednoznacznej licencji w sprawdzonych plikach |
| Led_Cube_MK2 | 4 | C++, odbijane płaszczyzny, losowe rozszerzanie, helisa, deszcz i pulsowanie | Nick Schulze, zgoda w nagłówku i prośba o wskazanie autora i HowNotToEngineer.com |
| Led_Cube_MK2_ClOCK | 10 | Rozwinięcie MK2 o DS1307, TWI, zegar i obrót obwodu | Nick Schulze, jak MK2 |
| ledcube | 18 | C, litery, obroty, chód, pasy, obrysy, gwiazdy, eksplozja, fale, postacie | Andreas Fiessler (fornax), GPL-3.0-or-later |
| RGBCubeHNTE | 12 | RGB, fazy, migotanie, spirala i fala | Nick Schulze, zgoda w nagłówku i prośba o atrybucję |
| RGBCubeMK4 | 34 | RGB, atom, strzałki, eksplozja, Flip, Life, deszcz, fala, wąż, obrót, spirala, Wisps | Nick Schulze, deklaracja dla kostek RGB i prośba o wskazanie strony |

W nowym programie zastosowano własne aktualizacje krokowe. Warianty powtarzających się algorytmów współdzielą funkcje. Z archiwalnych projektów RGB i GPL nie włączano kodu ani gotowych grafik. Poniższe zestawienie podaje podobieństwo tematyczne i kolejność odtwarzania. Efekty odtwarzają motywy, czasy i grafiki nie są kopiami historycznej sekwencji.

| ID | Efekty w `src/effects.c` | Odpowiedniki w ZIP i praca na klatkę |
|---|---|---|
| 0–3 | Deszcz, iskry, płaszczyzny XYZ, pulsujący sześcian | cube8, MK2, CubeApp. 12 kropel ze śladem, do 22 iskier, 64 punkty lub 12 krawędzi |
| 4–7 | Spirala, podwójna helisa, sinusoida, fale koncentryczne | MK2, cube_pc i RGB. 8 wysokości lub 64 kolumny. Tablice faz i promieni w Flash |
| 8–11 | Pulsująca sfera, fajerwerki, wąż, kometa | cube_pc i MK4. Do 512 testów odległości, 26 kierunków lub ślad. Wąż przechowuje 12 punktów, 36 B |
| 12–15 | Atom, eksplozja, Life 3D, tekst CUBE 8 | MK4, cube8 i CubeApp. Trzy orbity, rozbieg promieni, B3/S23 z 26 sąsiadami, kolumny znaków z Flash |
| 16–19 | Obrót płaszczyzny, gwiazdy, kosmiczny rój, krocząca figura | cube_pc, ledcube, MK4. Linie i proste figury, 36 gwiazd. Rój ma własny wzór |
| 20–23 | Transfer, wypełnianie, wysokości, robak | cube8. 64 kolumny, do 512 punktów permutacji lub ruchomy ślad |
| 24–27 | Pulsowanie, schody, zawieszenie, pasek ładowania | cube8. Poziom całej kostki, przekątne, kolumny i kolejne warstwy |
| 28–33 | Przelot liter, kaskada, odbicie, wirujący znak, orbita, narożnik | cube8. Znak 5×7, ruch kolumn, punkt, obrót bitmapy, ślad i krawędzie |

Stan aktywnego efektu współdzieli unię 64 B. Najwięcej obliczeń wymaga Life, który przechowuje tylko poprzednią generację jednobitową. Efekty RGB wykorzystują w wersji monochromatycznej położenie, fazę i jasność. Zegar RTC, sterowanie myszą, transmisja klatek z PC, efekty wyłącznie kolorystyczne i pozostałe warianty archiwalne pozostają poza aktywnym programem.

## Weryfikacja na stole

1. Sprawdź sygnały, pull-up /OE, wyłączenie wszystkich warstw podczas resetu, zasilanie i zegar. Zacznij od profilu diagnostycznego.
2. Przy pojedynczej diodzie sprawdź kolejność x, y, z. Na /OE, PA i PB0–PB2 sprawdź czas ustalenia danych przed zboczem zatrzasku.
3. Na PC0–PC7 potwierdź brak nakładania się impulsów, również podczas publikowania kolejnej klatki. Sprawdź przebiegi za stopniami wykonawczymi.
4. W profilu BAM zmierz /OE przy poziomach 1, 2, 4 i 8, a następnie okres pełnego cyklu około 4 ms. Przy małej jasności i wzorcu naprzemiennych punktów oceń poświatę. Czasów przełączania rzeczywistych driverów nie zweryfikowano sprzętowo.
