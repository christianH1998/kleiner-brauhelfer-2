# Optimierungsliste und Bugfix-Vorschlagsplan (Stand S21, 2026-12-11)

Ergebnis des Endtests S21 (`doc/claude/endtest-s21.md`). **Stand S22 (2026-12-11):** umgesetzt und
geprüft, siehe Abschnitt E und `doc/claude/endtest-s22.md`; O1 und O7 laut Anwender nicht gefordert. Priorität: hoch / mittel / niedrig. Aufwand: klein (< 1 h), mittel (halber Tag), groß.
Zeilennummern: Stand der Arbeitskopie S21.

## A. Fehler (Bugs)

| Nr. | Fundstelle | Beschreibung | Vorschlag | Prio | Aufwand |
|---|---|---|---|---|---|
| B1 | `kleiner-brauhelfer-core/importexport.cpp`, `importBeerXml`, Hopfen (~Z. 830) | BeerXML-Import übernimmt `AMOUNT` (kg) als g: 12,8 g Hopfen werden 0,0128 g. Altfehler des Originals (gleicher Code auf `master`). Der Export schreibt kg, Dry-Hop rechnet richtig ×1000. | `* 1000` wie bei Dry Hop; Rückimport-Test (Export → Import, Mengen gleich) | mittel | klein |
| B2 | `importexport.cpp`, `importBeerXml`, Rasten (~Z. 738) | Liest `TYP` statt `TYPE`, deshalb werden alle Maischschritte Typ „Einmaischen“ (0) statt Aufheizen/Zubrühen/Dekoktion. Altfehler des Originals. | `TYPE` lesen (BeerXML 1.0), Vergleich klein geschrieben bleibt | mittel | klein |
| B3 | `importexport.cpp`, `importBeerXml`, Rasten (~Z. 727–735) | Vor den Schritten wird immer eine eigene Zeile „Einmaischen“ (Temperatur des 1. Schritts, 10 min) angelegt. Ist der 1. Schritt selbst Einmaischen/Infusion, steht er doppelt da. Altfehler. | Zusatzzeile nur, wenn der 1. Schritt kein Infusion-Schritt ist, sonst den 1. Schritt als Einmaischen übernehmen | niedrig | klein |
| B4 | Reiter Sudauswahl (`tabsudauswahl.cpp`, `ProxyModelSud`), `Brauhelfer::sudKopieren` | Nach Kopieren, Teilen oder Importieren zeigt die Sudliste je Vorgang eine leere Zeile, bis gespeichert wird (Zähler „21 / 19“). Ursache offen; nicht geprüft, ob das Original das auch zeigt. Wirkung: nur Anzeige, nach dem Speichern weg. | Ursache klären (Proxy übernimmt eingefügte Zeile vor dem Setzen der Werte?); zuerst im Original nachstellen | niedrig | mittel |
| B5 | `kleiner-brauhelfer/dialogs/dlgetikett.cpp`, `toPdf()` (~Z. 753–783) | PDF-Export der Etiketten ignoriert Startposition und Druckversatz (immer ab Zeile 1, Spalte 1). Ursache: Zeichnen innerhalb von `gSettings->beginGroup("General")`; `startIndex()`/`versatz()`/`druckerName()` lesen dann unter `General/…`. Die Rückfrage „Startposition weiterschalten?“ rechnet aber mit der richtigen Startposition, schaltet also falsch weiter. Fork-Fehler aus S19a; Druckvorschau nicht betroffen. | Gruppe nur um das Lesen von `DefaultPrinterEtikette`/`exportPath` legen und vor `onPrinterPaintRequested` schließen (wie in `printPreview`) | hoch | klein |

## B. Verbesserungen (Bedienung, Texte, Konsistenz)

| Nr. | Fundstelle | Beschreibung | Vorschlag | Prio | Aufwand |
|---|---|---|---|---|---|
| O1 | `translations/kbh_*.ts` | Neue S21-Texte fehlen in den Übersetzungen; Pluralformen erscheinen als „Tag(e)“ | lupdate/linguist-Lauf, Pluralformen pflegen | mittel | mittel |
| V1 | Kalibrierung (`kleiner-brauhelfer-core/kalibrierung.cpp`) | Ein geteilter Sud geht mit beiden Teilen in Median/Mittel ein (gleiche Braudaten zweimal) | Teile eines Suds nur einmal werten (z. B. gleiches Braudatum + gleiche Messwerte, oder Kennzeichen beim Teilen) | niedrig | mittel |
| V2 | `importexport.cpp`, `importBeerXml`, Hefe (~Z. 847) | BeerXML-Import setzt die Hefeanzahl auf 0 (MMuM: aus der Menge geschätzt) | wie MMuM vorbelegen (⌈Menge / 20 L⌉) | niedrig | klein |
| V3 | Dialog Ausrüstung (`dlgausruestung.ui`) | Bei schmalem Bildschirm wird die rechte Spalte abgeschnitten, die Knöpfe „Kalibrieren…“ sind nicht erreichbar (keine Scrollleiste) | rechte Spalte in eine Scrollfläche legen bzw. Mindestbreite | niedrig | klein |
| V4 | `kleiner-brauhelfer-core/brauablauf.cpp` (~Z. 470) | Braumodus: eine fallende Temperaturstufe heißt „Aufheizen auf 50 °C“ (z. B. Abmaischen 76 °C → Läuterruhe 50 °C) | bei tRast < tVorher „Abkühlen lassen auf …“ bzw. Wartezeit statt Heizschritt | niedrig | klein |
| V5 | `kleiner-brauhelfer/dialogs/dlgrohstoffeabziehen.cpp` (Z. 23/27) | Lagerabzug-Dialog zeigt Mengen roh mit `QString::number`, z. B. „4.499999999999999“ (Punkt, Gleitkommarest). Altfehler des Originals | `QLocale().toString(wert, 'f', n)` mit Nachkommastellen je Einheit | niedrig | klein |
| V6 | `dlgetikett.cpp`, `nachDruckFragen` (~Z. 1481) | Wird der Etikett-Dialog geschlossen, während die Rückfrage offen ist, stürzt die App ab (nur über UI-Automation/WM_CLOSE auslösbar, per Maus gesperrt) | Rückfrage mit `QPointer<DlgEtikett>` absichern | niedrig | klein |
| O2 | Braudaten, „Anstellen später“ (`tabbraudaten.cpp/.ui`) | „1 Tage nach dem Brautag“: Einheit ist fester Text | Einheit je nach Wert „Tag/Tage“ setzen | niedrig | klein |
| O3 | Braumodus (`dlgbraumodus.cpp`), Sprung in den Endschritt | Nach dem Sprung stehen alle übersprungenen Hopfengaben als „JETZT … fällig seit n min“ (Altverhalten) | übersprungene Nebenaufgaben beim Sprung als erledigt anbieten oder ausblenden | niedrig | mittel |
| O4 | Gärverlauf (`tabgaerverlauf1.cpp`, `tabgaerverlauf2.cpp`, Diagramme) | Nach Sud-Wechsel kurz die Achsen des vorigen Suds bzw. 01.01.1970 bei leeren Tabellen (Altverhalten) | leere Diagramme ohne Datumsachse zeichnen | niedrig | klein |
| O5 | Hefe wählen ohne Gabe (`tabbraudaten.cpp`), „Jetzt anstellen…“ (`hefeanstellen.cpp`) | Neue Hefegabe und erste Gärverlauf-Zeilen sind nicht mit Strg+Z rücknehmbar (wie alle `append()`) | eigenes Undo-Kommando für Zeilen anlegen | niedrig | mittel |
| O6 | Datenbank-Bereinigung (`dlgdatabasecleaner.cpp`) | Rezepte mit „Restextrakt Jungbier“ = Stammwürze (Vorbelegung nie angewendet, z. B. Testdatenbank Sud 6) zeigen beim Abfüllen 0 g Zucker | solche Werte melden bzw. Vorbelegung neu setzen | niedrig | klein |
| O7 | Spinfelder (`widgets/doublespinbox*.cpp`, `spinbox*.cpp`) | Spinfelder ändern ihren Wert per Mausrad, sobald sie den Fokus haben (Qt-Standard, wie vor Bug 5 bei den Auswahlen) | bei Bedarf denselben Schutz wie `ComboBox::setNurAuswahlliste` | niedrig | klein |

## C. Optimierungen (Code/Leistung)

Beim Endtest keine Befunde (keine spürbaren Wartezeiten; der einzige Absturz war durch das Testwerkzeug ausgelöst, V6).

Erledigt im Nachtest: O8 (Flüssighefe mit Starter geprüft, bestanden).

## D. Vorschlagsplan für die nächste Stufe (S22)

0. **B5 Etikett-PDF** (hoch, klein): vor dem Commit von S21 mit dem Anwender klären, ob er noch in S21
   behoben wird; sonst als erster Punkt von S22. Test: PDF mit Startposition Zeile 8 / Spalte 3 →
   2 Seiten, erstes Etikett unten rechts.
1. **S22a Import BeerXML** (B1, B2, B3, V2): ein Block in `importBeerXml`, isoliert, kleines Risiko.
   Test: neuer Rundlauf „Export → Import“ für kbh/BeerXML/MMuM in `kbh-dump` (Mengen, Rasttypen, Anzahl
   Zeilen). Da es Altfehler des Originals sind, ggf. auch als Fehlermeldung an `upstream` geben.
2. **S22b Restpunkte aus S21** (O1, O2): Übersetzungen nachziehen, Einheit Tag/Tage.
3. **S22c Anzeige Sudliste** (B4): zuerst klären, ob das Original es auch zeigt; nur beheben, wenn die
   Ursache klar und die Änderung klein ist.
4. **Später / nach Rückfrage** (V1, V3–V6, O3–O7): einzeln entscheiden; keiner davon verfälscht Daten.

Kritische Fehler (Datenverlust/Absturz im Normalbetrieb): keine. B5 ist der einzige Fehler mit Priorität hoch. Vor der Umsetzung mit dem Anwender abstimmen.

## E. Stand nach S22 (2026-12-11)

| Nr. | Status | Umsetzung | Nachweis |
|---|---|---|---|
| B1 | behoben | `importBeerXml`: Hopfen `AMOUNT` × 1000 | `--rundlauf-s22` BeerXML-Rundweg (Mengen ± 0,06 g) |
| B2 | behoben | `importBeerXml`: Rasten lesen `TYPE` | `--rundlauf-s22` fremde Datei: Typen 0,1,1 |
| B3 | behoben | 1. Schritt Infusion (oder ohne Typ) wird selbst „Einmaischen“ (Wasser/Malz 100 %), sonst Zusatzzeile wie bisher; Infusion mit Zugabe → Zubrühen, Decoction → Dekoktion, sonst Aufheizen | `--rundlauf-s22` Zeilenzahl Maischplan |
| B4 | behoben | `SqlTableModel::insertRowOhneSignale`: inneres `insertRow` in `append`/`appendDirect` ohne zweites `rowsInserted` (Ursache: Proxy übernahm die Zeile doppelt; Altfehler des Originals) | `--rundlauf-s22` Sudliste nach Kopieren/Teilen/Import; App: „17 / 17“ nach Kopieren |
| B5 | behoben | `DlgEtikett::toPdf`: `exportPath` über `valueInGroup`/`setValueInGroup`, beim Zeichnen keine Gruppe offen | App: PDF Start Zeile 8/Spalte 3 → Seite 1 ein Etikett bei 140/256 mm, Seite 2 19 Etiketten |
| V1 | behoben | `Kalibrierung::berechne`: gleiches Braudatum + gleicher Wert = Teil eines geteilten Suds, nur einmal gewertet („Ignoriert“) | `--rundlauf-s22` Kalibrierung (Wert und Anzahl unverändert) |
| V2 | behoben | BeerXML-Hefe: Anzahl = ⌈Menge / Würzemenge der Hefe aus dem Lager⌉, sonst ⌈Menge / 20 L⌉, mindestens 1 | `--rundlauf-s22` Hefeanzahl ≥ 1 |
| V3 | behoben | `DlgAusruestung::loadSettings`: rechte Spalte nach dem Wiederherstellen mindestens so breit wie ihr Inhalt (höchstens 60 %); „Ansicht zurücksetzen“ löscht jetzt auch `splitterStateLeft/Vertical` | App bei Skalierung 0,6: rechte Spalte 274 statt 134 px |
| V4 | behoben | `Brauablauf`: fallende Stufe heißt „Abkühlen auf …“, ohne Heizen und Aufheizzeit | `--braumodus`: genau eine geänderte Zeile |
| V5 | kein Fehler | Fehldiagnose: UI-Automation liest den Rohwert; der Delegate zeigt „4,5“ | – |
| V6 | behoben | `nachDruckFragen` mit `QPointer` auf Dialog und Rückfrage | App: Etikett-Dialog bei offener Rückfrage geschlossen, kein Absturz |
| O1 | nicht gefordert | Übersetzungen: lupdate meldet 1559 neue Texte je Sprache (en/sv/nl), ~2050 unfertig | Anwender 2026-12-11 |
| O2 | behoben | Einheit „Tag/Tage nach dem Brautag“ je Wert; Endschritt-Text Einzahl/Mehrzahl | App: 1 → „Tag“, 3 → „Tage“ |
| O3 | behoben | Endschritt: offene Erinnerungen grau „nicht bestätigt: …“, ohne Alarm | App: Endschritt Maibock Kopie |
| O4 | behoben | `Chart3::clear` leert alle Graphen, `rescale` ohne sichtbare Graphen ohne Achsenbeschriftung | App: leere Diagramme ohne 01.01.1970 |
| O5 | behoben | neues `AddRowCommand` (Undo/Redo); Hefe wählen und „Jetzt anstellen…“ (erste Gärverlauf-Zeilen im selben Makro) | App: Strg+Z/Strg+Y |
| O6 | behoben | Datenbank-Bereinigung: letzter Test „Restextrakt Jungbier = Stammwürze“, Knopf „Vorbelegen“ | App: helles Kellerbier vorbelegt |
| O7 | nicht gefordert | Mausrad auf Spinfeldern unverändert (Qt-Standard) | Anwender 2026-12-11 |
