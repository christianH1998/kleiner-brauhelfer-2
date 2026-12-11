# Endtest S21 (2026-12-11)

Stand: Arbeitskopie auf `feature-rezept-eingabe` nach ef307cb mit allen S21-Änderungen (nicht committet).
Testdatenbank: `Testdatenbank/kb_daten.sqlite` (SHA256 vor und nach allen Tests gleich:
`20D42647…40B1A`). App-Tests liefen auf einer Kopie im Scratchpad; INI vorher gesichert und danach
zurückgespielt.

## 1. Automatische Tests (kbh-dump)

| Test | Ergebnis |
|---|---|
| Regression `--migrate` gegen `build-win64/regression/vorher-s21.json` (Code ef307cb) | 3 Abweichungen, alle erwartet (siehe unten) |
| `--rundlauf-hopfen/-malz/-wasser/-nachiso/-farbmalz/-kalibrierung/-geraete/-vorbereitung/-waerme/-protokoll` | OK |
| `--rundlauf-abfuellart` (neu: Block 3a ohne Schnellgärprobe, Art 1/2/4/6b/3b mit `sreEnde`) | OK |
| `--rundlauf-braumodus` (neu: „Anstelltag 1“ je Sud mit Anstell-Hefe, 16 Sude) | OK |
| `--rundlauf-etiketten` | OK (die 4 „Fehler“-Zeilen sind gewollte Befunde der Prüfvorlage) |
| `--umkehrtest` | OK |
| `--braumodus` (Schrittlisten aller Sude) gegen `vorher-s21-braumodus.txt` | identisch |
| `--export2009` + `pruefe_export2009.py` + `orig-check` | OK, Original-Programm öffnet die Kopie |

Abweichungen der Regression (nur Sud 6 „helles Kellerbier“, Status Rezept):

- `erg_Alkohol` 0,39 → 5,40 %vol, `ZuckerAnteil` 206 → 0 g, `ZuckerProLiterVorschlag` 6,06 → 0 g/L.
- Ursache: Altdaten. Bei diesem Rezept steht „Restextrakt Jungbier“ auf der Stammwürze (14 °P), weil die
  Vorbelegung (SRE aus dem Vergärungsgrad) nie angewendet wurde. Bisher rechnete der Alkohol mit 14 °P
  (0,39 %vol) und der Zucker mit dem erwarteten Restextrakt. Jetzt rechnen beide mit `sreEnde`
  = min(SRE erwartet, SW Jungbier) = 4,2 °P: Alkohol plausibel, kein Zucker nötig, weil laut Jungbierwert
  noch 9,8 °P vergären. Neue Rezepte sind nicht betroffen (Vorbelegung setzt SW Jungbier ≈ SRE erwartet).

Testanpassung: Der Rundlauf „künstlicher Maischplan“ wählt jetzt einen Sud ohne Zuschütten-Zeile. Bei Sud 3
lag am Ende eine Farbmalz-Zeile (Teilschüttung), die in der Läuterruhe aufgeht und durch die angehängten
Testzeilen zum eigenen Schritt wurde (Schrittzahl 42 statt 40, datenabhängig, kein Programmfehler).

## 2. App-Test der Fehlerbehebungen (UI Automation)

| Bug | Prüfung | Ergebnis |
|---|---|---|
| 1 Rast | „+ Schritt“ im Maischplan: Typ Aufheizen, Name leer, grauer Platzhalter „Rast“ | OK |
| 1 Rast | Erster Listeneintrag „Gummirast“ setzt 39 °C / 20 min | zuerst **Fehler** (nur Name übernommen), behoben: `activated` statt `currentIndexChanged`; danach OK |
| 1 Rast | Zweiter Eintrag „Maltaserast“ setzt 45 °C / 30 min | OK |
| 5 Auswahl | Rezept „Berechnung“: Fokus + Mausrad + Pfeiltasten + Buchstabe → unverändert | OK |
| 5 Auswahl | Abfüllen „Abfüllart“: Mausrad ohne Fokus scrollt die Seite; mit Fokus Pfeile/Buchstaben/Mausrad → unverändert | OK |
| 2 Hefe | Braudaten: Zeile Hefe (Art, Name, Anzahl, empfohlen), Starter bei Trockenhefe ausgeblendet | OK |
| 2 Hefe | Art → Flüssighefe: Auswahl gefiltert (Testdatenbank hat keine Flüssighefe → leere Liste mit Hinweis), Abbruch → Art springt zurück | OK |
| 2 Hefe | Hefe per Knopf wechseln → Frage Vergärungsgrad; Strg+Z nimmt erst Vergärungsgrad, dann Hefe zurück | OK |
| 2 Hefe | Starter-Rest 1e-16 in Altdaten wurde „auf 0 gesetzt“ und löste die Vorbelegung der Anstellmenge aus (34 → 32 L, nicht rückgängig) | **Fehler**, behoben: Toleranz 0,005 L; Starter-Felder bleiben bei Trockenhefe sichtbar, solange eine Menge eingetragen ist |
| 2 Hefe | Braumodus „Hefe zugeben“: „Andere Hefe…“ → Anweisung sofort „Fermentis SafAle US-05 (1)“, Schritt bleibt | OK |
| 3 Anstellen | Braudaten „später“, 1 Tag → Braumodus ohne Verdünnen/Anstellwürze/Hefe zugeben, keine Nebenaufgabe Hefe; Endschritt nennt Datum | OK |
| 3 Anstellen | Braumodus „Hefe später zugeben…“ (2 Tage) → springt in den Endschritt, 28 → 25 Schritte | OK |
| 3 Anstellen | „Sud gebraut“: keine Gärverlauf-Einträge, Lagerabzug Hefe 0 | OK |
| 3 Anstellen | Reiter Hauptgärung danach: Hinweis „Jetzt anstellen…“ | zuerst **Fehler** (erst nach erneutem Laden sichtbar, ebenso die Bearbeitungsknöpfe – Altfehler), behoben: Auffrischen in `showEvent`; danach OK |
| 3 Anstellen | „Jetzt anstellen…“: Dialog mit Zeitpunkt/Menge/SW, erste Einträge in beiden Tabellen, Lagerabzug 2 von 4 | OK |
| 3 Anstellen | Braudaten danach gesperrt, „angestellt am 11.12.2026 07:35“ | OK |
| 4 Zucker | Ohne Schnellgärprobe oranger Hinweis „Endvergärung … geschätzt“; Restextrakt 4,2 → 193 g, 4,6 → 89 g, 5,0 → kein Zucker | OK |

## 3. Endtest der übrigen Funktionen (Rundgang)

Auf einem abgefüllten Sud (Test S15: Export hell August) geöffnet und geschlossen, ohne Absturz:
Rohstoffe, Ausrüstung, Brauübersicht, Statistik, Brauprotokoll, Ausdruck, Fertiges Bier, Etikett,
Einstellungen, Datenbank; Reiter Sudauswahl, Rezept, Braudaten, Hauptgärung, Abfülldaten, Nachgärung.
Sichtprüfung: Werte und Sperren wie vorher, Hefezeile gesperrt, kein oranger Hinweis bei aktiver
Schnellgärprobe.

Der Rundgang allein deckt die Vorgabe „alle Funktionen“ nicht ab. Deshalb folgt in Abschnitt 4 ein
Nachtest der übrigen Funktionen.

## 4. Nachtest der übrigen Funktionen (2026-12-11, zweiter Teil)

Vorbereitung: Testdatenbank und INI gesichert (SHA256 `20D42647…40B1A` bzw. `AB68CBA3…5F6F`). Getestet
wurde eine Kopie im Scratchpad; die INI zeigte vorübergehend auf die Kopie. Am Ende beide Hashes
unverändert. Bildschirm während des Tests: 540 × 1118 (logisch, 200 %), App mit `QT_SCALE_FACTOR` 0,35–0,5.

### 4.1 Automatisch

| Bereich | Schritte | Ergebnis |
|---|---|---|
| Migration 2009 → 2015 | `kbh-dump Testdatenbank\kb_daten_alte_Struktur.sqlite … --migrate`, Vergleich mit `baseline-ext-s05.json` (6 Sude, DB 2009) | bestanden: alle Daten erhalten, neue Felder nur als „neu“ gemeldet; Abweichungen nur `Woche`/`ReifezeitDelta` (Datum) und Sud 6 (bekannt, Abschnitt 1) |
| Rundweg Export 2009 → Migration | `--export2009` der Testdatenbank, Kopie wieder migriert, Vergleich mit dem Dump der Quelle | bestanden: Abweichungen nur in den Feldern, die der Export als Verlust meldet (Anlagenverfahren/Kühlart, Geräteangaben, Hefe-Vergärungsgrad, Malz-Zuordnung im Maischplan, Whirlpool-Modell → IBU-Anteile Sud 20 „Maibock“) |

### 4.2 App per UI-Automation

| Bereich | Schritte | Ergebnis |
|---|---|---|
| Sudauswahl: Anlegen | Anlegen → „Neuer Sud“, umbenannt | bestanden |
| Sudauswahl: Kopieren | Maibock → Kopieren → „Maibock Kopie“ | bestanden; **Befund B4**: leere Zusatzzeile bis zum Speichern („19 / 18“) |
| Sudauswahl: Teilen | Export hell August → Teilen 50 % → I/II | bestanden (B4 ebenso) |
| Sudauswahl: Löschen | „Endtest Neu“ → Löschen → Ja | bestanden |
| Sudauswahl: Filter | Text „Maibock“ (2 / 18), Status Rezept aus/an (12 / 19 → 19 / 19) | bestanden |
| Export | Weihnachtsbier als kbh, MMuM, BeerXML, Brautomat; Dateien geprüft (JSON/XML gültig) | bestanden |
| Import kbh | Rückimport der kbh-Datei, Vergleich in der DB | bestanden: Malz, Hopfen, Hefe, 6 Rasten, 3 Zutaten identisch |
| Import MMuM | Rückimport | bestanden (Formatgrenzen: 3 Rasten, Hefeanzahl aus Menge) |
| Import BeerXML | Rückimport | **Fehler (Altfehler des Originals)**: B1 Hopfenmenge 1000-fach zu klein, B2 alle Rasten Typ „Einmaischen“, B3 zusätzliche Einmaisch-Zeile; Hefeanzahl 0 (V2) |
| Speichern | nach Anlegen/Kopieren/Teilen/Import gespeichert | bestanden, Zusatzzeilen verschwinden |
| Abfüllen: 6 Abfüllarten | Sud 9 (gebraut, SGP 2,9 °P, Jungbier 2,9 °P, 21 L, CO₂ 6,5 g/L, 19,5 °C): Art 1 → 216 g (10,29 g/L); Art 2 → 216 g, 5,15 g/0,5 L; Art 3 ohne Speise 216 g, mit 1,0 L Speise 141 g; Art 4 Spunden → kein Zucker, Spundungsdruck 2,90; Art 5 Zwang → kein Zucker; Art 6 (Spunden + „fehlenden Restextrakt mit Zucker ausgleichen“) → 216 g, Titel „Zuckerausgleich beim Spunden“ | bestanden (141 g wie im Test zu S20b) |
| Statistik + CSV | Statistik geöffnet, „CSV exportieren…“ → Datei | bestanden (Semikolon, Dezimalkomma) |
| Kalibrierung | Ausrüstung → Kalibrieren (Ausbeute): Median 67,7 % aus 10 Suden, Historie; „In Anlage übernehmen“ → 64,0 → 67,7 % | bestanden; Beobachtung V1: geteilter Sud zählt doppelt |
| Datenbank-Bereinigung | Datenbank → Bereinigen, alle Schritte mit „Weiter“ | bestanden (meldet Malz ID 5 mit leerem Namen – Altdaten der Testdatenbank) |
| Wasseraufbereitung | Modul vorübergehend eingeschaltet (INI `Modules`), Rezept „Tittingdorfer Spezial“: Milchsäure 80 %, 1,0 mL/L | bestanden: gesamt 15,06 mL (HG 7,02 / NG 8,04), Restalkalität −30,03 |

### 4.3 Fortsetzung nach Wiederaufnahme der Sitzung

Die Windows-Sitzung war zwischendurch getrennt; die Tests wurden bei aktiver Sitzung (RDP) mit frischer
Kopie der Testdatenbank fortgesetzt.

| Bereich | Schritte | Ergebnis |
|---|---|---|
| Braumodus komplett | „Tittingdorfer Spezial“, Zeitraffer ×60: Vorbereitung übernommen, alle 33 Schritte mit „Sollwerte übernehmen“ | bestanden; **Befund V4**: fallende Temperaturstufe heißt „Aufheizen auf 50 °C“ (Abmaischen 76 → Läuterruhe 50 °C). Rezeptzeilen namens „Aufheizen“ erscheinen als Rast (Daten). Hopfen-Nebenaufgaben bleiben „JETZT fällig“, solange nicht „Erledigt“ gedrückt (wie O3) |
| Braumodus Zurück/Überspringen | Zurück → Schritt 32, Überspringen → 33 | bestanden |
| Braumodus Fortsetzen | Schließen und neu öffnen → Abfrage mit drei Knöpfen (Fortsetzen / Von vorn, Werte behalten / Neu beginnen); Fortsetzen springt zum übersprungenen Schritt „Hefe zugeben“ | bestanden |
| Sud gebraut + Lagerabzug | „Sud gebraut…“ → Status gebraut, Zutaten abziehen: Hefe 4 → 3, Hallertauer Tradition 12,2 → 4,5 g | bestanden; **Befund V5**: Lagerabzug-Dialog zeigt den Restbestand roh als „4.499999999999999“ |
| Heizquellen/Weckton | während des Zeitraffers ohne Fehler | nicht gezielt geprüft |
| Flüssighefe mit Starter (O8) | Rohstoffe → Hefe → Neu „Test Fluessighefe WLP“ (flüssig, obergärig, 2); Rezept-Sud: Art Flüssighefe → Auswahl zeigt nur die Flüssighefe; Starter 1,0 L / 10,0 °P | bestanden: Starterfelder erscheinen, Anstellmenge 31,2 → 32,2 L, Brix 10,3 |
| Rohstoffe | Malz, Hopfen, Zusätze: Neu anlegen und wieder löschen; Löschen eines verwendeten Hopfens → Rückfrage mit Sudliste, „Nein“ behält ihn | bestanden |
| Geräte | Ausrüstung → neues Gerät „Testtopf“ (Topf/Kessel, Ø 40 × 40 cm) → Volumen aus Maßen ≈ 50,3 L, Listeneintrag „≈ 50 L, Ø 40 × 40 cm“; wieder gelöscht | bestanden (π·20²·40 cm³ = 50,27 L) |
| Etikett: Vorlage/Prüfung | Sud 11 → „Etikettvorlage erstellen…“ → SVG mit 5 Platzhaltern, Vorschau mit Sudwerten, „Prüfung der Vorlage: Keine Probleme“ | bestanden |
| Etikett: Startposition | Bogen A4 70 × 36 (3 × 8), erstes freies Etikett Zeile 8 / Spalte 3, 20 Etiketten | Anzeige bestanden („ab Zeile 8, Spalte 3 ⇒ 2 Bögen“) |
| Etikett: PDF | „PDF“ → Datei gespeichert, Rückfrage „Startposition weiterschalten? … Zeile 7, Spalte 2“ | **Fehler B5**: das PDF hat 1 Seite und beginnt bei Zeile 1 / Spalte 1. Startposition (und Druckversatz) werden beim PDF ignoriert. Ursache: `DlgEtikett::toPdf()` zeichnet innerhalb von `gSettings->beginGroup("General")`, `startIndex()`/`versatz()` lesen dann unter `General/Etikett/…`. Die Rückfrage rechnet richtig (23 + 20). Druckvorschau nicht betroffen (Gruppe dort vor `exec` geschlossen) |
| Etikett: Absturz | Etikett-Fenster per UI-Automation (WM_CLOSE) geschlossen, während die modale Rückfrage offen war → Absturz (Heap, 0xc0000374) | durch das Testwerkzeug ausgelöst: per Maus/Tastatur nicht möglich, weil das Fenster während der Rückfrage gesperrt ist. Nur Beobachtung (V6) |
| Bewertung | Modul vorübergehend an; Sud 6 → neue Bewertung, 4 Sterne, Gesamteindruck, Farbe | bestanden (Liste zeigt 4) |
| Ausdruck | Vorlagen fertigesbier, spickzettel (mit Gerätestückliste), zusammenfassung | bestanden, Werte plausibel |
| Einstellungen: Kopie 2009 | Rückfrage „Ungespeicherte Änderungen → Speichern“, Verlustliste (14 Punkte), Datei gespeichert; Kopie: DB 2009, 16 Sude, `integrity_check` ok; wieder migriert und verglichen | bestanden: Abweichungen wie im automatischen Rundweg (4.1) |
| Plausibilität | Braudaten SW Anstellen 40 °P → „Wert prüfen … üblich 0 … 35 °P“; Korrigieren übernimmt nichts, Übernehmen übernimmt, Strg+Z → 7,5 | bestanden |
| Abschluss | Speichern, Programm beenden, neu starten, Sud laden, beenden | bestanden: DB-Datei vor/nach Neustart identisch (Hash), Bewertung gespeichert, Testeinträge entfernt |

Nach dem Test: INI zurückgespielt (Hash `AB68CBA3…5F6F`), Testdatenbank unverändert (`20D42647…40B1A`),
die beim Test angelegte Etikettvorlage aus `%APPDATA%\kleiner-brauhelfer\data\Etiketten` wieder entfernt.

Rezept-Modi (Hopfen/Malz/Wasser/Nachbrauen), Maischplan, Farbmalz-Zugabe und Undo sind durch die
Rundlauftests (Abschnitt 1) abgedeckt; per UI nicht erneut bedient. Motive und Testbogen der Etiketten
wurden nicht gesondert bedient (Rundlauf `--rundlauf-etiketten`).

## 5. Offene Punkte

Keine Fehler durch die S21-Änderungen. Neuer Fehler in einer früheren Fork-Stufe: **B5** (Etikett-PDF
ignoriert Startposition/Druckversatz, S19a). Vor dem Commit mit dem Anwender abzustimmen, ob B5 noch in S21
behoben wird (kleine Änderung: Einstellungsgruppe vor dem Zeichnen schließen). Alle Altfehler und
Verbesserungen mit Vorschlagsplan: `doc/claude/optimierungsliste.md`.
