# Test S22 – Verifikation der Befunde aus dem Endtest S21 (2026-12-11)

Stand: Arbeitskopie auf `feature-rezept-eingabe` nach a2476d7 (ext-s21) mit allen S22-Änderungen (nicht
committet). Befunde und Umsetzung: `optimierungsliste.md`, Abschnitt E.
Testdatenbank `Testdatenbank/kb_daten.sqlite`: SHA256 vor und nach allen Tests gleich (`20D42647…40B1A`).
App-Tests liefen auf einer Kopie im Scratchpad; die INI wurde vorher gesichert und danach byte-gleich
zurückgespielt (SHA256 `AB68CBA3…5F6F`).

## 1. Automatische Tests (kbh-dump)

| Test | Ergebnis |
|---|---|
| Regression gegen `build-win64/regression/vorher-s22.json` (Stand ext-s21) | keine Abweichungen |
| `--braumodus` gegen `vorher-s22-braumodus.txt` | eine geänderte Zeile, erwartet (V4: „Abkühlen auf 50 °C“ ohne Aufheizzeit) |
| alle 13 `--rundlauf-*` und `--umkehrtest` | OK |
| **neu `--rundlauf-s22`** | OK (9 Prüfungen) |

`--rundlauf-s22` prüft:

- Sudliste (`ProxyModelSud`) nach Kopieren, Teilen, Import kbh, Import BeerXML (alle Sude) und Import
  MMuM: Zeilenzahl = Zahl der Sude, keine Zeile ohne Namen (B4).
- BeerXML-Rundweg jedes Suds: Hopfenmengen ± 0,06 g (B1), Zeilenzahl und Typen des Maischplans (B2, B3),
  Hefeanzahl ≥ 1 (V2).
- Fremde BeerXML-Datei (Infusion / Infusion ohne Zugabe / Temperature): Rasttypen 0,1,1, Hopfen 25 g, Hefe 1.
- Kalibrierung: ein gebrauter Sud wird geteilt; Zahl der verfügbaren Werte und Ergebnis bleiben gleich,
  genau ein Teil wird als „Teil eines geteilten Suds“ ignoriert (V1).

Gegenprobe: Derselbe Test gegen den Core von ext-s21 gebaut meldet alle diese Fehler (Sudliste 18 statt
17 Zeilen usw., Hopfen 0,03 g statt 30 g, Maischplan eine Zeile zu viel, Hefeanzahl 0, Rasttypen 0,0,0,0,
Kalibrierung 13 → 14 Werte). Der Test erkennt die Fehler also.

## 2. Test in der App (UI-Automation, Kopie der Testdatenbank)

| Befund | Ablauf | Ergebnis |
|---|---|---|
| B4 | Sud „Maibock“ kopieren | Zähler „17 / 17“, keine leere Zeile (vorher „18 / 17“) – bestanden |
| O5 | Neuer Sud, „Hefe wählen…“ → US-05, dann Rückgängig / Wiederholen | Gabe weg / wieder da – bestanden |
| O2 | Anstellen „später“, Tage 1 und 3 | „1 Tag nach dem Brautag“, „3 Tage nach dem Brautag“ – bestanden |
| O3 | Braumodus „Maibock Kopie“ im Zeitraffer bis zum Endschritt, Gaben nicht quittiert | drei Zeilen grau „nicht bestätigt: …“, kein Alarm; Endtext „(1 Tag nach dem Brautag)“ – bestanden |
| O4 | Reiter Gärverlauf nach „Sud gebraut“ ohne Messwerte | leere Diagramme ohne Datumsachse / 01.01.1970 – bestanden |
| O5 | „Jetzt anstellen…“, dann Rückgängig / Wiederholen | 2 Gärverlauf-Zeilen + Anstellen weg (Hinweis wieder da) / wieder da – bestanden |
| O6 | Datenbank bereinigen bis zum letzten Test | „helles Kellerbier, SW 14, SW Jungbier 14, SRE erwartet 4,2“; „Vorbelegen“ → Liste leer – bestanden |
| B5 | Etikett „Test S15: Export hell August“, Bogen 3 × 8, Start Zeile 8 / Spalte 3, 20 Etiketten, PDF | 2 Seiten; Seite 1 ein Etikett bei x = 140 mm / y = 256 mm (unten rechts), Seite 2 19 Etiketten ab Zeile 1 – bestanden |
| V6 | Etikett-Dialog schließen, während „Startposition weiterschalten?“ offen ist | kein Absturz, App läuft weiter – bestanden |
| V3 | Ausrüstung bei Skalierung 0,6 in schmalem Fenster | vorher rechte Spalte 134 von 532 px; nach Änderung 274 von 475 px, Inhalt lesbar – bestanden |

Nicht in der App wiederholt (durch `kbh-dump` abgedeckt): B1–B3, V1, V2, V4.

## 3. Offen

- O1 Übersetzungen (1559 neue Texte je Sprache) und O7 Mausrad auf Spinfeldern: laut Anwender nicht gefordert.
- Hinweis: Beim Hauptfenster bei Skalierung 1 auf einem 540 px breiten Bildschirm ist das Fenster breiter
  als der Bildschirm (Mindestbreite ~650 px); nicht Teil der Befunde, nicht geändert.
