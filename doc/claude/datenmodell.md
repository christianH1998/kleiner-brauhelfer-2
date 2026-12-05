# Datenmodell & Datenbank

Verifiziert gegen `kleiner-brauhelfer/data/kb_daten.sqlite` (Template-DB, ursprünglich `Global.db_Version = 2009`, ab ext-s07 2010, ab ext-s11 2011, ab ext-s12b **2012**) und `kleiner-brauhelfer-core/`.

## Tabellen → Modelle
| Tabelle | Modell (`kleiner-brauhelfer-core/`) | Schlüssel/Bezug |
|---|---|---|
| Sud | `ModelSud` | ID; Rezept + Sud-Doku in **einer** Zeile |
| Malzschuettung | `ModelMalzschuettung` | SudID, Name→Malz.Name |
| Hopfengaben | `ModelHopfengaben` | SudID, Name→Hopfen.Name |
| Hefegaben | `ModelHefegaben` | SudID, Name→Hefe.Name |
| WeitereZutatenGaben | `ModelWeitereZutatenGaben` | SudID, Name→WeitereZutaten.Name **oder** Hopfen.Name (Typ=100 Stopfhopfen) |
| Maischplan | `ModelMaischplan` | SudID (Rasten, Typ = `Brauhelfer::RastTyp`) |
| Wasseraufbereitung | `ModelWasseraufbereitung` | SudID |
| Schnell-/Haupt-/Nachgaerverlauf | `ModelSchnell-/Haupt-/Nachgaerverlauf` | SudID |
| Bewertungen, Anhang, Etiketten, Tags | jeweilige Modelle | SudID |
| Malz, Hopfen, Hefe, WeitereZutaten | `ModelMalz/Hopfen/Hefe/WeitereZutaten` | Name UNIQUE (Lager/Rohstoffe) |
| Ausruestung, Geraete | `ModelAusruestung/Geraete` | Ausruestung.Name ← Sud.Anlage; Geraete.AusruestungAnlagenID → Ausruestung.ID |
| SudGeraete (ab 2014) | `ModelSudGeraete` | SudID → Sud.ID, GeraetID → Geraete.ID (am Brautag eingesetzte Geräte) |
| Wasser | `ModelWasser` | Name ← Sud.Wasserprofil |
| Kategorien | `ModelKategorien` | Name ← Sud.Kategorie |
| Global | – | `db_Version` |
| Messwerte (ab 2010) | `ModelMesswerte` | SudID; Brauprotokoll, eine Zeile je Messung (Schritt, Groesse, Wert, Sollwert-Snapshot, Temperatur, Methode, Zeitstempel, Bemerkung); Codes ab ext-s12 als Enums in `ModelMesswerte` (Schritt 1–10, Maischschritt n = 100+n; Groesse Volumen/Extrakt/Temperatur/Masse/DauerAufheizen/DauerRast; Methode). Je Sud/Schritt/Groesse höchstens eine Zeile. **Braumodus (ext-s16, ohne DB-Änderung):** Groesse 8 `BeginnAufheizen`, 9 `Beginn` (Wert = Unix-Sekunden, `zeitWert/wertZeit`), 10 `Zwischenwert` (Ausnahme: mehrere Zeilen je Sud/Schritt, Zugriff `anhaengen/zwischenwerte/zwischenwertZeile` über den Zeitstempel); Schritt 200+n Hopfengabe, 300+n Zutat, 400+k Nebenaufgabe (Quittung mit Größe 9), 1000+10n+t Dekoktions-Teilschritt; Temperatur 100+n/3 und Nachguss 4/3 neu belegt. Zuordnung zu Sud-Feldern in `modelmesswerte.cpp` (`zuordnungen`) |
| AusruestungHistorie (ab 2010) | `ModelAusruestungHistorie` (ab ext-s14) | Anlage (Name, folgt Umbenennen, wird mit der Anlage entfernt); Kalibrierverlauf: Parameter 1 Ausbeute, 2 Verdampfung, 3 Treberaufnahme (`Kalibrierung::Parameter`), Methode 0 manuell, 1 Median, 2 Mittelwert, 3 wiederhergestellt; ab ext-s14b 4 Heizleistung (Anlage), 5 Vergärungsgrad Hefe (Spalte Anlage = Hefename, folgt Umbenennen der Hefe) |

- **Keine Foreign Keys.** Beziehungen rein logisch über `SudID` bzw. Namen (Text).
- Gaben **kopieren** Stoffwerte beim Setzen des Namens (z. B. Malz Farbe/Potential/pH, Hopfen Alpha/Pellets) → Rezept bleibt stabil, auch wenn Rohstoff später geändert/gelöscht wird. `Model*Gaben::import(row)` legt fehlenden Rohstoff aus Gabe an.
- Umbenennen eines Rohstoffs propagiert nur in Sude mit Status Rezept (`Model*Gaben::update(name,col,value)` mit `ProxyModelSud::Rezept`).
- Sud-Status `Brauhelfer::SudStatus`: 0 Rezept, 1 Gebraut, 2 Abgefuellt, 3 Verbraucht. Ein „Rezept“ ist ein Sud mit Status 0.

## Wichtige Sud-Spalten (Auswahl, vollständige Liste: `modelsud.h` Enum)
- Rezept-Sollwerte: `Menge` [L Anstellwürze], `SW` [°P], `IBU`, `CO2` [g/L], `Kochdauer` [min], `Nachisomerisierungszeit`, `Vergaerungsgrad` [%], `Sudhausausbeute` [%], `Verdampfungsrate` [L/h], `FaktorHauptguss`, `highGravityFaktor` [%], `berechnungsArtHopfen` (-1 Keine, 0 Gewicht, 1 IBU), `RestalkalitaetSoll`, `MengeHefestarter`, `SWHefestarter`, `Reifezeit` [Wochen].
- Berechnete, **persistierte** Ergebnisse `erg_*`: `erg_S_Gesamt` [kg], `erg_W_Gesamt/WHauptguss/WNachguss` [L], `erg_Farbe` [EBC], `erg_Sudhausausbeute`, `erg_EffektiveAusbeute`, `erg_Preis` [€/L], `erg_Alkohol` [%vol], `erg_AbgefuellteBiermenge`.
- Brau-/Abfüll-Istwerte: `SWKochbeginn/SWKochende/SWAnstellen`, `WuerzemengeKochbeginn/VorHopfenseihen/Kochende/Anstellen`, `SWSchnellgaerprobe`, `SWJungbier`, `Speisemenge`, `JungbiermengeAbfuellen`, Datumsfelder (ISO-String in DB).
- Bemerkungen (HTML): `Kommentar`, `Bemerkung*`.
- Virtuelle Spalten (nicht in DB) ab `ColDeleted`: siehe `berechnungen.md`.

## Einheiten der Gaben (verifiziert)
- Malzschuettung: `Prozent` [% der Schüttung] = führende Größe; `erg_Menge` [kg] = Prozent × `Sud.erg_S_Gesamt`.
- Hopfengaben: `Prozent` (Anteil IBU bzw. Gewicht je Berechnungsart); `erg_Menge` [g]; `Zeit` [min Kochzeit, negativ = Nachisomerisierung]; DB-Spalte `Vorderwuerze` ↔ Enum `ColZeitpunkt` (`Brauhelfer::HopfenZeitpunkt`).
- Hefegaben: `Menge` [Integer, Packungen/Einheiten].
- WeitereZutatenGaben: `erg_Menge` in Basiseinheit g / ml / Stk; `Menge` = erg_Menge / `MengeSollAnstellen` (pro Liter); `Einheit` = Anzeige-/Lagereinheit (`Brauhelfer::Einheit`); `Ausbeute` [%] → Extraktbeitrag; `Zeitpunkt` 0 Gärung/1 Kochen/2 Maischen; `ZugabeNach` [Tage], `Zugabedauer` [min].
- **Unsicher:** `importBeerXml` setzt bei Nicht-Malz-Fermentables `Menge` = kg/L mit `Einheit=Kg`, während sonst g-Basis gilt → mögliche Inkonsistenz (Faktor 1000), nicht verifiziert.

## SqlTableModel-Mechanik (`sqltablemodel.cpp`)
- `EditStrategy::OnManualSubmit`; `Database::save()` = eine Transaktion über alle Modelle (`submitAll`), Rollback bei Fehler.
- `data()/setData()` versuchen zuerst `dataExt/setDataExt` (Modell-Logik), sonst Rohwert.
- `setData` emittiert `rowChanged` nur auf äußerster Ebene (`mSetDataCnt`), `modified` sofern nicht `mSignalModifiedBlocked`.
- `append(values)`: `defaultValues()` + Rohwerte + danach `setDataExt` für alle Werte (Kaskaden laufen, Signale blockiert). `appendDirect(values)`: nur Rohwerte, keine Logik.
- IDs: `getNextId()` = max(ID)+1 im Modell (nicht SQLite-Autoincrement).
- Löschen: Zeile wird bis zum Speichern als gelöscht markiert (`ColDeleted`, Header „!“), `ProxyModel` filtert sie aus.
- `ModelSud::removeRows` löscht Kindzeilen in Maischplan, Malz-/Hopfen-/WZ-/Hefegaben, Gärverläufen, Bewertungen, Messwerte (ab 2010), Anhang, Etiketten, Tags. **Wasseraufbereitung fehlt in der Liste** (verifiziert; mögliche Waisen-Zeilen, bestehendes Verhalten).

## DB-Versionierung & Migration
- Unterstützte Version = `VER_MAJ*1000 + VER_MIN` aus `kleiner-brauhelfer-core.pro` (`VER_MIN = 15` → **2015**; 14 → 2014; 13 → 2013, 12 → 2012, 11 → 2011, 10 → 2010, 9 → 2009) bzw. `CMakeLists.txt` (`VERSION 2.15.0`). Beide synchron halten.
- **Export zurück ins Format 2009 (ext-s17):** `DatenbankExport::version2009` auf einer Kopie der gespeicherten Datei – entfernt die Spalten aus `DatenbankExport::neueSpalten()` (Sud: berechnungsArtMalz, berechnungsArtWasser, WasserPreset, FaktorNachguss, NachisoModell, Abfuellart, ZuckerProLiter, Aussentemperatur, WhirlpoolDeckel; Ausruestung: Treberaufnahme, WhirlpoolFaktor, Heizleistung; Maischplan: Malze; Hefe: VergaerungsgradEigen; ab 2014 Geraete: Art … Beschreibung, Ausruestung: Verfahren, Kuehlart, FuellgradGaerung, FuellgradUmfuellen, Kurzbeschreibung; ab 2015 Sud: Flaschen) und die Tabellen Messwerte, AusruestungHistorie, SudGeraete; Hopfen-Modus 2 → −1. Funktioniert, weil alle Migrationen ab 2010 nur am Ende angehängt haben (Spaltenreihenfolge = Original). **Neue Spalten künftiger Migrationen dort ergänzen.**
- **Migration 2009 → 2010 (ext-s07, Fork):** nur neue Spalten/Tabellen, idempotent (Spalte nur anlegen, wenn sie fehlt; `CREATE TABLE IF NOT EXISTS`). Sud: `berechnungsArtMalz`, `berechnungsArtWasser`, `WasserPreset` (0 keins/1 Hell/2 Dunkel/3 Benutzer), `FaktorNachguss` (0 = nicht gesetzt), `NachisoModell`, `Abfuellart` (0 = abgeleitet wie bisher; ab ext-s13 1 Zucker gesamt, 2 Zucker je Flasche, 3 Speise, 4 Spunden, 5 Zwangskarbonisierung, 6 Spunden mit Zuckerausgleich, `Brauhelfer::Abfuellart`), `ZuckerProLiter` (g/L, NULL = Vorschlag des Rechners, wirkt nur bei Art 2); Ausruestung: `Treberaufnahme` (0.96); Tabellen `Messwerte`, `AusruestungHistorie`. **Kodierung: 0/NULL = bisheriges Verhalten**, weil neu angehängte, noch nicht gespeicherte Zeilen (z. B. kbh-Import alter Exporte, `appendDirect`) fehlende Spalten im Speicher als NULL lesen; DB-Defaults greifen erst beim Speichern. Messwerte werden beim Sud-Kopieren nicht übernommen, beim Teilen schon.
- **Migration 2012 → 2013 (ext-s14b, Fork):** `Ausruestung.Heizleistung` (REAL, kW, NULL = nicht kalibriert), `Hefe.VergaerungsgradEigen` (REAL, %, NULL = keiner). Vorlage-DB auf 2013; Core 2.13.0.
- **Migration 2013 → 2014 (ext-s18a, Fork):** idempotent wie 2010. Geraete (Stückliste): `Art` (INTEGER 0, `ModelGeraete::Art`: 0 Sonstiges, 1 Topf, 2 Läutereinsatz, 3 Läuterbottich, 4 Behälter, 5/6 Kühler Tauch/Durchlauf, 7 Gas, 8 Platte/Induktion, 9 Tauchsieder, 10 Messgerät, 11 All-in-One, 12 Beutel), `Anzahl` (1), `Volumen` (L), `DurchmesserOben`/`DurchmesserUnten`/`Hoehe` (cm, Kegelstumpf, unten NULL = Zylinder), `Material` (NULL = unbekannt; 0 Edelstahl, 1 HDPE, 2 PP, 3 Alu, 4 Emaille, 5 Glas), `MaxTemperatur` (°C, NULL = unkritisch), `Leistung` (kW Nenn), `Wirkungsgrad` (%, NULL = Standard je Art), `Einsatz` (Bitmaske `ModelGeraete::Einsatz`: Hauptguss 1, Maischen 2, Läutern 4, Zwischenbehälter 8, Kochen 16, Whirlpool 32, Kühlen 64, Gärung 128, Nachguss 256), `Reinigung` (min), `Desinfizieren` (0/1), `Beschreibung`; virtuell `VolumenMasse`, `Info`. Ausruestung: `Verfahren` (0 Maischtopf + Läuterbottich = bisher, 1 Ein-Topf mit Läutereinsatz, 2 Drei-Gefäß, 3 BIAB, 4 All-in-One), `Kuehlart` (0 Tauchkühler = bisher, 1 Gegenstrom/Platte, 2 Wasserbad, 3 ohne Kühler), `FuellgradGaerung` (80 %), `FuellgradUmfuellen` (90 %), `Kurzbeschreibung`. Neue Tabelle `SudGeraete` (ID, SudID, GeraetID, Einsatz, Anzahl): wird beim Sud-Teilen übernommen, beim Kopieren nicht, beim Löschen des Suds entfernt; Bezug per Geräte-ID ist lokal (nicht im kbh-Export). Geräte- und SudGeraete-IDs werden beim Anlegen vergeben (`getNextId`). Vorlage-DB auf 2014; Core 2.14.0.
- **Migration 2014 → 2015 (ext-s20, Fork):** idempotent wie 2010. Sud: `Flaschen` (TEXT, NULL = keine Angabe ⇒ bisheriges Verhalten mit der Standard-Flaschengröße aus der INI `TabAbfuellen/FlaschenGroesse`). Format `Groesse:Anzahl;…` mit Größe in L (C-Locale, Punkt), z. B. `0.5:20;0.33:12`; Lesen/Schreiben nur über `ModelSud::flaschenLesen/flaschenText` (ungültige Teile werden übergangen). Kopieren und Teilen übernehmen die Spalte nicht; kbh-Export/-Import generisch (Spalte wird mitgenommen). Vorlage-DB auf 2015; Core 2.15.0.
- **Migration 2010 → 2011 (ext-s11, Fork):** idempotent wie 2010. Sud: `Aussentemperatur` (REAL, NULL = 20 °C, `ModelSud::dataExt` liefert 20), `WhirlpoolDeckel` (0 offen/1 Deckel); Ausruestung: `WhirlpoolFaktor` (REAL, Default 1 = unkalibriert, NULL/≤0 ⇒ 1). `NachisoModell` (seit 2010) 1 = Whirlpool mit Abkühlkurve.
- **Migration 2011 → 2012 (ext-s12b, Fork):** idempotent wie 2010. Maischplan: `Malze` (TEXT, NULL/leer = keine Zuordnung = bisheriges Verhalten): Namen der in einer Zeile Typ `Zuschuetten` zugegebenen Malze der Schüttung, `
`-getrennt, Bezug per Name (kein FK, wie Rohstoffe). Kopieren/Teilen/kbh-Export generisch. `ModelMaischplan::ColMalze` direkt nach `ColDauerExtra2`.
- Original-Programm 2.6.5 (DB 2009) öffnet 2010er/2011er/2012er Datenbanken nicht. Das Update-Prüfen (`DlgCheckUpdate`) zeigt Releases des Originals an – deren Installation würde die DB nicht öffnen können (Hinweis für Anwender, ggf. später anpassen).
- Minimal unterstützt: 21 (`Brauhelfer::supportedDatabaseVersionMinimal`).
- `Database::update()` (`database_update.cpp`): Kette `if (version == N) {++version; transaction; ALTER/CREATE...; UPDATE Global; commit}`. Tabellen-Umbau via `RENAME TO TempTable` → `CREATE` → `INSERT ... SELECT` → `DROP`.
- Ablauf beim Start (`main.cpp: connectDatabase()`): ältere DB → Nutzerabfrage, Backup-Kopie, Update auf Kopie `*_update.sqlite`, Rückkopie. Neuere DB als unterstützt → Abbruch.
- Template-DB für Neuinstallation: `kleiner-brauhelfer/data/kb_daten.sqlite` (Ressource `:/data/kb_daten.sqlite`).
- **Checkliste DB-Änderung:** Migration anfügen; Versionsnummer in `.pro` **und** CMake erhöhen; `Col*`-Enum in DB-Spaltenreihenfolge ergänzen (neue Spalten hinten, vor `// virtual`); `defaultValues`/`copyValues` prüfen; `sudKopieren`/`sudTeilen`/`removeRows` prüfen; Import/Export (`importexport.cpp`, kbh-JSON nutzt Feldnamen) prüfen; Template-DB aktualisieren; ältere Programmversionen können neue DB nicht öffnen.
- Bevorzugt: neue Funktionen **ohne** Schemaänderung (vorhandene Spalten, `Tags`-Tabelle Key/Value pro Sud, Bemerkungsfelder).

## Ergänzung S18b (ohne DB-Änderung)
- `Messwerte.Schritt` 500 + n (`ModelMesswerte::SchrittVorbereitung`): abgehakter Punkt der Checkliste der Braumodus-Startseite, Größe Beginn (Unix-Sekunden), `Bemerkung` = Text des Punkts (Zuordnung über den Text, n = erster freier Code).
- `SudGeraete` wird beim Bestätigen der Startseite geschrieben (`Brauvorbereitung::speichern`, ersetzt die Zeilen des Suds); gelesen von `Brauvorbereitung::zuordnung` (gilt nur, wenn die Geräte zur aktuellen Anlage gehören).

## Ergänzung S18c (ohne DB-Änderung)
- `Messwerte`: Schritt `SchrittHeizquelle = 10000` + `Geraete.ID` (Größe `GroesseZwischenwert`, Wert = Anzahl eingeschaltet, Zeitstempel = Schaltzeit, Bemerkung = Gerätename). Dekoktions-Codes damit auf 1000 … 9999 begrenzt (`Plausibilitaet`).
- `Messwerte`: Größe `GroesseDeckelAb = 11` (nur Schritt Kühlen, ohne Kühler): Behälter offen bis °C; fehlt = sofort zu. Kein Sud-Feld.
- `AusruestungHistorie`: Parameter 6 = Faktor K der Heizquellen (`Kalibrierung::Heizfaktor`). Keine Spalte in `Ausruestung`; gültig ist der neueste Eintrag der Anlage (`Kalibrierung::heizfaktor`), sonst 1. Das Original-Programm ignoriert den Eintrag.
