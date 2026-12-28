# Uwagi o protokole

Pełny opis: [mdrobniu/tech-l7-rs-protocol](https://github.com/mdrobniu/tech-l7-rs-protocol). Tu jest tylko to, co zobaczyliśmy dodatkowo na prawdziwej listwie.

- Przywitanie, zmiana nastawy i powrót do harmonogramu działają na prawdziwym sprzęcie. Potwierdzenie nowej nastawy przychodzi po około 8 sekundach.
- Odpowiedź po 2 do 5 ms jest przyjmowana. Jedna pominięta odpowiedź zrywa rozmowę i trzeba zaczynać od przywitania.
- Bez łączności listwa co około 3 sekundy powtarza ostatnią ramkę ze skróconym nagłówkiem. Widziane warianty: `06 17 88 .. 03 02`, `06 17 88 .. 03 01` i `04 17 88 .. 03 02`.
- W nieużywanych przedziałach harmonogramu listwa przycina wartość 2000 do 350.
- Zmiana nastawy przełącza strefę z harmonogramu na stałą temperaturę.
