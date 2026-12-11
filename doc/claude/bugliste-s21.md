# S21 Bugfix (ext-s21) – Bugliste und Umsetzungsplan

## Context
Der Anwender meldet nach S20b weitere Fehler aus der Bedienung. Sie werden in einer eigenen Bugfix-Stufe **S21** (Tag `ext-s21`, Branch `feature-rezept-eingabe`) gesammelt behoben. Ziel dieses Plans: Zu Beginn der Umsetzungs-Session steht fest, welche Bugs es gibt, wo die Ursache liegt, was geändert wird und wie der Fix geprüft wird. Bugliste vollständig (Anwender 2026-12-10): Bug 1–5, danach vollständiger Endtest mit Optimierungsliste. Empfohlene Reihenfolge: Bug 1 → Bug 5 → Bug 4 → Bug 2 → Bug 3 (Bug 3 baut auf dem Hefe-Helfer und der Hefe-Zeile aus Bug 2 auf).

**Erster Schritt der Umsetzungs-Session:** Diese Bugliste nach `doc/claude/bugliste-s21.md` übernehmen und in `doc/claude/umsetzungsplan.md` nach S20 den Eintrag „**S21 Bugfix (ext-s21)**“ mit Verweis auf die Datei anlegen. Je Bug dort den Status pflegen (offen / umgesetzt / vom Anwender geprüft).

Keine DB-Änderung geplant (DB bleibt 2015).

---

## Bug 1 – Neue Rast heißt „Aufheizen“ statt leer

**Gemeldet:** 2026-12-10. **Herkunft:** vorbestehend, schon im Original (`master`) so.

**Symptom:** Reiter Rezept → Maischplan → „Neue Rast“ (ab der 2. Zeile): Die Zeile bekommt Typ „Aufheizen“ und Name „Aufheizen“. Erwartet: Typ „Aufheizen“, Name **leer** (der Anwender wählt die Rast aus der Liste oder tippt einen Namen ein). Dasselbe soll für den Typwechsel einer vorhandenen Zeile auf „Aufheizen“ gelten (heute wird dann automatisch „Gummirast (Glukanaserast)“ eingetragen).

**Ursache:**
- `kleiner-brauhelfer/tabrezept.cpp` `TabRezept::on_btnNeueRast_clicked()` (~Z. 1039–1041): `ColName = tr("Aufheizen")`.
- `kleiner-brauhelfer/widgets/wdgrast.cpp` `WdgRast::on_cbTyp_currentIndexChanged()` (~Z. 392–393): bei `RastTyp::Aufheizen` `ColName = ui->cbRast->itemText(0)` (= Gummirast).

**Entscheidungen des Anwenders (2026-12-10):**
- Neue Zeile **und** Typwechsel auf Aufheizen ⇒ Name leer.
- Leerer Name: Platzhalter **„Rast“**. Im leeren Eingabefeld steht „Rast“ grau als Hinweis. Wo der Name ausgegeben wird, steht bei leerem Namen „Rast“.

**Änderungen:**
1. `tabrezept.cpp` `on_btnNeueRast_clicked`: für Typ Aufheizen `ColName = QString("")` (nicht-null leer, damit die DB `''` statt NULL speichert; vor dem Bauen prüfen, wie `SqlTableModel` ein leeres QString schreibt). Die erste Zeile „Einmaischen“ bleibt unverändert.
2. `wdgrast.cpp`:
   - `on_cbTyp_currentIndexChanged`, Fall Aufheizen: `ColName` leer statt `itemText(0)`. Dekoktion bleibt wie heute.
   - Konstruktor: `ui->cbRast->lineEdit()->setPlaceholderText(tr("Rast"))`. Die Combo ist nur bei `mEnabled` editierbar, deshalb Platzhalter in `updateValues()` nach `setEditable` setzen, wenn `lineEdit()` existiert.
   - **Fallstrick:** Nach `updateListe()` hat die Combo die Rastliste mit `currentIndex 0`. `setCurrentText("")` lässt den Index auf 0, also löst die Auswahl von „Gummirast“ (Eintrag 0) kein `currentIndexChanged` aus, und Temperatur/Dauer würden nicht gesetzt. Deshalb bei leerem Namen `ui->cbRast->setCurrentIndex(-1)` (in `updateValues`, wenn die Combo keinen Fokus hat, und nach `updateListe`). Danach prüfen, dass `on_cbRast_currentTextChanged` dabei keinen Namen zurückschreibt (dort wird nur mit Fokus geschrieben, also unkritisch).
3. Ersatzname „Rast“ bei leerem Namen in den Ausgaben. Helfer im Core einmal anlegen, z. B. `static QString ModelMaischplan::anzeigeName(const QVariant &name)` (`kleiner-brauhelfer-core/modelmaischplan.{h,cpp}`), der leer → `tr("Rast")` liefert. Verwenden in:
   - `kleiner-brauhelfer/dialogs/dlgbrauprotokoll.cpp` ~Z. 237 („Maischen n: <Name> (…)“).
   - `kleiner-brauhelfer/templatetags.cpp` ~Z. 293 (`Name` in Spickzettel/Ausdruck/Übersicht).
   - `kleiner-brauhelfer-core/importexport.cpp` ~Z. 2122 (BeerXML `MASH_STEP/NAME`, Pflichtfeld).
   - Braumodus `brauablauf.cpp` ~Z. 374 hat schon einen Ersatz („Rast 63 °C“), der bleibt unverändert, weil die Temperatur dort sinnvoll ist. kbh-Export (Rohdaten) und MMuM-Export (ohne Rastnamen) bleiben unverändert.
   - Stellen, die nur Zeilen vom Typ „Zuschütten“ betreffen (`brauablauf.cpp` ~619/1620, `dlgmalzzugabe.cpp` ~43), bleiben unverändert, weil der Name dort standardmäßig „Teilschüttung“ ist.
4. `kleiner-brauhelfer/dialogs/dlgdatabasecleaner.cpp` ~Z. 163: `ModelMaischplan::ColName` aus `testNullField` entfernen. Sonst meldet die Datenbank-Bereinigung jede Rast ohne Namen als fehlerhaft (`NullFieldsProxyModel` wertet einen leeren String als NULL). Z. 140 (`testInvalidId`, Anzeigespalten) bleibt.
5. `tr()`-Texte: Der neue Text „Rast“ ist ggf. schon in `translations/kbh_*.ts` vorhanden (WdgRast `lblRast`). Kontext prüfen, gegebenenfalls nachtragen.

**Prüfung Bug 1:**
- App, Kopie der Testdatenbank, Rezept-Sud: „Neue Rast“ ⇒ Typ Aufheizen, Feld leer mit grauem „Rast“. Liste öffnen, „Gummirast“ (1. Eintrag) wählen ⇒ Name, 39 °C, 20 min gesetzt. Eine weitere neue Rast, Namen frei eintippen ⇒ bleibt.
- Typ einer Zeile auf Zubrühen und zurück auf Aufheizen ⇒ Name leer.
- Strg+Z nimmt Anlegen/Typwechsel zurück.
- Rast ohne Namen: Brauprotokoll, Spickzettel/Ausdruck, BeerXML-Export (Datei ansehen) zeigen „Rast“. Datenbank-Bereinigung meldet die Zeile nicht.
- Speichern, Neustart ⇒ Name bleibt leer (kein NULL-Problem). Gebraute Sude (Combo gesperrt) zeigen den Namen unverändert.
- Regression: Rechenwerte unverändert (Name fließt in keine Rechnung ein).

---

## Bug 2 – Braudaten: Trockenhefe beim Anstellen nicht wählbar

**Gemeldet:** 2026-12-10. **Herkunft:** vorbestehend (fehlende Funktion im Original).

**Symptom:** Reiter Braudaten → Gruppe „Anstellen“ bietet nur „Hefestarter“ (Menge, Stammwürze °P/°Brix). Man kann dort weder angeben, dass mit Trockenhefe angestellt wird, noch auswählen, welche Hefe verwendet wird. Die Hefe gibt es heute nur im Reiter Rezept (Hefegaben, `WdgHefeGabe`).

**Ist-Stand im Code:**
- `kleiner-brauhelfer/tabbraudaten.{cpp,ui}`: `tbMengeHefestarter` (`ColMengeHefestarter`), `wdgHefestarter` mit `tbSWHefestarter`/`tbSWHefestarterBrix` (`ColSWHefestarter`). Gesperrt bei `gebraut` (~Z. 261–263).
- Hefe-Daten: `ModelHefegaben` (Name, Menge = Anzahl, `ZugabeNach` 0 = beim Anstellen, `Zugegeben`, `ZugabeDatum`). Hefe-Art aus dem Rohstoff: `ModelHefe::ColTypTrFl` (`Brauhelfer::HefeTyp` Unbekannt 0 / Trocken 1 / Fluessig 2).
- Rezept: `TabRezept::on_btnNeueHefeGabe_clicked` (`DlgRohstoffAuswahl(RohstoffTyp::Hefe)` → `modelHefegaben()->append`), danach `TabRezept::vergaerungsgradUebernehmen(name)` (ext-s14b, private). Wechsel der Hefe: `WdgHefeGabe::on_btnZutat_clicked` → `setData(ColName)`. Empfohlene Anzahl: `qCeil(MengeSollAnstellen / Hefe.Wuerzemenge)` (`wdghefegabe.cpp` ~Z. 117).
- Braumodus (`kleiner-brauhelfer-core/brauablauf.cpp`): Schritt `a.hefe` „Hefe zugeben“ (~Z. 1059–1073) listet die Hefegaben mit `ZugabeNach == 0`. Nebenaufgabe 10 „Trockenhefe rehydrieren“ bzw. „Hefe/Starter auf Anstelltemperatur bringen“ (~Z. 1371–1384). Abwiegeliste mit (Trockenhefe/Flüssighefe) (~Z. 1679–1686). Die Brauvorbereitung (`dlgbrauvorbereitung.cpp` ~Z. 346) zeigt die Hefen an.
- Braumodus-Dialog: Muster für einen Neuaufbau nach einer Datenänderung ist `DlgBraumodus::anlageGewaehlt` (`dlgbraumodus.cpp` ~Z. 2591): `SetModelDataCommand` → `mSchritte = Brauablauf::erzeugen(...)` → Signaturen leeren → aktivieren.

**Entscheidungen des Anwenders (2026-12-10):**
- In Braudaten eine Auswahl wie im Rezept: Art + Hefe aus den Rohstoffen + Anzahl. Es sind **dieselben Daten** wie die Hefegaben im Rezept, eine Änderung gilt also für beide Reiter.
- Bei Trockenhefe werden die Hefestarter-Felder ausgeblendet und die Startermenge auf 0 gesetzt (rückgängig mit Strg+Z).
- Die Auswahl ist **auch im Braumodus** beim Schritt „Hefe zugeben“ möglich, die Spezifikation wird ergänzt.

**Lösung (keine DB-Änderung):**
- **Art** wird nicht gespeichert, sondern aus der gewählten Hefe abgeleitet: Trockenhefe, wenn `TypTrFl` der (ersten) Anstell-Hefe = Trocken. Sonst Flüssighefe, der Starter ist dann optional (Menge 0 = kein Starter). Auswahl: „Trockenhefe“ / „Flüssighefe“. Hefen mit Typ „Unbekannt“ gelten als Flüssighefe und erscheinen in beiden Auswahllisten.
- **Gemeinsamer GUI-Helfer** (neu, z. B. `kleiner-brauhelfer/hefeanstellen.{h,cpp}`, in `.pro` eintragen), den Braudaten und Braumodus nutzen:
  - `anstellHefen(SudObject*)`: Zeilen der Hefegaben mit `ZugabeNach == 0`, nicht gelöscht.
  - `art(SudObject*)`: abgeleitete Art (s. o.).
  - `hefeWaehlen(QWidget*, SudObject*, HefeTyp filter)`: öffnet `DlgRohstoffAuswahl(Hefe)` mit Typfilter und markierter aktueller Hefe. Gibt es eine Anstell-Hefegabe, wird deren `ColName` per `SetModelDataCommand` ersetzt (Anzahl bleibt). Sonst wird eine Hefegabe wie in `on_btnNeueHefeGabe_clicked` angelegt, Anzahl = empfohlene Anzahl, mindestens 1. Bei Wahl einer Trockenhefe wird `ColMengeHefestarter` auf 0 gesetzt. Alles als ein Undo-Makro (`gUndoStack->beginMacro/endMacro`). Danach die Vergärungsgrad-Abfrage.
  - `TabRezept::vergaerungsgradUebernehmen` dafür in den Helfer verschieben, z. B. als `vergaerungsgradUebernehmen(QWidget*, SudObject*, QString)`, und in `TabRezept` aufrufen, statt den Code zu kopieren.
- **`DlgRohstoffAuswahl`** (`dialogs/dlgrohstoffauswahl.{h,cpp}`): optionaler Hefe-Typfilter, z. B. `setHefeTyp(Brauhelfer::HefeTyp)`, der den Proxy auf `ColTypTrFl ∈ {Typ, Unbekannt}` einschränkt (zusätzlich zum vorhandenen Filter Alle/Vorhanden und zum Textfilter). Ohne Aufruf verhält sich der Dialog wie bisher.
- **Braudaten** (`tabbraudaten.{ui,cpp}`), Gruppe „Anstellen“ über „Hefestarter“: neue Zeile „Hefe“ mit
  - ComboBox **Art** (Trockenhefe / Flüssighefe),
  - Knopf mit dem **Hefenamen** (Fehlerfarbe, wenn die Hefe nicht in den Rohstoffen steht, wie `WdgHefeGabe`) → `hefeWaehlen` mit dem Filter der gewählten Art,
  - SpinBox **Anzahl** (`ColMenge` der ersten Anstell-Hefegabe, per `SetModelDataCommand`) und Anzeige „empfohlen n“.
  - Wechsel der Art: Auf Trockenhefe → wenn die aktuelle Hefe nicht trocken ist, öffnet sich die Auswahl gefiltert auf Trocken, bei Abbruch springt die Combo zurück. Auf Flüssighefe → ebenso mit Filter Flüssig.
  - Bei Trockenhefe sind `lblHefestarter`/`tbMengeHefestarter`/`wdgHefestarter` ausgeblendet.
  - Mehr als eine Anstell-Hefegabe: Die Zeile bearbeitet die erste, daneben steht der Hinweis „weitere Hefen im Reiter Rezept“. Hefegaben mit `ZugabeNach > 0` werden nicht angefasst.
  - Sperren wie die übrigen Felder bei `gebraut`. Aktualisierung in `updateValues()` und über die Signale von `modelHefegaben()` (wie `tabgaerverlauf1.cpp` ~Z. 97–100).
- **Braumodus** (`dialogs/dlgbraumodus.cpp`): Im aktiven Schritt `a.hefe` ein Knopf „Andere Hefe…“ (nicht bei `gesperrt()`) → `hefeWaehlen(this, …, aktuelle Art)`. Danach Neuaufbau wie in `anlageGewaehlt`, aber **den aktuellen Schritt behalten** (Index von `a.hefe` per id suchen, nicht `aktivieren(0)`). Das muss Anweisung, Nebenaufgabe 10 und Abwiegeliste nachziehen. Im Schritt „Brauanlage und Einstellungen“ / in der Brauvorbereitung ist nichts zusätzlich nötig.
- **Spezifikation** `doc/braumeister-spezifikation.md` (Abschnitt Anstellen/Hefe): Hefe-Art aus der gewählten Hefe, Wechsel der Hefe am Brautag, Trockenhefe ⇒ kein Starter und Rehydrieren statt Temperieren. Versionsnummer erhöhen. `doc/android-uebertragung.md` nur ergänzen, wenn dort die Hefe-Auswahl als Lücke geführt ist.

**Prüfung Bug 2:**
- Regression: Rundläufe unverändert. Ein Rezept ohne Änderung rechnet bit-gleich (nur GUI und neue Undo-Pfade).
- App, Kopie der Testdatenbank, Sud im Status Rezept mit Flüssighefe und Starter:
  - Braudaten: Art auf Trockenhefe → gefilterte Auswahl (nur Trocken + Unbekannt). Hefe wählen ⇒ Starterfelder weg, Startermenge 0, Reiter Rezept zeigt die neue Hefe, die Schüttung/den Hauptguss ohne Starter.
  - Ein Strg+Z stellt Hefe und Starter zusammen wieder her.
  - Abbruch der Auswahl ⇒ Art springt zurück, nichts geändert.
  - Sud ohne Hefe: Hefe wählen ⇒ neue Hefegabe mit empfohlener Anzahl.
  - Sud mit zwei Anstell-Hefen ⇒ Hinweis sichtbar, nur die erste wird geändert.
  - Lagerverwaltung (falls aktiv): „Rohstoffe abziehen“ nimmt die neue Hefe.
- Braumodus bis „Hefe zugeben“ (Zeitraffer, DB vorher sichern): „Andere Hefe…“ → Trockenhefe ⇒ Anweisung zeigt die neue Hefe, Nebenaufgabe „Trockenhefe rehydrieren“, der Schritt bleibt aktiv, das Protokoll ist unverändert.
- Gebrauter Sud: Felder gesperrt, der Knopf im Braumodus fehlt.

---

## Bug 3 – Anstellen an einem anderen Tag nicht möglich

**Gemeldet:** 2026-12-10. **Herkunft:** vorbestehend bzw. durch den Braumodus (S16) verschärft.

**Symptom:** Man kann den Sud nicht erst an einem späteren Tag mit Hefe anstellen (z. B. No-Chill über Nacht). Der Braumodus endet immer mit „Verdünnen → Anstellwürze messen → Hefe zugeben“. Gärverlauf und Gärdauer beginnen beim Braudatum. Heute gibt es nur einen versteckten Umweg: im Rezept bei der Hefegabe „Zugabe nach 1 Tag“, dann später im Gärverlauf „Zugeben“ (nur Datum, ohne Uhrzeit, ohne Anstellmessung).

**Ist-Stand im Code:**
- `ModelHefegaben` (`kleiner-brauhelfer-core/modelhefegaben.cpp`): `ZugabeNach` = Tage nach dem Braudatum. Das virtuelle `ZugabeDatum` = Braudatum + `ZugabeNach`. `onSudDataChanged` setzt bei „gebraut“ alle Gaben mit `ZugabeNach == 0` auf `Zugegeben`, später fällige Gaben bleiben offen.
- `SudObject::rohstoffeAbziehen` (`sudobject.cpp` ~Z. 292) zieht nur Hefen mit `ZugabeNach == 0` ab. Spätere Gaben werden beim Zugeben im Gärverlauf abgezogen.
- Gärverlauf (`kleiner-brauhelfer/tabgaerverlauf1.cpp` ~Z. 464–500): Combo „Zugeben“ für offene Hefegaben, setzt `ZugabeDatum = heute`, `Zugegeben`, optional Lagerabzug.
- „Sud gebraut“ (`tabbraudaten.cpp` `on_btnSudGebraut_clicked` ~Z. 519, und am Ende des Braumodus) legt den ersten Schnell- und Hauptgärverlauf-Eintrag mit Zeitstempel = Braudatum und Restextrakt = `SWIst` an.
- `ModelSud::ColDauerHauptgaerung` (`modelsud.cpp` ~Z. 354): Braudatum → Abfülldatum.
- Braumodus `brauablauf.cpp` ~Z. 1012–1073: Schritte `a.verduennen`, `a.anstellwuerze` (Messwerte `SchrittAnstellen` Volumen/Extrakt), `a.hefe`. Nebenaufgabe 10 „Trockenhefe rehydrieren / Starter temperieren“ (~Z. 1371). Bei Kühlart „ohne Kühler“ darf der Braumodus nach dem Kühlen schon geschlossen werden (~Z. 967).
- Messwerte-Codes: `SchrittAnstellen` 9, `GroesseBeginn` 9 (Unix-Sekunden). Wird heute für Anstellen nicht genutzt; beim Umsetzen prüfen, dass kein Schritt diesen Code bereits schreibt.

**Entscheidungen des Anwenders (2026-12-10):**
- Festlegen in **Braudaten und im Braumodus**. Später angestellt wird über einen Knopf **„Jetzt anstellen“**.
- Die **Gärung zählt ab dem Anstellzeitpunkt** (mit Uhrzeit): erster Gärverlauf-Eintrag und Gärdauer. Das Braudatum bleibt der Brautag (MHD/Etikett, Reifezeit unverändert).
- Am Brautag wird das Rehydrieren nicht eingeplant. **Anstellwürze messen gehört zum Anstelltag**, nicht zum Brautag. Keine extra Erinnerung beim Öffnen.

**Lösung (keine DB-Änderung):**
- **Geplanter Anstelltag** = vorhandenes `ZugabeNach` der Anstell-Hefen (Tage nach dem Brautag). **Anstell-Hefen** = Hefegaben mit dem kleinsten `ZugabeNach` des Suds. Diese Definition gilt auch für den Helfer aus Bug 2 (`anstellHefen`), statt `ZugabeNach == 0`, damit Nachgaben (z. B. zweite Hefe in der Gärung) nicht als Anstellhefe zählen. Die vorhandene Semantik passt bereits: Hefen mit Tag > 0 werden bei „gebraut“ nicht automatisch zugegeben und nicht abgezogen.
- **Tatsächlicher Anstellzeitpunkt** = Messwert `SchrittAnstellen` / `GroesseBeginn` (Unix-Sekunden). Er wird von „Jetzt anstellen“ und von der Quittung des Braumodus-Schritts `a.hefe` geschrieben.
- **Core-Helfer** (z. B. in `ModelSud` oder `SudObject`): `gaerbeginn(row)` = Anstellzeitpunkt, falls vorhanden, sonst Braudatum + Anstelltag (am Brautag also das Braudatum). `ColDauerHauptgaerung` rechnet ab `gaerbeginn`. Alte Sude haben keinen Anstell-Messwert ⇒ Werte bit-gleich. Statistik/Gärverlauf-Vergleich (S15, `dlgstatistik.cpp`): dort, wo „Tage“ ab Braudatum gezählt werden, auf `gaerbeginn` umstellen (beim Umsetzen per grep nach `ColBraudatum` prüfen).
- **Braudaten** (Hefe-Zeile aus Bug 2): „Anstellen: am Brautag / später“ + SpinBox „Tage nach dem Brautag“ (setzt `ZugabeNach` aller Anstell-Hefen, Undo-Makro). Ist das Braudatum bekannt, wird das Datum daneben angezeigt. Gesperrt bei „gebraut“ wie die übrigen Felder.
- **Braumodus:**
  - `Brauablauf::erzeugen`: Ist Anstelltag > 0 und fehlt der Anstellzeitpunkt, entfallen `a.verduennen`, `a.anstellwuerze`, `a.hefe` und Nebenaufgabe 10. Der Schritt `ende` ergänzt in der Anweisung „Hefe am <Datum> zugeben: Gärverlauf → Jetzt anstellen“.
  - `dlgbraumodus.cpp`: Im ersten Anstellen-Schritt (`a.verduennen`) und in `a.hefe` gibt es einen Knopf „Hefe später zugeben…“ (Abfrage Tage, Standard 1) → `ZugabeNach` setzen → Neuaufbau wie in `anlageGewaehlt`, weiter mit `ende`. „Sud gebraut“ wird wie bisher angeboten.
  - Quittung von `a.hefe` schreibt zusätzlich den Anstellzeitpunkt.
- **„Sud gebraut“** (`tabbraudaten.cpp` und das Ende des Braumodus, gemeinsame Stelle suchen): Ist das Anstellen noch offen, werden die ersten Gärverlauf-Einträge **nicht** angelegt. Das übernimmt „Jetzt anstellen“.
- **„Jetzt anstellen…“** (neuer Dialog `kleiner-brauhelfer/dialogs/dlganstellen.{h,cpp}`, in `.pro` eintragen; Knopf im Reiter Gärverlauf (`tabgaerverlauf1`), sichtbar bei Status gebraut und offenem Anstellen):
  - Felder: Zeitpunkt (Standard jetzt, nicht vor dem Braudatum), Verdünnungshinweis wie `a.verduennen` (`BierCalc::verschneidung`), Würzemenge und Stammwürze (vorbelegt aus Kochende bzw. Soll, Plausibilität über `Plausibel::bestaetigen`), angezeigte Anstell-Hefen.
  - OK schreibt ein Undo-Makro: `SetMesswertCommand` Anstellen Volumen/Extrakt/Beginn, Anstell-Hefen `Zugegeben` + `ZugabeDatum`, erste Schnell- und Hauptgärverlauf-Einträge mit Zeitstempel = Anstellzeitpunkt und Restextrakt = gemessene Stammwürze. Danach optional der Lagerabzug (`DlgRohstoffeAbziehen` wie im Gärverlauf).
  - Prüfen, ob `SetMesswertCommand` bei einem gebrauten Sud die Sud-Spalten (`SWAnstellen`, `WuerzemengeAnstellen`) mitzieht und ob das ohne Neuberechnung des Rezepts bleibt (Rechnung greift nur bei Status Rezept).
  - Die vorhandene Combo „Zugeben“ im Gärverlauf zeigt die Anstell-Hefen dann nicht mehr (sie laufen über „Jetzt anstellen“).
- **Spätere Gaben** (Hopfenstopfen, Zutaten, Nachgabe-Hefe) bleiben relativ zum Braudatum. Das ist bewusst so, damit vorhandene Rezepte gleich bleiben; im Änderungsprotokoll erwähnen.
- **Spezifikation** `doc/braumeister-spezifikation.md`: Anstellen am Brautag oder später (Anstelltag, Ablauf ohne Anstellen-Schritte, „Jetzt anstellen“ mit Messung, Gärbeginn = Anstellzeitpunkt), Abschnitt 14 Gärung entsprechend. Protokoll-Code `SchrittAnstellen`/`GroesseBeginn` in die Code-Liste.

**Prüfung Bug 3:**
- Regression: alle Sude bit-gleich (kein Sud hat einen Anstell-Beginn), Rundläufe grün. `--rundlauf-braumodus` um einen Fall „Anstelltag 1“ erweitern: Schrittliste ohne `a.*` und ohne Nebenaufgabe 10.
- App, Kopie der Testdatenbank:
  - Braudaten „später, 1 Tag“ → Braumodus bis zum Ende im Zeitraffer: keine Anstellen-Schritte, kein Rehydrieren, Hinweis im Endschritt, „Sud gebraut“ ⇒ Status gebraut, keine Gärverlauf-Einträge, Hefe nicht abgezogen.
  - Gärverlauf „Jetzt anstellen…“ mit Uhrzeit von morgen 9:00 ⇒ Messwerte im Brauprotokoll, erster Gärverlauf-Eintrag 9:00 mit der gemessenen Stammwürze, Hefe zugegeben, Lagerabzug. Ein Strg+Z macht alles rückgängig.
  - Gärdauer (Brauübersicht/Statistik) ab dem Anstellzeitpunkt.
  - Braumodus mit „Hefe später zugeben…“ im Schritt Verdünnen ⇒ gleicher Ablauf.
  - Normaler Brautag (Anstellen am Brautag) unverändert, zusätzlich mit Anstellzeitpunkt im Protokoll.

---

## Bug 4 – Zuckerberechnung reagiert nicht auf den Restextrakt des Jungbiers

**Gemeldet:** 2026-12-10. **Herkunft:** Modell des Originals (`BierCalc::co2Noetig`). Ist ohne Schnellgärprobe für den Anwender nicht nachvollziehbar.

**Symptom:** Reiter Abfüllen: Eine Änderung von „Restextrakt Jungbier“ (`tbSWJungbier`) ändert den benötigten Zucker (gesamt, je Liter, je Flasche) nicht.

**Ursache:** `BierCalc::co2Noetig(co2Soll, sw, sreSchnellgaerprobe, sreJungbier, T)` = Ziel-CO₂ − gelöstes CO₂ − CO₂ aus der Restvergärung von `sreJungbier` bis `sreSchnellgaerprobe` (`biercalc.cpp` ~Z. 260). Als Endvergärung wird `ModelSud::ColSREIst` übergeben (`modelsud.cpp` ~Z. 488). Ist die Schnellgärprobe **nicht aktiv**, ist das = `SWJungbier`, die Restvergärung also immer 0, und der Zucker hängt nur von Ziel-CO₂ und Temperatur ab. Betroffen: `ColZuckerProLiterVorschlag` (~Z. 572), `ColSpeiseNoetig` (~Z. 550), Standardfall von `ColZuckerAnteil` inkl. `potSpeise` (~Z. 637–656) und `erg_Alkohol` in `update()` (~Z. 1219). Bei „Spunden mit Zuckerausgleich“ wird schon heute `SREErwartet` als Endvergärung geschätzt (~Z. 614), ebenso im Hinweis von `tababfuellen.cpp` (~Z. 330–338).

**Entscheidung des Anwenders (2026-12-10):** Ohne Schnellgärprobe wird die Endvergärung aus dem Vergärungsgrad geschätzt (`SREErwartet`). Ein höherer Restextrakt im Jungbier ergibt dann weniger Zucker bzw. weniger Speise. Dazu ein oranger Hinweis „geschätzt, Schnellgärprobe empfohlen“. Gilt für Zucker gesamt/je Flasche, Speise und Alkohol.

**Änderungen:**
1. `ModelSud` (Core), öffentliche Helfer statt eines neuen virtuellen Felds:
   - `double sreEnde(int row) const` = `SWSchnellgaerprobe`, wenn Schnellgärprobe aktiv. Sonst `min(SREErwartet, SWJungbier)`: Ist das Jungbier schon weiter vergoren als erwartet, gibt es keine negative Restvergärung.
   - `bool sreEndeGeschaetzt(int row) const`.
   - `ColSREIst` bleibt unverändert (Statistik/Brauübersicht zeigen weiter den gemessenen Wert).
2. `sreEnde` statt `ColSREIst` verwenden in: `ColSpeiseNoetig`, `ColZuckerProLiterVorschlag`, Standardfall `ColZuckerAnteil` (inkl. `potSpeise`), `erg_Alkohol` in `update()`. Den Sonderfall Spunden (~Z. 1240) und `SpundenZucker` (~Z. 614) auf denselben Helfer umstellen (gleiches Ergebnis, eine Stelle).
3. `tababfuellen.cpp`: Oranger Hinweis in der Gruppe Karbonisierung, wenn `sreEndeGeschaetzt`: „Endvergärung aus dem Vergärungsgrad geschätzt (x,x °P). Für eine genaue Zuckermenge eine Schnellgärprobe messen.“ Vorhandenen Hinweis-Mechanismus (`text << …`, ~Z. 330–352) nutzen.
4. `doc/claude/fachmodelle.md` (Karbonisierung) und `doc/braumeister-spezifikation.md` Abschnitt 15 (Abfüllen/Karbonisierung) um die Schätzung ergänzen. Rundlauftest `--rundlauf-abfuellart` (`tools/regression/main.cpp` ~Z. 1077–1160) auf `sreEnde` anpassen und um den Fall „ohne Schnellgärprobe, Restextrakt Jungbier 1 °P über Erwartet ⇒ weniger Zucker“ erweitern.

**Auswirkung auf Bestandsdaten:** Abgefüllte Sude bleiben unverändert, weil `erg_Alkohol` nur bis Status gebraut neu gerechnet wird. Gebraute Sude ohne Schnellgärprobe, deren Jungbier-Restextrakt über dem erwarteten liegt, zeigen danach weniger Zucker und etwas mehr Alkohol. Das ist gewollt; der Regressionsvergleich muss genau diese Abweichungen zeigen (im Änderungsprotokoll benennen).

**Prüfung Bug 4:**
- Regression: Abweichungen nur bei `erg_Alkohol`/Zucker gebrauter Sude ohne Schnellgärprobe, alle anderen bit-gleich.
- App: Sud gebraut, Schnellgärprobe aus, Abfüllart Zucker gesamt. Restextrakt Jungbier von SRE-Erwartet auf +1 °P ⇒ Zucker sinkt, Hinweis sichtbar. Schnellgärprobe aktivieren ⇒ Hinweis weg, Rechnung mit der Probe. Gleiches für Zucker je Flasche (ohne festen Wert) und für Speise. Strg+Z setzt alles zurück.

---

## Bug 5 – Abfüllart (Karbonisierungsart) springt von selbst um

**Gemeldet:** 2026-12-10. **Herkunft:** S13 (Abfüllart-Auswahl, ext-s13), mehrfach beobachtet.

**Symptom:** Reiter Abfüllen: Die Auswahl „Abfüllart“ (`cbAbfuellart`) stellt sich um, während der Anwender etwas anderes tut. Laut Anwender passiert das beim **Scrollen mit dem Mausrad**, beim **Eintragen/Tippen von Werten** und beim **Setzen des Hakens „Schnellgärprobe“**. Wohin sie springt, ist unterschiedlich.

**Ist-Stand / Verdachtsstellen:**
- `cbAbfuellart` ist ein `ComboBox` (`widgets/combobox.cpp`): `setFocusPolicy(Qt::StrongFocus)`, Mausrad nur bei Fokus. Nach dem Anklicken **behält die Combo den Fokus**. Mausrad (Cursor über der Combo beim Scrollen der Seite) sowie Pfeiltasten und Buchstaben/Zahlen (Tastatursuche über die Einträge) ändern dann die Auswahl und lösen `activated` aus. `on_cbAbfuellart_activated` (`tababfuellen.cpp` ~Z. 573) schreibt das sofort per `setAbfuellart` (Undo-Makro mit `Spunden`, `VerschneidungAbfuellen`, `Abfuellart`). **Wahrscheinlichste Ursache** für „Mausrad“ und „Tippen“.
- Abgeleitete Art: Bei `Abfuellart == 0` zeigt `updateValues` (~Z. 298) `AbfuellartEffektiv` aus `Spunden`/`Speisemenge` (`modelsud.cpp` ~Z. 560). Eine Änderung der Speisemenge (z. B. Braudaten „Speisemenge übernehmen“, `tabbraudaten.cpp` ~Z. 496) wechselt dann die Anzeige.
- Schnellgärprobe: `cbSchnellgaerprobeAktiv` (`tababfuellen.cpp` ~Z. 166/278) und `mainwindow.cpp` ~Z. 943–953 (setzt `SchnellgaerprobeAktiv` ggf. zurück). Kein direkter Schreibzugriff auf die Abfüllart gefunden. Klären, ob der Fokus beim Klick noch auf der Combo lag oder ob `updateValues` eine Kette auslöst.

**Vorgehen:**
1. **Erst reproduzieren und belegen:** Temporäres Logging (`qInfo`) in `TabAbfuellen::setAbfuellart` und `ModelSud::setDataExt` für `ColAbfuellart`/`ColSpunden` (Wert alt → neu, Fokus-Widget, Undo-Text). App per UI-Automation mit Kopie der Testdatenbank: Art wählen, dann (a) Seite mit Mausrad über der Combo scrollen, (b) Tab/Pfeiltasten und Ziffern tippen, (c) Haken Schnellgärprobe setzen/entfernen, (d) in Braudaten Speise übernehmen bei Art „abgeleitet“, (e) Strg+Z nach anderen Änderungen. Ergebnis je Fall ins Änderungsprotokoll. Logging danach wieder entfernen.
2. **Fix Fokus/Mausrad/Tastatur:** `ComboBox` um einen Schalter erweitern, z. B. `setNurAuswahlliste(true)`:
   - Mausrad wird immer ignoriert (`event->ignore()`, damit die Seite weiterscrollt).
   - Tastatur ändert die Auswahl nicht direkt. Nur Leertaste/Enter/F4/Alt+↓ öffnen die Liste, die Auswahl passiert in der Liste.
   - Anwenden auf `cbAbfuellart` und auf die Modus-Auswahlen mit großer Wirkung im Rezept (`cbBerechnungsmodus`, `cbBerechnungsartWasser`, `cbBerechnungsartMalz`, `cbBerechnungsartHopfen`, `cbNachisoModell`, `cbWasserPreset`). Gleiches Risiko, gleicher Schalter; andere Combos (Rohstofflisten usw.) bleiben wie sie sind.
3. **Fix abgeleitete Art:** Die abgeleitete Anzeige kenntlich machen, z. B. Zusatz „(automatisch)“ im Hinweis `lblAbfuellartHinweis`. Optional nach Rückfrage: beim ersten Öffnen eines gebrauten Suds mit Art 0 die angezeigte Art fest übernehmen. Nur umsetzen, wenn Schritt 1 diesen Fall als Ursache bestätigt.
4. Falls Schritt 1 einen weiteren Auslöser zeigt (Schnellgärprobe, Undo-Kette), Ursache und Fix nachtragen und vor der Umsetzung kurz mit dem Anwender abstimmen.

**Prüfung Bug 5:**
- Die Fälle (a)–(e) aus Schritt 1 erneut ⇒ Abfüllart bleibt stehen; nur die Auswahl in der Liste ändert sie (ein Undo-Schritt).
- Mausrad über der Combo scrollt die Seite.
- Im Rezept: Modus-Combos verhalten sich gleich, Rundläufe/Umkehrtest unverändert (reine GUI-Änderung, Regression bit-gleich).

---

## Abschluss: vollständiger Endtest + Optimierungsliste (Anwender 2026-12-10)

Nachdem alle Bugs umgesetzt sind und **vor** dem Anwendertest und Commit führt Claude einen vollständigen Endtest durch. Er gilt für **alle Funktionen**, nicht nur für die Bugfixes.

**Vorbereitung:** Testdatenbank und INI sichern (Hash notieren). Getestet wird an einer Kopie, danach wird byte-gleich zurückgespielt (Hash prüfen). Sud 12 und die Daten des Anwenders bleiben unberührt. Etikett-Modul für den Test temporär einschalten (INI `Modules`), danach zurück. Fallstricke der UI-Automation siehe Memory `app-test-ui-automation` (QMessageBox per Maus, BOM, SendKeys `~`, Zeitraffer per INI; Braumodus speichert beim Schließen ⇒ App per Stop-Process beenden).

**1. Automatisch:** Build ohne `error`. `kbh-dump --migrate` + `compare.py`. Alle Rundläufe (`--rundlauf-hopfen/-malz/-wasser/-nachiso/-farbmalz/-abfuellart/-kalibrierung/-braumodus/-geraete/-vorbereitung/-waerme/-etiketten`), `--umkehrtest`, `--braumodus`, Export 2009 + `orig-check`. Migration einer alten 2009-DB (Kopie) auf 2015 ohne Datenverlust.

**2. App per UI-Automation – jeder Reiter und Dialog:**
- Sudauswahl: anlegen, kopieren, teilen, löschen (Papierkorb), importieren/exportieren (kbh, BeerXML, MMuM), Filter.
- Rezept: alle Modi (Hopfen-, Malz-, Wasser-Modus, Planen/Nachbrauen), Maischplan inkl. Bug 1, Farbmalz-Zugabe, Hefe, weitere Zutaten, Whirlpool-Modell, Übernehmen aus anderem Sud, Undo/Redo.
- Braudaten inkl. Bug 2/3, Brauprotokoll, **Braumodus im Zeitraffer komplett** (Anstellen am Brautag und später, Hefe wechseln, Zurück/Überspringen, Fortsetzen-Abfrage, Vorbereitung, Heizquellen, Weckton), „Sud gebraut“.
- Gärverlauf (Schnell/Haupt/Nach), „Jetzt anstellen“, Zugaben, Abfüllen mit allen 6 Abfüllarten inkl. Bug 4, Flaschen je Sud, Zuckerrechner.
- Bewertung, Etiketten (Bögen, Startposition, Vorlage erstellen, Prüfung, Motive, Druckvorschau/PDF), Ausdrucke/Spickzettel/fertiges Bier.
- Rohstoffe (alle Typen, Lagerabzug), Ausrüstung/Geräte/Stückliste, Kalibrierung, Statistik + CSV, Brauübersicht, Einstellungen (inkl. Export 2009), Datenbank-Bereinigung, Plausibilitätsrückfragen.
- Speichern, Neustart, Daten unverändert.

**3. Ergebnis (in `doc/claude/`, mit der Stufe committen):**
- `endtest-s21.md`: Testprotokoll mit Bereich, Schritte, Ergebnis (bestanden / Fehler / nicht prüfbar mit Grund).
- `optimierungsliste.md`: gefundene **Bugs**, **Verbesserungen** (Bedienung, Texte, Konsistenz) und **Optimierungen** (Code/Leistung), je Punkt Fundstelle (Datei/Funktion bzw. Reiter), Beschreibung, Vorschlag, Priorität (hoch/mittel/niedrig), Aufwand. Grundlage für die nächste Stufe. Kritische Fehler aus dem Endtest werden **vor dem Commit** mit dem Anwender abgestimmt und nicht stillschweigend behoben.

---

## Ablauf der Stufe (wie bisher)
1. Bugliste nach `doc/claude/bugliste-s21.md`, Eintrag S21 in `umsetzungsplan.md`.
2. Bugs nacheinander umsetzen, möglichst isoliert. Vor jeder Änderung die genannten Stellen im Code verifizieren (Zeilennummern sind Stand ef307cb).
3. Build: `build_win64.cmd C:\Qt\6.11.0\msvc2022_64\bin` (App geschlossen, Log auf „error“ prüfen, Skript meldet immer Exit 0).
4. Regression: `tools\regression\build.cmd …`, `kbh-dump Testdatenbank\kb_daten.sqlite … --migrate` + `compare.py` gegen den letzten Referenz-Dump (`build-win64/regression/nachher-s18c.json` bzw. neuer Dump vor S21). Alle Rundläufe (`--rundlauf-hopfen/-malz/-wasser/-nachiso/-farbmalz/-abfuellart/-kalibrierung/-braumodus/-geraete/-vorbereitung/-waerme/-etiketten`, `--umkehrtest`) grün.
5. App-Test mit Kopie der Testdatenbank (vorher sichern, danach byte-gleich zurück; Sud 12 des Anwenders nicht überschreiben).
6. `doc/Umsetzung_Aenderungsprotokoll.txt` um S21 ergänzen. Spezifikation (Bug 2, 3, 4 betreffen sie), `fachmodelle.md` (Bug 4), Memory `stand-umsetzung` aktualisieren.
6b. Vollständiger Endtest + `endtest-s21.md` + `optimierungsliste.md` (Abschnitt oben).
7. Anwendertest, dann nach Freigabe Commit (Nachricht per Datei, `git commit -F`), Tag `ext-s21`, Push.
