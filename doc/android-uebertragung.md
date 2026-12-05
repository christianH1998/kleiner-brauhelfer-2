# Übertragung auf eine eigenständige Android-App

Stand: 2026-12-05 (nach S20). Zweck: Welches Wissen aus kleiner-brauhelfer-2 ist wo festgehalten, wie vollständig ist es, und welche Dateien sollen in ein neues Projekt übernommen oder übersetzt werden?

## 1 Kurzfazit
- **Brautag (Rezept → angestellte Würze):** `doc/braumeister-spezifikation.md` (v0.8) ist eigenständig und weitgehend vollständig: Datenmodell Rezept/Anlage, Kern der Rezeptberechnung, Brauplan, Ablaufmodell, Protokoll-Codes, Schätzungen, Kalibrierung, mobiles Bedienkonzept, Prüfwerte und Beispiel-Brautag.
- **Gärung und Abfüllen/Karbonisierung** stehen seit v0.9 als Teil B (Abschnitte 14, 15) ebenfalls eigenständig in der Spezifikation.
- **Alles andere außerhalb des Brautags** (Wasser, Rohstofflager, Etiketten, Bewertung, Statistik, Import/Export) steht nur verstreut in `doc/claude/*` und im Änderungsprotokoll. Diese Texte beziehen sich auf die Qt-Struktur, manches steht nur im Quellcode. Die Spezifikation nennt diese Bereiche ausdrücklich als „nicht im Umfang“.
- **Empfehlung:** Vor dem Start der Android-App die Spezifikation um die Kapitel aus Abschnitt 4 ergänzen. Die Rundlauftests aus `tools/regression/main.cpp` dienen als Vorlage für Unit-Tests.

## 2 Bestandsaufnahme je Funktion
Stand: ● vollständig und eigenständig · ◐ vorhanden, aber projektbezogen oder lückenhaft · ○ nur im Quellcode

| Bereich | Inhalt | Dokumentiert in | Stand | Lücken |
|---|---|---|---|---|
| Rezeptdaten, Volumenkette, Schüttung, Wasser | Sollmengen, Haupt-/Nachguss, Treberaufnahme, Korrekturen | Spez. 3–4.5, `fachmodelle.md` 1–3, `berechnungen.md` | ● | Berechnungsarten Malz/Hopfen/Wasser („Mengen fest“, „Rezept nachbrauen“, Presets) und Umkehrrechnungen nur in `konzept-erweiterung.md`/`berechnungen.md` |
| Bittere | Tinseth, Whirlpool-Abkühlkurve, Nachisomerisierung | Spez. 4.7/4.8, `fachmodelle.md` 4 | ● | Konstanten teils [U] |
| Farbe | kbh-Farbmodell, späte Farbmalzzugabe | `fachmodelle.md` 5, Spez. 5.3 | ◐ | Farbformel fehlt in der Spez.; EBC → RGB (`ebcToColor`) nur im Code |
| Maischplan | Rasten, Zubrühen, Dekoktion, Mischungstemperaturen | Spez. 3.4, 4.6, 5.3 | ● | – |
| Brautag-Ablauf | Schritte, Timer, Messungen, Nebenaufgaben, Erinnerungen, Fortsetzen | Spez. 5–6, 10 | ● | – |
| Brauanlage, Geräte, Startseite | Stückliste, Behälterbedarf, Checkliste, Schritt „Brauanlage und Einstellungen“ | Spez. 3.1, 5.2, 5.7, 7.1 | ● | – |
| Wärmemodelle, DMS, Heizquellen | Aufheizen, Abkühlen, Kochleistung, DMS-Schätzung | Spez. 4.8a/b, 8.1 | ● | Konstanten [U], Messreihen fehlen |
| Protokoll | Codes, Größen, Regeln | Spez. 7 | ● | – |
| Plausibilitätsprüfung | Wertebereiche | Spez. 7.2 | ● | – |
| Kalibrierung | Ausbeute, Verdampfung, Treber, Heizleistung, Faktor K, Vergärungsgrad je Hefe | Spez. 9 | ● | – |
| Hopfen-Stückelung | Chargen, Dreisatz Alpha/Öl | Spez. 4.10 | ● | – |
| Gärung | Schnellgärprobe, Haupt-/Nachgärverlauf, scheinbarer/tatsächlicher Vergärungsgrad, Alkohol | Spez. 14 (ab v0.9) | ● | – |
| Messung Restextrakt | Refraktometer (Formeln Terrill/Novotny/Standard/Linear, Korrekturfaktor 1,03), Spindel mit Temperaturkorrektur | Spez. 14.3 (ab v0.9) | ● | Herkunft Formel „Standard“ [U] |
| Abfüllen, Karbonisierung | Abfüllarten 1–6, Zucker/Speise, Spundungsdruck, Grünschlauchzeitpunkt, Zwangskarbonisierung, Alkohol mit Zucker, CO₂-Richtwerte | Spez. 15 (ab v0.9) | ● | Konstanten 0,468/0,488 und Süßkraft [U] (15.8) |
| Flaschen je Sud | Größe/Anzahl, Vorschlag, Rest, Zucker/Speise je Flasche | Spez. 15.5 (ab v0.9) | ● | – |
| Wasser | Restalkalität, Wasserprofile, Wasseraufbereitung | nur Code | ○ | Formeln, Profile, Zusätze |
| Maische-pH | `phMalz/phMalzCarafa/phMalzRoest` | nur Code | ○ | Formeln und Herkunft [U] |
| Rohstofflager | Malz/Hopfen/Hefe/Zutaten, Bestand, Abziehen beim Brauen, Haltbarkeit, Preise, Hefe-Vorlage | `datenmodell.md` (Tabellen) | ○ | Regeln zu Abziehen, Einheiten und Zuordnung per Name |
| Kosten | Preis je Liter aus Rohstoffen + Nebenkosten | nur Code (`ModelSud::updatePreis`) | ○ | – |
| Sud-Lebenszyklus | Status Rezept/Gebraut/Abgefüllt/Verbraucht, Merkliste, Kopieren/Teilen | `datenmodell.md`, `gui.md` | ◐ | Regeln beim Teilen (Mengen, Geräte, Flaschen) nur im Code |
| Bewertung | Kategorien, Sterne, Mittelwert | nur Code | ○ | klein |
| Statistik, Brauübersicht | Auswertungen über alle Sude | nur Code | ○ | – |
| Import/Export | kbh-JSON, MaischeMalzundMehr, BeerXML; Export ins Format 2009 | Code, `datenmodell.md` (2009) | ○ | Abbildung der Felder |
| Etiketten | SVG + Mustache, Platzhalter-Katalog, Zutatenliste/Allergene (LMIV), MHD, Bogenraster, Druckversatz | `konzept-etiketten.md`, Änderungsprotokoll S19/S20 | ◐ | Erkennung von Getreide und Allergenen nur im Code |
| Ansichten | Spickzettel, Zusammenfassung, Fertiges Bier | `data/Webview/*.html` + `templatetags.cpp` | ○ | Inhalte als Liste |

## 3 Dateien mit Fachwissen (zum Portieren bzw. Übersetzen)
Priorität: **H** = Kernlogik, zuerst übertragen · **M** = für den vollen Funktionsumfang · **R** = nur Referenz für Verhalten/Darstellung.
Die Qt-Modellklassen (`SqlTableModel`, Signale, Undo) **nicht** übernehmen, nur die Rechen- und Regel-Logik herauslösen.

### 3.1 Core (`kleiner-brauhelfer-core/`)
| Datei | Enthaltenes Wissen | Prio |
|---|---|---|
| `biercalc.h/.cpp` | alle Formeln als reine Funktionen: Brix/Plato/Dichte, Spindelkorrektur, Extrakt/Alkohol (Balling), CO₂-Löslichkeit, Zucker/Speise, Spundungsdruck, Grünschlauchzeitpunkt, Wasserdichte/Volumen, Ausbeute/Schüttung, Verschneiden, Tinseth, Isomerisierung, Whirlpool, Farbausbeute, Mischungstemperaturen, Maische-pH, Hauptgussfaktor, EBC → Farbe, Wärmemodelle, DMS | H (1:1 übersetzbar, Prüfwerte Spez. 11.1) |
| `modelsud.h/.cpp` | Rechenkette `update()`: Volumenkette, Wasser (inkl. Presets, Nachbrauen), Farbe, Preis, Alkohol, Abfüllart-Logik; Kaskaden beim Ändern; Vorrang gemessener Werte; Flaschenliste | H |
| `modelmalzschuettung.cpp` | Malz: Menge ↔ Prozent, Berechnungsart „Mengen fest“, Extraktanteile | H |
| `modelhopfengaben.cpp` | Hopfen: Menge ↔ IBU-Anteil, Berechnungsarten, Zeitpunkte (Vorderwürze, Kochen, Whirlpool, Stopfen) | H |
| `modelhefegaben.cpp`, `modelweiterezutatengaben.cpp` | Hefe-/Zutatengaben, Einheiten (g, kg, Stück …), Zugabezeitpunkte, Extrakt von Zutaten, Status zugegeben/entnommen | H |
| `modelmaischplan.cpp` | Maischplan-Zeilentypen, Mischungsrechnung je Zeile, Zubrühen, Dekoktion, Farbmalzzugabe/Kontaktzeit | H |
| `brauablauf.h/.cpp` | Brauplan: Schrittkatalog, Zeitplan, Nebenaufgaben und Einplanung, Ereignisse, Verlängerung, Fortsetzen, Abwiegelisten, Hopfen-Stückelung, Ablauf je Verfahren | H (Spez. maßgeblich, Code als Referenz) |
| `brauvorbereitung.cpp` | Gerätezuordnung, Behälterbedarf, Checkliste, effektive Heizleistung, DMS-Text, Koch-Empfehlung, Faktor K | H |
| `modelmesswerte.h/.cpp` | Protokoll-Codes (Schritt/Größe/Methode), Zwischenwerte | H (Datenformat) |
| `modelausruestung.cpp`, `modelgeraete.cpp` | Anlagenparameter mit Standardwerten, Verfahren/Kühlart, Gerätearten, Kegelstumpf-Volumen, Materialgrenzen, Standard-Einsatz | H |
| `kalibrierung.cpp` | Kenngrößen je Sud, Median/MAD-Ausreißer, Verlauf | M |
| `plausibilitaet.cpp` | Wertebereiche je Größe | M |
| `modelhauptgaerverlauf.cpp`, `modelnachgaerverlauf.cpp`, `modelschnellgaerverlauf.cpp` | Gärverlauf: Alkohol/Vergärungsgrad je Messung, CO₂-Gehalt aus Druck und Temperatur | M |
| `modelwasser.cpp`, `modelwasseraufbereitung.cpp` | Restalkalität, Wasserprofil, Aufbereitung je Sud | M |
| `modelmalz.cpp`, `modelhopfen.cpp`, `modelhefe.cpp`, `modelweiterezutaten.cpp` | Rohstoffeigenschaften, Lagerbestand, Einheiten, eigener Vergärungsgrad je Hefe | M |
| `brauhelfer.cpp` | Sud kopieren/teilen (welche Werte, welche Kindtabellen), Rohstoffe abziehen | M |
| `importexport.cpp` | kbh-JSON, MaischeMalzundMehr, BeerXML: Feldabbildung, Standardwerte, Einheiten | M (Datenübernahme) |
| `etikettvorlage.cpp` | Platzhalter-Katalog, Zutatenliste, Getreide-/Allergen-Erkennung (glutenhaltig nach LMIV), MHD, Vorlagenprüfung | M |
| `etikettenbogen.cpp` | Bogenraster, Startposition, Seiten, Warnungen, mitgelieferte Bögen | R |
| `database_update.cpp` | Bedeutung und Standardwerte aller Spalten der Versionen 2009–2015 | R (zum Lesen alter Datenbanken beim Import) |
| `proxymodelsud.cpp` | Filter der Sudauswahl (Status, Merkliste, Zeitraum) | R |

### 3.2 GUI (`kleiner-brauhelfer/`) mit Fachwissen
| Datei | Enthaltenes Wissen | Prio |
|---|---|---|
| `tababfuellen.cpp` | Karbonisierungsrechner, Abfüllarten, CO₂-Richtwerte je Bierstil (Tooltip), Zucker/Speise je Flasche, Flaschentabelle | H |
| `dialogs/dlgrestextrakt.cpp` | Restextrakt per Refraktometer/Spindel, Formelwahl, Temperatur | M |
| `templatetags.cpp`, `data/Webview/*.html` | Inhalte von Spickzettel, Zusammenfassung und „Fertiges Bier“ (Herkunft der Werte) | M |
| `settings.cpp` | globale Standardwerte (z. B. Refraktometer-Faktor, Module) | M |
| `dialogs/dlgbraumodus.cpp` | Bedienverhalten Brautag (Quittung, Alarm, Fortsetzen, Vollbild, Weckton) | R (Spez. 10 maßgeblich) |
| `dialogs/dlgbrauvorbereitung.cpp`, `dialogs/dlghopfenabwiegen.cpp`, `dialogs/dlgkalibrierung.cpp` | Bedienabläufe Startseite, Stückelung, Übernahme der Kalibrierung | R |
| `dialogs/dlgbrauprotokoll.cpp` | Darstellung Soll/Ist im Protokoll | R |
| `tabgaerverlauf1.cpp`, `tabgaerverlauf2.cpp` | Bedienung Gärverlauf | R |
| `dialogs/dlgwasserprofile.cpp`, `dialogs/dlgrohstoffeabziehen.cpp`, `dialogs/dlgbewertungen.cpp`, `dialogs/dlgstatistik.cpp`, `dialogs/dlgetikett.cpp` | Bedienabläufe der jeweiligen Bereiche | R |
| `plausibel.cpp` | Rückfrage „Ist der Wert wirklich richtig?“ | R |

### 3.3 Daten und Tests
| Datei | Inhalt | Prio |
|---|---|---|
| `kleiner-brauhelfer/data/kb_daten.sqlite` | Vorlage-Datenbank (Schema 2015, Standarddaten) | M |
| `kleiner-brauhelfer/data/Rohstoffe/Hefe.csv` | Hefe-Vorlagen | M |
| `kleiner-brauhelfer/data/Etiketten/*.svg` | Beispiel-Etiketten | R |
| `tools/regression/main.cpp` | Rundlauftests (Hopfen, Malz, Wasser, Protokoll, Whirlpool, Farbmalz, Kalibrierung, Abfüllart, Braumodus, Geräte, Vorbereitung, Wärme, Etiketten): Szenarien und erwartete Werte | H (als Unit-Tests übernehmen) |

### 3.4 Dokumentation
| Datei | Nutzen |
|---|---|
| `doc/braumeister-spezifikation.md` | Kern der neuen App, eigenständig |
| `doc/claude/fachmodelle.md` | Quellen, Kennzeichnung [C]/[Q]/[S]/[A]/[U], Prüfliste offener Annahmen |
| `doc/claude/berechnungen.md` | Rechenkette, BierCalc-Index, Umkehrrechnungen |
| `doc/claude/konzept-*.md` | Entscheidungen des Anwenders je Bereich |
| `doc/Umsetzung_Aenderungsprotokoll.txt` | Verhalten aus Anwendersicht je Stufe, inklusive Korrekturen aus den Anwendertests |

## 4 Empfohlene Ergänzungen der Spezifikation
In dieser Reihenfolge. Jedes Kapitel braucht Formeln mit Einheiten, Quellen-Kennzeichnung, Standardwerte und Prüfwerte, ohne Verweise auf Projektdateien.

Umgesetzt in v0.9 der Spezifikation: Punkte 1 und 2 (Teil B, Abschnitte 14 und 15).

1. **Gärung und Messung:** Refraktometer (vier Formeln, Korrekturfaktor), Spindel mit Temperaturkorrektur, Schnellgärprobe, scheinbarer und tatsächlicher Vergärungsgrad, Alkohol, Gärverlauf (Messreihen, CO₂ im Nachgärverlauf).
2. **Abfüllen und Karbonisierung:** Abfüllarten 1–6 mit Entscheidungslogik, Zucker/Speise, Spundungsdruck, Grünschlauchzeitpunkt, Zwangskarbonisierung, Alkohol mit Zucker, CO₂-Richtwerte, Flaschen je Größe (Vorschlag, Rest, je Flasche); Prüfwerte aus `fachmodelle.md` 6.
3. **Rezeptberechnung vollständig:** Berechnungsarten Malz/Hopfen/Wasser einschließlich Umkehrungen, „Rezept nachbrauen“, Zutaten-Extrakt, HGF/Verdünnen, Farbe, Kosten.
4. **Wasser:** Restalkalität, Wasserprofile, Aufbereitung, Maische-pH (Formeln derzeit [U]).
5. **Rohstofflager und Sud-Lebenszyklus:** Bestände, Abziehen beim Brauen, Einheiten, Status, Kopieren und Teilen (welche Daten übernommen werden).
6. **Datenübernahme:** Import einer kbh-Datenbank (Versionen 2009–2015) und von kbh-JSON/BeerXML; Feldabbildung in das neue Schema.
7. **Etiketten (optional):** Platzhalter, Regeln für Zutatenliste und Allergene, MHD, Bogenraster.
8. **Bewertung und Statistik (kurz).**

Außerdem die offenen Punkte aus `fachmodelle.md` 8 (Konstanten [U]) als eigene Liste in die Spezifikation übernehmen, damit sie in der neuen App nicht als gesichert gelten.

## 5 Vorschlag für das neue Projekt
- Formeln (`biercalc`) als reines Kotlin-Modul ohne Android-Abhängigkeit; die Prüfwerte der Spezifikation (11.1) und die Rundlaufszenarien werden Unit-Tests.
- Eigenes Datenbankschema (Room). Altdaten nur über einen Import aus der kbh-SQLite-Datei bzw. kbh-JSON. Spaltenbedeutungen siehe `database_update.cpp` und `datenmodell.md`.
- Protokoll-Codes (Spez. 7) unverändert übernehmen, damit Protokolle zwischen Desktop und App vergleichbar bleiben.
- Je ergänztem Spezifikationskapitel erst die Spezifikation fortschreiben, dann umsetzen (wie beim Braumodus).
