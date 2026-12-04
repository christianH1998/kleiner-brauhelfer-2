# Konzept S16 – Interaktiver Braumodus

Stand 2026-11-29, **abgestimmt**; Detailausarbeitung im Planmodus und fachliche Gesamtbeschreibung in `doc/braumeister-spezifikation.md` (maßgeblich, ersetzt Details dieses Entwurfs: Schrittkatalog, Nebenaufgaben in Wartezeiten, getriggerte Messungen, Menüseite, Codes 8/9/10 und 200/300/400/1000). S16a umgesetzt 2026-11-29. Grundlage: Plan S16 (`umsetzungsplan.md`), Brauprotokoll S12 (`ModelMesswerte`, `DlgBrauprotokoll`), Heizleistung S14b (`BierCalc::aufheizdauerLeistung`), Whirlpool S11.

## 1. Ziel und Abgrenzung

- Am Brautag führt ein Fenster Schritt für Schritt durch den Sud: Hauptguss → Maischen → Läutern → Kochen → Whirlpool → Kühlen → Anstellen.
- Je Schritt: Anweisung mit Sollwerten, passender Timer, passende Knöpfe (quittieren, Temperatur bestätigen, Messwert eingeben).
- Zeitstempel, Dauern und Messwerte werden **automatisch ins Brauprotokoll (S12)** geschrieben. Es gibt keinen zweiten Datenweg: Der Braumodus ist eine geführte Eingabe für dieselben Messwerte. Das Protokoll bleibt zum Nachkorrigieren da.
- **Nicht** Teil von S16: Gärung, Abfüllen (bleiben in den Tabs), Gerätesteuerung (Grainfather & Co.), Ton-/Sprachausgabe über Qt Multimedia (nicht im Build).
- Der Rechenkern bleibt unverändert. Der Braumodus liest Sollwerte und schreibt Messwerte wie bisher.

## 2. Ablaufmodell

### 2.1 Schrittliste
Die Schrittliste wird beim Start **aus dem Sud erzeugt** (Maischplan, Gaben, Kochdauer, Whirlpool, Ausrüstung). Erzeugt wird sie im Core (neue Klasse `Brauablauf`, ohne GUI), damit `kbh-dump` sie testen kann.

| Phase | Schritte (aus) | Timer | Eingaben → Messwert (Schritt/Größe) |
|---|---|---|---|
| Vorbereitung | Außentemperatur; Schüttung wiegen | – | Temperatur (1/3), Masse (2/4) |
| Hauptguss | Wasser abmessen; Aufheizen auf Einmaischtemperatur | Stoppuhr mit Sollzeit (Aufheizrate bzw. Heizleistung) | Volumen (3/1), erreichte Temperatur (3/3), Dauer (3/5) |
| Maischen | je Maischplan-Zeile: Einmaischen / Zubrühen / Zuschütten (Wasser- bzw. Malzmenge, Farbmalz-Zuordnung S12b) → ggf. Aufheizen → Rast | Aufheizen: Stoppuhr mit Sollzeit; Rast: Countdown | Temperatur, DauerAufheizen, DauerRast (100+n) |
| | Dekoktion: Teilmaische ziehen → Kochen (Extra1/Extra2) → zurück | Countdown je Teilschritt | wie Rast |
| Läutern | Läuterruhe; Vorderwürze; Nachguss; Läutern | Countdown bzw. Stoppuhr | Dauer (15/7, 11/7), Volumen/Extrakt (5), Nachguss (4/1) |
| Kochen | Pfanne voll messen → Aufheizen zum Kochen → **„Kocht“ = Kochbeginn** → Kochtimer → Kochende | Stoppuhr mit Sollzeit aus Heizleistung; Countdown Kochdauer | 6/1, 6/2, 6/3, 12/5, 12/7, 7/1 |
| Whirlpool | Ausschlaghopfen; Ruhe bis zum Ablassen | Countdown Nachisomerisierungszeit | 13/7, Endtemperatur 13/3 |
| Kühlen | Kühlen auf Anstelltemperatur | Stoppuhr | 14/7, 14/3, Ausschlagwürze 8/1, 8/2 |
| Anstellen | Würzemenge, Stammwürze, Hefe zugeben | – | 9/1, 9/2; Hefegaben „zugegeben“ |
| Abschluss | Zusammenfassung Soll/Ist → „Sud gebraut“ anbieten | – | Status, Braudatum (bestehender Ablauf in Tab Braudaten) |

Schritte, die im Sud nicht vorkommen (keine Läuterruhe, kein Whirlpool, keine Dekoktion), entfallen.

### 2.2 Ereignisse während eines Schritts (Erinnerungen)
Sie laufen **parallel** zum Haupttimer und erscheinen in einer Liste „Als Nächstes“ mit Countdown:
- **Kochen:** Hopfengaben nach `Zeitpunkt`/`Zeit` (Vorderwürze → beim Läutern, Kochbeginn, Kochen bei Kochbeginn + (Kochdauer − Zeit), Kochende, Ausschlagen → Whirlpool); weitere Zutaten mit Zeitpunkt Kochen (`Zugabedauer`); Zutaten mit Zeitpunkt Maischen beim Einmaischen. Fällig → Hinweis + Ton → quittieren (Zeitstempel gespeichert). Diese Liste ersetzt die zurückgestellte Hopfen-Checkliste aus S12.
- **Rast:** Erinnerung „Temperatur kontrollieren“ im einstellbaren Abstand (Standard 15 min, 0 = aus). Eine eingegebene Zwischentemperatur wird gespeichert. Weicht sie mehr als ±1 K vom Soll ab, folgt ein Hinweis (nachheizen bzw. abkühlen lassen).
- **Optional (S16b):** „Nachguss aufheizen“ rechtzeitig vor dem Abmaischen (aus Heizleistung und Nachgussmenge).

### 2.3 Zustände
Jeder Schritt hat einen dieser Zustände: **offen → läuft → wartet auf Bestätigung → erledigt**, oder **übersprungen**.
- Nur ein Hauptschritt läuft zur selben Zeit (linearer Ablauf, so wie man tatsächlich braut). Erinnerungen laufen daneben.
- **Countdown abgelaufen:** Ton, Fenster nach vorn, Taskleiste blinkt (`QApplication::alert`). Danach zählt der Timer rot weiter, bis quittiert wird. Ist-Dauer = Quittierung − Start, also wird die tatsächliche Zeit protokolliert.
- **Aufheizen:** Die Stoppuhr zeigt Sollzeit und Restzeit. Abgeschlossen wird mit „Temperatur erreicht“ und dem eingegebenen Messwert. Danach startet der nächste Schritt (z. B. die Rast) automatisch.
- **Zurück/Überspringen** ist jederzeit möglich. Übersprungene Schritte schreiben nichts. Korrekturen danach im Brauprotokoll.
- **Pause** gibt es nicht als eigenen Zustand. Zeiten hängen an Uhrzeit-Zeitstempeln, nicht an mitgezählten Sekunden. Dadurch übersteht der Timer Standby, Absturz und Neustart.

## 3. Datenablage (Vorschlag: **keine DB-Änderung**, DB bleibt 2013)

- **Messwerte wie S12:** Der Braumodus schreibt über `SetMesswertCommand` in `ModelMesswerte`, also inkl. Sud-Ist-Feldern, Sollwert-Snapshot und Undo. Was im Braumodus gemessen wird, steht sofort im Protokoll.
- **Startzeitpunkte:** neue Größe `GroesseBeginn = 8`. Wert leer, die Spalte `Zeitstempel` hält den Start, je Schritt eine Zeile. Daraus lassen sich laufender Schritt und Timer nach einem Neustart rekonstruieren. Ende = Zeitstempel der Dauer-Zeile.
- **Zwischentemperaturen:** neue Größe `GroesseZwischenwert = 9`. Nur für diese Größe sind **mehrere Zeilen** je Sud/Schritt erlaubt (Zeitstempel unterscheidet sie). Sie haben kein Sud-Feld.
- **Quittierte Gaben:** neue Schrittbereiche `200 + n` (Hopfengabe n) und `300 + n` (weitere Zutat n), jeweils Größe Beginn mit Zeitstempel. Wie bei den Maischschritten zählt die Reihenfolge im Sud.
- **Laufzustand** wird nicht extra gespeichert, sondern aus den Messwerten abgeleitet. Fortsetzen nach Neustart: „Braumodus fortsetzen ab Schritt X (läuft seit hh:mm)?“
- **Speichern:** Bisher liegt alles bis „Speichern“ nur im Speicher. Ein Absturz nach 6 Stunden würde den Brautag verlieren. Vorschlag: **automatisch speichern nach jedem quittierten Schritt** (`bh->save()`, Einstellung, Standard an). Achtung: `save()` speichert *alle* offenen Änderungen, also auch ungespeicherte Rezeptänderungen. Deshalb erscheint beim Start des Braumodus ein Hinweis, falls ungespeicherte Änderungen vorliegen.
- **Export/Import kbh** übernimmt die neuen Größen ohne Zusatzaufwand (ganze Tabelle Messwerte). Das Original-Programm ignoriert die Tabelle.
- Sud kopieren: Messwerte werden wie bisher nicht übernommen. Sud teilen: übernommen (Volumen/Masse skaliert, Zeiten unverändert).

## 4. Bedienung

- **Start:** Knopf „Braumodus…“ im Tab Braudaten und im Brauprotokoll, nur bei Status *Rezept*. Bei vorhandenen Messwerten: „Fortsetzen“ oder „Neu beginnen“ (vorhandene Werte bleiben, sie werden nur überschrieben, wenn neu gemessen).
- **Fenster** `DlgBraumodus` (nicht-modal, wie die anderen Dialoge, eigenes Fenster, kann auf einen zweiten Bildschirm oder ein Tablet):
  - links: Schrittliste nach Phasen, Status-Symbol, Soll- und Ist-Dauer;
  - Mitte: großer Timer, Anweisung („Malz einrühren, Ziel 57 °C“), Sollwerte, Eingabefelder, **große Knöpfe** (bedienbar mit nassen Händen, Touch);
  - rechts/unten: „Als Nächstes“ (Gaben und Erinnerungen mit Countdown), Gesamtzeit und voraussichtliches Brauende.
  - Taste F11 = Vollbild. Leertaste/Enter = Hauptknopf des aktuellen Schritts.
- **Ton:** `QApplication::beep()` plus visueller Alarm (blinkender Rahmen). Ein eigener Ton würde Qt Multimedia brauchen, das ist bewusst nicht vorgesehen.
- **Standby verhindern**, solange der Braumodus läuft (Windows `SetThreadExecutionState`; andere Plattformen ohne Wirkung).
- **Einstellungen** (Dialoggruppe Braumodus): Abstand Temperaturkontrolle, Toleranz K, Vorwarnzeit für Gaben (Standard 1 min), automatisch speichern.

## 5. Architektur

- **Core:** `Brauablauf` (neu, `brauablauf.{h,cpp}`) mit
  - `QList<Brauschritt> erzeugen(Brauhelfer*, sudRow)` mit Phase, Typ (Messung/Countdown/Aufheizen/Stoppuhr/Info), Text, Sollwerten, Messwert-Zuordnungen (Schritt/Größe), Solldauer;
  - `QList<Ereignis> ereignisse(...)` für Gaben und Erinnerungen mit Offset zum Bezugsschritt;
  - `int aktuellerSchritt(messwerte)` zum Rekonstruieren.
  - Rein lesend auf die Modelle. Sollzeiten über die vorhandenen Funktionen (`BierCalc::aufheizdauerLeistung`, Aufheizrate aus S12, Whirlpool S11).
- **GUI:** `DlgBraumodus` (`dialogs/`, Registrierung `.pro`), `QTimer` 1 s nur für die Anzeige. Schreiben ausschließlich über `SetMesswertCommand`.
- **ModelMesswerte:** neue Enum-Werte (Größe 8/9, Schrittbereiche 200/300). `zeile()`/`setze()` bekommen für Größe 9 eine Variante „anhängen“. `DlgBrauprotokoll` zeigt Zwischenwerte und Gaben-Quittungen als aufklappbare Zusatzzeilen bzw. in der Bemerkungsspalte (Detail in der Umsetzung).
- **Test:** `kbh-dump --braumodus` gibt die erzeugte Schrittliste je Sud der Testdatenbank aus (Prüfung gegen die Rezepte, inkl. Dekoktion, Whirlpool und Farbmalz-Sud 12). Zusätzlich ein Rundlauf: Ablauf simulieren (Messwerte mit künstlichen Zeitstempeln), danach rekonstruieren und Protokollwerte vergleichen. Danach manueller Brautag-Test mit verkürzten Zeiten (Einstellung „Zeitraffer“, nur im Debug).

## 6. Vorgeschlagene Stufung

- **S16a** Grundgerüst: `Brauablauf`, Dialog, Schrittliste, Timer, Messwerte und Zeitstempel, Fortsetzen nach Neustart, automatisches Speichern, Abschluss „Sud gebraut“.
- **S16b** Erinnerungen: Gaben beim Kochen/Whirlpool/Maischen, Temperaturkontrolle mit Zwischenwerten, Nachguss-Aufheizhinweis, Vollbild, Standby-Sperre, Anzeige der Zusatzzeilen im Protokoll.
- Der bisher als „S16 (optional)“ geplante **Export ins Format 2009** wird zu **S17**.

## 7. Entscheidungen (Anwender 2026-11-29: Empfehlungen 1–5 grundsätzlich angenommen, Detailausarbeitung im Planmodus vor Umsetzung)

1. Automatisch speichern nach jedem Schritt (Vorschlag: ja, abschaltbar)?
2. Eigenes Fenster (Vorschlag) oder eigener Tab im Hauptfenster?
3. Zusatzdaten (Startzeiten, Zwischentemperaturen, Gaben-Quittungen) in der vorhandenen Tabelle `Messwerte` ohne DB-Änderung (Vorschlag) oder eigene Tabelle (DB 2014)?
4. Am Ende automatisch „Sud gebraut“ (inkl. Rohstoffe abziehen) anbieten (Vorschlag) oder nur Hinweis?
5. Stufung S16a/S16b und Verschiebung des 2009-Exports auf S17 in Ordnung?
