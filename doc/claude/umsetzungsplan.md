# Umsetzungsplan Erweiterung kleiner-brauhelfer-2 (Stufen mit GitHub-Versionen)

## Context
Phase 2 (Konzept, `doc/claude/konzept-erweiterung.md`) ist abgeschlossen. Der Anwender hat die offenen Entscheidungen beantwortet und neue Anforderungen ergänzt. Jetzt wird der Umsetzungsplan in kleinen Stufen erstellt. Jede Stufe wird als eigene, wiederherstellbare Version auf GitHub abgelegt (eigener Fork, Updates des Originals sollen weiter einspielbar sein).

### Entscheidungen des Anwenders (verbindlich)
| # | Thema | Entscheidung |
|---|---|---|
| 1 | DB-Migration 2010 | ja; alte DBs müssen weiter eingelesen werden |
| 2 | MVP-1 ohne DB zuerst | ja |
| 3 | Brauprotokoll | eigener Dialog |
| 4 | „Sudhausausbeute“ | Name bleibt, Tooltip „effektive Ausbeute (bezogen auf Anstellwürze)“, klassische SHA zusätzlich als berechneter Wert |
| 5 | Modi | Dropdown je Eingabebereich, **eindeutige Bezeichnungen**, Tooltip-Erklärung wie bei bestehenden Elementen |
| 6 | Whirlpool/Hopfenseihen | ja, als wählbares Modell, das die IBU-Berechnung (und damit im Ziel-IBU-Modus die Mengen/Zeiten) beeinflusst. Malzpotential: keine Aussage, also zurückgestellt |
| 7 | Zucker | Rechengröße Liter; Zuckergabe je Flasche als fester Wert g/L; Rechner Ziel-CO2 + Restextrakt + Temperatur → g/L, g je 0,5 L, g je 0,33 L auf einen Blick; Hefe dokumentiert, Statistik je Hefe |
| 8 | Wasser | Modus wählbar: „Bestand“ (NG folgt Würzemenge) oder „Faktoren HG+NG“ (Würzemenge folgt, Warnung bei Abweichung). Presets: Helles 4,0/3,0 · Dunkles 3,0/4,0 · Benutzerdefiniert 3,5/3,5 L/kg (HG/NG). Faktoren immer editierbar; Kling-Werte im Tooltip, als „vorläufig, Quelle ungeprüft“ markiert, bis der Anwender das Buch liefert |
| 9 | Python | nicht in der App; nur wenn Diagramme/Statistik dadurch klar weniger Aufwand sind. Dev-Hilfsskripte (Regressionsvergleich) erlaubt (`py -3.10`) |

### Globale Invarianten (gelten für jede Stufe)
- **Standardmodus = heutiges Verhalten.** Bestehende Rezepte rechnen bit-gleich weiter (Regressionsvergleich).
- **Moduswechsel verändert keine Werte.** Beim Umschalten werden die aktuell angezeigten Werte als Eingaben des neuen Modus übernommen. Erst eine Eingabe im neuen Modus rechnet das Rezept wie gewohnt nach. Für jeden Modus-Setter gibt es einen Test „umschalten → alle Mengen, Prozent, SW, IBU, Wasser unverändert“.
- Fehlende Messwerte (Brauprotokoll) dürfen nichts kaputt machen: Fehlend ≠ 0, es gibt immer einen Rückfall auf Soll.
- Änderungen möglichst in neuen Dateien bzw. kleinen Blöcken, damit Upstream-Merges konfliktarm bleiben.

### Abgleich mit der ursprünglichen Anfrage
| Ursprünglicher Punkt | Stufe |
|---|---|
| Basis Malzmengen → fehlende Werte über Faktoren | S02, S09 |
| Maischplan als Basis | bleibt Bestand (Rasten). Hauptguss kommt aus Faktor bzw. Preset (S10). Keine Änderung nötig |
| Hopfen g + %α → Bittere berechnen | S01, S08 |
| HG/NG mit verstellbaren Faktoren, hell/dunkel | S10 |
| Modus-Dropdown, umschaltbar, Basisrezept anpassen | S08–S10 (Invariante „Wechsel ohne Wertänderung“) |
| Brauschritte als Checkliste, Biermenge nach Messwert | S12 |
| Zwischenstände auslassbar | S12, S14 (Gültigkeitsregeln) |
| Abfüllart wählbar, Alkohol eindeutig (2 Werte) | S03, S13 |
| Kalibrierung Sudhausausbeute | S14 |
| Weitere Statistiken, ggf. Python | S05, S15 |
| **Neu:** Zucker je Flasche + Rechner, Hefe-Statistik | S06, S13, S05/S15 |
| **Neu:** Whirlpool/Hopfenseihen-Modell | S11 |
| **Neu:** Benötigte Topfgröße + Hinweis Brauanlage | S10b |
| **Neu:** Tooltips/Erklärungen | in jeder UI-Stufe, Basis S04 |

## Versionierung / GitHub
- Der Anwender legt einen Fork in seinem GitHub an. Danach: `git remote rename origin upstream`, `git remote add origin <fork-url>`.
- Arbeitsbranch `feature-rezept-eingabe`. **Pro Stufe ein Commit (bei Bedarf wenige) + annotierter Tag `ext-sNN`.** Commit, Tag und Push jeweils erst nach ausdrücklicher Freigabe durch den Anwender.
- Upstream-Updates: `git fetch upstream` → `git merge upstream/master` in einen eigenen Merge-Branch → Build + Regressionsvergleich → Merge in den Arbeitsbranch.
- **Risiko DB-Version:** Upstream könnte selbst eine Version 2010 veröffentlichen. Gegenmaßnahmen: Vor S07 Upstream prüfen. Die Migration wird idempotent geschrieben (Spalte bzw. Tabelle nur anlegen, wenn sie fehlt, per `PRAGMA table_info`), damit sie bei einem Konflikt auf eine andere Nummer verschoben werden kann, ohne Daten zu verlieren.
- Nicht committen: `aqtinstall.log`, `doc/Textdokument (neu).txt` (vorher mit dem Anwender klären), `doc/Commands/`, `doc/claudTerminal/` (vorher ansehen).

## Arbeitsablauf je Stufe
1. Relevante Quellstellen lesen. 2. Umsetzen (Core zuerst, dann GUI). 3. Build mit qmake (Qt 6.11 msvc2022_64 ist unter `C:\Qt` installiert). 4. Regressionsvergleich gegen die Referenz-DB. 5. Manueller Test mit einer DB-Kopie (Checkliste der Stufe). 6. `tr()`-Texte setzen, Doku `doc/claude/*` aktualisieren. 7. Freigabe → Commit + Tag (+ Push).

## Stufen

### S00 Grundlage (ext-s00)
- Fork bzw. Remotes einrichten (siehe oben).
- Prüfen, ob ein Build mit `build_win64.cmd C:\Qt\6.11.0\msvc2022_64\bin` möglich ist (VS 2022 / MSVC vorhanden? Bisher war nur VS 14 bekannt; das muss geklärt werden).
- Regressionsbasis: Referenz-DB (Kopie der Anwender-DB + Template-DB). Dev-Skript `tools/regression/` (Python, außerhalb der App) öffnet jeden Sud über die App bzw. exportiert alle `erg_*`- und Virtualfelder. Einfachste Variante: verdeckte Kommandozeilenoption `--dump-sude <db> <json>` in `main.cpp`, die `ModelSud::update` durchläuft und die Werte schreibt. Das Python-Skript vergleicht vorher und nachher.
- Commit: `CLAUDE.md`, `doc/claude/*`, Regressionswerkzeug.

### MVP-1 – ohne Datenbankänderung
**S01 Bittere aus Hopfenmengen (ext-s01)** – *geändert auf Wunsch des Anwenders (2026-11-21): ein einziges IBU-Feld, kein zweites Anzeigefeld; Hopfen-Teil von S08 vorgezogen*
- Neue Berechnungsart `BerechnungsartHopfen::IBUBerechnet = 2` in der bestehenden Spalte (keine DB-Änderung): Mengen fest, `Sud.IBU` = Σ `IBUAnteil` (`ModelSud::updateIbuBerechnet`).
- Dropdown mit eindeutigen Namen und Tooltips je Eintrag; IBU-Feld im neuen Modus schreibgeschützt.
- Rundlauf Ziel-IBU ↔ berechnet ist exakt (`kbh-dump --rundlauf-hopfen`).

**S01b Bugfix Umkehrbarkeit (ext-s01b)** – *neu nach Anwendertest S01*
- Hopfen-Prozent nur bei Benutzereingabe auf 0–100 % begrenzen, nicht bei internen Neuberechnungen (`ModelHopfengaben::setDataExt` ColProzent).
- Anzeige-Rundung: Bittere mit 1 Nachkommastelle; `DoubleSpinBoxSud`/`SpinBoxSud` merken beim Fokuserhalt den exakten Wert und schreiben ihn zurück, wenn der Anzeigewert vom Fokusbeginn wieder erreicht wird (statt Tooltip-Lösung).
- Ist-Feld-Überschreibung durch SW/Menge-Kaskade ⇒ bleibt S12.

**S02 Stammwürze aus Malzmengen (ext-s02)** – *entfällt (Anwender 2026-11-21): Knopf-Zwischenlösung gestrichen, Malz-Modus vollständig in S09*
- `BierCalc`: Umkehrfunktion Schüttung → SW (Fixpunkt, `fachmodelle.md` §2) plus Extrakt aus weiteren Zutaten.
- Virtuelles Feld `SWAusMalzmengen` und Knopf „SW aus Malzmengen übernehmen“ (Muster `on_btnShaAnpassen_clicked`).

**S03 Alkohol vereinheitlichen (ext-s03)** – *umgesetzt mit Abweichung: kein eigenes `AlkoholErwartet`, weil `erg_Alkohol` bereits exakt diese Formel ist (SREIst = Schnellgärprobe/Jungbier, Zucker außer bei Spunden, Verdünnung)*
- Virtuelles Feld `AlkoholJungbier`; `erg_Alkohol` = „fertiges Bier (erwartet)“ (Konzept §7.3).
- Beschriftungen „Rezept (Soll)“ / „Jungbier“ / „fertiges Bier (erwartet)“ in `tababfuellen`, `tabrezept`, `templatetags.cpp` + Templates, Brauübersicht. `erg_Alkohol` bleibt unverändert gespeichert.

**S04 Kennzeichnung und Tooltips (ext-s04)** – *umgesetzt: Kennzeichnung über Palette `paletteBerechnet` für alle schreibgeschützten `DoubleSpinBox`/`SpinBox`; klassische SHA im Rezept bewusst nicht angezeigt (Planungsmodell ohne Verluste Kochende→Anstellen, wäre ≈ Planungswert), stattdessen Begriffe in Rezept/Braudaten/Brauübersicht geschärft*
- Zentrale Kennzeichnung eingegeben/berechnet in `widgets/` (`DoubleSpinBoxSud`/`WidgetDecorator`).
- Tooltip „Sudhausausbeute = effektive Ausbeute …“ und Anzeige der klassischen SHA (berechnet).
- Muster für Modus-Dropdown-Tooltips festlegen (Tooltip pro Eintrag über `setItemData(..., Qt::ToolTipRole)` + Tooltip am Combo).

**S05 Statistik-Reihen + Hefe-Auswertung (ext-s05)** – *umgesetzt: Soll-Reihen + Gärdaten in `mAuswahlListe` (am Ende, Spalten ausgeblendet), Spalte Hefe, Gruppe „Auswertung je Hefe“ (QTableWidget, Doppelklick = Textfilter); virtuelle Felder `Hefe`, `DauerHauptgaerung`, `TemperaturHauptgaerung`*
- Neue Einträge in `DlgBrauUebersicht::mAuswahlListe`: Ausbeute (eff./klassisch), Soll/Ist SW Anstellen, Soll/Ist Menge, Verdampfungsrate.
- Hefe-Statistik (nur lesend): je Hefe aus `Hefegaben` die Anzahl Sude, mittlerer scheinbarer EVG, SRE, Gärtemperatur (vorhandene Felder `SWJungbier`, `TemperaturJungbier`, Schnellgärprobe). Als Tabelle oder Chart in der Brauübersicht.

**S06 Zuckerrechner je Flasche (ext-s06)** – *umgesetzt als Anzeige (g/L exakt aus `ZuckerAnteil`/Süßkraft/Jungbiermenge, ×0,5, ×0,33) in Gruppe Karbonisierung; fester g/L-Wert je Sud folgt in S13*
- In `TabAbfuellen`: Block „Zucker je Flasche“ mit g/L sowie g je 0,5 L und g je 0,33 L.
- Berechnet aus Ziel-CO2 (`Sud.CO2`), Temperatur vor Abfüllung (`TemperaturJungbier`) und Restextrakt (`SWJungbier` gegen erwarteten Endvergärungsgrad), wiederverwendet aus der bestehenden `ZuckerAnteil`-Rechnung bzw. `BierCalc`. Noch ohne festen g/L-Wert je Sud (folgt in S13).

### MVP-2 – Migration 2010
**S07 Migration 2010, nur Core (ext-s07)** – *umgesetzt; Abweichung: Kodierung 0/NULL = bisheriges Verhalten (`WasserPreset` 0 keins…, `Abfuellart` 0 abgeleitet, `FaktorNachguss` 0 = nicht gesetzt), weil neue ungespeicherte Zeilen NULL lesen. `AusruestungHistorie` nur Tabelle (Modell in S14). Offener Hinweis: Update-Prüfung zeigt Releases des Originals (ggf. später auf Fork umstellen).*
Eine gebündelte, idempotente Migration in `database_update.cpp` mit `ALTER TABLE ADD COLUMN` + `CREATE TABLE`, alle Defaults = Bestandverhalten:
- `Sud`: `berechnungsArtMalz` (0), `berechnungsArtWasser` (0 = Bestand), `WasserPreset` (−1 = keins), `FaktorNachguss` (3,5), `NachisoModell` (0 = Bestand), `Abfuellart` (−1 = abgeleitet), `ZuckerProLiter` (NULL = berechnet)
- `Ausruestung`: `Treberaufnahme` (0,96)
- Tabelle `Messwerte` (Konzept §6), Tabelle `AusruestungHistorie`
- Nachziehen: Spalten-Enums, `defaultValues`, `copyValues`, `sudKopieren`/`sudTeilen`, `removeRows`, `createTables/setTables`, `SudObject`-Proxy, Export/Import kbh (neue Tabelle), Template-DB `data/kb_daten.sqlite`, Versionsnummer (`kleiner-brauhelfer-core.pro`, `CMakeLists.txt`).
- Test: alte DB (2009) öffnen → Backup + Migration, Regressionsvergleich identisch; kbh-Export in die Altversion importierbar.

**S08 Hopfen-Modi mit eindeutigen Namen (ext-s08)** – *in S01 erledigt; S08 entfällt bzw. nur Nacharbeiten*
- Dropdown (Bestandswerte −1/0/1 + neu 2): „Ziel-IBU → Mengen nach Gewichtsanteil“, „Ziel-IBU → Mengen nach IBU-Anteil“, „Mengen fest, Bittere nicht berechnen“, **„Mengen fest → Bittere berechnen“ (neu)**, jeweils mit Tooltip.
- Prüfen, ob der heutige Wechsel des Modus (`modelhopfengaben.cpp` `onSudDataChanged`, `colUpdate`) Werte verändert. Falls ja, das Verhalten an die Invariante anpassen.

**S09 Malz-Modus „Mengen fest → SW berechnen“ (ext-s09)** – *umgesetzt: `BierCalc::swAusSchuettung` (Fixpunkt), `ModelSud::updateSwAusMalzmengen` (SW nur bei Δ>1e-9 setzen), `ModelMalzschuettung` kg führend + `prozentAusMengen`; Rundlauftest `--rundlauf-malz`*
- Dropdown „Ziel-SW → Schüttung berechnen“ (Bestand) / „Malzmengen fest → SW berechnen“.
- Drift-Fix in `modelmalzschuettung.cpp` (`setDataExt`, `onSudDataChanged`) und `ModelSud::update` (Konzept §3).

**S10 Wasser-Modus + Presets (ext-s10)** – *umgesetzt: Modus 1 ohne Korrektur im NG (Korrektur nur in der erwarteten Würzemenge, virtuelles Feld `WuerzemengeKochbeginnErwartet`), Wechsel 0→1 übernimmt NG als `FaktorNachguss`, Warnung ab 0,1 L Abweichung, Preset/NG-Faktor nur im Modus 1 sichtbar, Wasser-Auswahl bei Grainfather/Brauheld ausgeblendet; **Erweiterung (Anwender 2026-11-22):** Auswahl „Berechnung: Planen / Rezept nachbrauen“ links im Rezept, Faktoren HG/NG links (keine Liter-Eingabe), `berechnungsArtWasser = 2` Nachbrauen ⇒ Menge aus Malzmengen + Faktoren (`ModelSud::mengeAusWasser`, lineare Rückwärtskette), SW/IBU berechnet; Menge-Eingabe skaliert Malz (exakt auf die Menge) und Hopfen (Mengenverhältnis); Treberaufnahme (Fallback 0,96) mit Eingabefeld in `DlgAusruestung`; Rundlauftest `--rundlauf-wasser`*
- `ModelSud::updateWasser`: Modus 1 „Faktoren HG+NG“ ⇒ HG = S·f_HG, NG = S·f_NG; erwartete Würzemenge rückgerechnet (Treberaufnahme aus Anlage, Korrektur) + Warnung bei Abweichung von der Sollmenge. Modus 0 bleibt exakt wie heute. Sondertypen Grainfather/Brauheld bleiben unverändert.
- UI `TabRezept`: Dropdown Modus, Dropdown Preset (Helles 4,0/3,0, Dunkles 3,0/4,0, Benutzerdefiniert 3,5/3,5), beide Faktoren editierbar. Ein Preset setzt nur die Faktoren; manuelles Ändern behält das Preset bei. Tooltip mit Richtwerten (Kling, ungeprüft).

**S10b Benötigte Topfgröße + Hinweis Brauanlage (ext-s10b)** – *neu, Anwender 2026-11-22; umgesetzt: Felder `tbMaxFluessigkeit`, `tbTopfgroesse` (= max/0,95), `lblWarnungAnlage` in `groupAnlage`; Markierung „Benötigtes Volumen“ jetzt ab 95 %, kein Hinweis bei Volumen 0; **geändert in S11 (Anwender 2026-11-22): keine feste 5-%-Reserve, Grenze = nutzbares Volumen (max. Füllhöhe), Topfgröße = Flüssigkeit × Gesamt-/Nutzvolumen des Gefäßes***
- **Anforderung:** Im Reiter Rezept rechts (Übersicht, Gruppe „Anlage“) direkt sichtbar die voraussichtlich benötigte Topfgröße anzeigen:
  - **Maischen:** Hauptguss + Volumen des Malzes (Malzverdrängung `BierCalc::MalzVerdraengung` × Schüttung) – heute schon als „Volumen Maische“ berechnet.
  - **Kochbeginn:** Würzemenge zu Kochbeginn aus Hauptguss + Nachguss (abzüglich Treberaufnahme bzw. die Soll-Würzemenge zu Kochbeginn, heiß auf 100 °C umgerechnet wie heute `tbVolumenKochen`).
  - **Angezeigt wird die erwartete maximale Flüssigkeitsmenge** (Entscheidung Anwender 2026-11-22): je Gefäß der größte zu erwartende Wert (Maischebottich: Maische; Sudpfanne: Würze Kochbeginn heiß), bei Ein-Topf-Anlagen der größere der beiden.
- **Hinweis**, wenn die maximale Flüssigkeitsmenge mehr als **95 % des maximalen Füllvolumens** der Brauanlage beträgt (**5 % Luft** eingeplant, Entscheidung Anwender 2026-11-22; `Ausruestung.Maischebottich_MaxFuellvolumen` / `Sudpfanne_MaxFuellvolumen`): klarer Hinweistext (rot) mit Überschreitung in Litern und Abhilfe (Menge/Faktoren reduzieren, andere Anlage) – heute nur rote Markierung des Zahlenfelds bei > 100 %.
- Gilt in allen Modi; besonders relevant beim Nachbrauen/Skalieren (S10), wo die Menge aus Malz und Faktoren entsteht. Reine Anzeige: keine DB-Änderung, keine Wertänderung (Invariante).
- Kochbeginn: im Faktoren-Modus der größere Wert aus Soll (`MengeSollKochbeginn`) und erwarteter Würzemenge (`WuerzemengeKochbeginnErwartet`), sonst Soll.

**S11b Erwartete Stammwürze bei Wasser über Faktoren (ext-s11b)** – *neu und umgesetzt, Anwender 2026-11-22*: virtuelles Feld `SWErwartet` (Kette wie Nachbrauen mit Menge aus den Faktoren), Anzeige + Hinweistext in der Gruppe Wasser bei „Planen + Faktoren“; reine Anzeige.

**S11 Whirlpool/Hopfenseihen-Modell (ext-s11)** – *umgesetzt, nach Anwendertest umgebaut (2026-11-22): Ablauf beim Anwender = alle Gaben während des Kochens, danach Whirlpool und ~30 min Absetzen bis zum Ablassen ⇒ Modell „Whirlpool mit Abkühlkurve“ (`NachisoModell = 1`): Temperaturverlauf aus Wärmebilanz (Verdunstung offene Oberfläche, Konvektion, Strahlung; Topfdurchmesser Sudpfanne aus Ausrüstung, Würzemenge, Außentemperatur, Deckel), Bittere = Integral der Isomerisierungsrate (`BierCalc::whirlpoolMinuten`) für alle Gaben; Kalibrierung über gemessene Endtemperatur (`Ausruestung.WhirlpoolFaktor`, Knopf „Kalibrieren…“). **DB-Migration 2011** (Anwender 2026-11-22): `Sud.Aussentemperatur` (später auch S12), `Sud.WhirlpoolDeckel`, `Ausruestung.WhirlpoolFaktor`. Anwender bestätigt: Mengen bleiben, IBU ändert sich (auch in Ziel-IBU-Modi); Rundlauftest `--rundlauf-nachiso`*
- Dropdown im Hopfenbereich: „Nachisomerisierung Bestand“ / „Whirlpool (Wartezeit vor Abschwächung)“, umgesetzt als `BierCalc`-Variante (Befund `fachmodelle.md` §4). Wirkt auf `IBUAnteil` und im Ziel-IBU-Modus auf die Mengen.
- Ein Wechsel des Modells ist ein Modus-Wechsel im Sinne der Invariante: Die Mengen bleiben, die angezeigte IBU ändert sich. Das wird im Tooltip erklärt. Hier muss der Anwender bestätigen, ob die IBU-Anzeige sich ändern darf.

**S12 Brauprotokoll (ext-s12)** – *umgesetzt (2026-11-24), keine DB-Änderung; Außentemperatur, Wasser, Schüttung, Vorderwürze und Maischzeiten nur im Protokoll (ändern das Rezept nicht), effektive Biermenge ohne Kochbeginn (Abfüllen > Anstellen > Kochende)*
- `ModelMesswerte` (Core) + Dialog `dialogs/dlgbrauprotokoll.*` (Checkliste Soll | Ist | Abweichung | Zeit | Methode, Volumen- und Extrakthilfen).
- Schutz der Ist-Felder in `ModelSud::setDataExt_impl`. Effektive Biermenge = letzter gemessener Volumenwert, sonst Soll mit Kennzeichnung „geschätzt“.
- **Anforderung Anwender (2026-11-22):** Reale Zeiten je Maischschritt dokumentieren: Aufheizdauer und Rastdauer, vorbelegt mit den Rezeptwerten aus dem Maischplan, im Protokoll änderbar. Die Aufheizzeit hängt u. a. von der Außentemperatur ab, deshalb die Außentemperatur mit erfassen (Spalte `Sud.Aussentemperatur` existiert ab DB 2011/S11) (Grundlage für spätere Auswertung/Kalibrierung der Aufheizrate in S14/S15).
- **Detailplan, Entscheidungen Anwender (2026-11-24):**
  - Keine DB-Änderung: Tabelle `Messwerte` + `ModelMesswerte` existieren seit S07 (DB bleibt 2011). Schritt/Größe/Methode werden als Enums in `ModelMesswerte` festgelegt.
  - Aufheizdauer-Soll = ΔT / Aufheizrate; Richtwert **1 K/min**, als globale Einstellung änderbar (QSettings, keine DB). Bleibt Vorgabe (keine automatische Übernahme); gemessene Zeiten zeigen nur die Abweichung bzw. fließen in die Auswertung des fertigen Biers ein (S13b/S14).
  - Eingaben im Tab Braudaten (und Abfüllen) zählen als Messwert (Methode „Eingabe“) und sind dadurch vor der Soll-Vorbelegung geschützt.
  - Schritte: Außentemperatur, Schüttung gewogen, Wasser Ist (Haupt-/Nachguss), Maischschritte (Aufheiz-/Rastdauer), Vorderwürze (Menge/SW), Kochbeginn, vor Hopfenseihen, Kochende, Anstellen, Abfüllen (Jungbiermenge/SW). Stammwürze-Eingabe direkt in °P, Brix über das bestehende Rechenfenster (`DlgRestextrakt`).
  - Schreibschutz wie Tab Braudaten.

**S12b Farbmalz-Zugabe im Maischplan (ext-s12b)** – *umgesetzt (2026-11-27), DB 2012 (`Maischplan.Malze`); Zuordnung per Dialog „Malze…“ an Zeilen „Zuschütten“, Malzanteil folgt der Schüttung (Differenz zu Lasten „Einmaischen“), τ im Dialog einstellbar (Einstellung, alle Sude), Test `--rundlauf-farbmalz`*
- Eingabe: Maischplan-Zeile Art „Zuschütten“ (Wasser 0 möglich) mit Auswahl, welche Malze der Schüttung hier zugegeben werden; nicht zugeordnete Malze = Einmaischen (bisher).
- Kontaktzeit = Summe der Dauern ab dieser Zeile bis Ende Maischplan (Rasten + Aufheizzeiten nach Richtwert, Läuterruhe als Maischplan-Zeile; Zugabe zur Hälfte der Läuterruhe = Läuterruhe in zwei Zeilen teilen).
- Farbe: Malzfarbe × Farbausbeute f(t) = 1 − e^(−t/τ), τ = 10 min als Richtwert einstellbar, gekennzeichnet „Annahme, ungeprüft“. Extrakt (SW/Malzmengen) **unverändert** (Anwender 2026-11-24; Fehler bei kleinen Farbmalzmengen ~0,2 °P, sichtbar im Protokoll, Ausgleich über Kalibrierung S14).
- DB-Migration **2012**: Maischplan + Textspalte mit den Namen der zugegebenen Malze (Bezug per Name wie bei Rohstoffen; Kopieren/Teilen/Export ohne ID-Umschlüsselung). Ohne Zuordnung rechnen bestehende Rezepte bit-gleich.
- Läuterruhe: kein eigenes Feld (Anwender 2026-11-24), als letzte Maischplan-Zeile (Art „Aufheizen“, gleiche Temperatur wie Abmaischen ⇒ keine Rampe).

**S13 Abfüllart + Zucker fest in g/L (ext-s13)** – *umgesetzt (2026-11-28), keine DB-Änderung: 5 Arten (Anwender 2026-11-28: Fass mit Zucker = Art 1, Speise + Zucker = Art 3), Kodierung `Sud.Abfuellart` 0 abgeleitet (Rechnung bit-gleich), 1 Zucker gesamt, 2 Zucker je Flasche (`ZuckerProLiter`, NULL = Vorschlag), 3 Speise, 4 Spunden, 5 Zwangskarbonisierung; Rechnung je Art (Anwender: ja), Spunden: fertiges Bier = Rezept-Vergärungsgrad bis Schnellgärprobe; Auswahl setzt `Spunden` und bei 2/4/5 Wasser Zuckerlösung 0 (Undo-Makro); Test `--rundlauf-abfuellart`; Nachbesserung nach Anwendertest: Ziel-CO2 im Reiter Abfüllen (Karbonisierungsrechner), Richtwerte nach Bierart (Palmer) als Tooltip/Hinweis, Spunden: Soll-Restextrakt zum Schlauchen aus Schnellgärprobe bzw. geschätzt aus Hefe-Vergärungsgrad mit orangem Hinweis; Hinweis bei Restextrakt unter Soll immer, Checkbox Zuckerausgleich = Abfüllart 6 „Spunden mit Zuckerausgleich“; Prüfliste ungeprüfter Werte `fachmodelle.md` §8 (Abschlussprüfung durch Anwender)*
- Dropdown Abfüllart (Konzept §7.1 inkl. Zwangskarbonisierung).
- Bei „Zucker je Flasche“: fester Wert `ZuckerProLiter` (vorbelegt aus dem Rechner aus S06) → g je 0,5 L / 0,33 L.
- Zwei Alkoholwerte je Abfüllart (Jungbier / nach Nachgärung). *(Anzeige bereits in S03 vereinheitlicht.)*
- **Anforderung Anwender (2026-11-21, nach Test S03, erneut bestätigt bei S06):** Auswahl „Karbonisierungsart“/Abfüllart im Reiter Abfüllen; **je Variante nur die relevanten Felder sichtbar** (heute sind alle Eingabefelder gleichzeitig sichtbar). Entwurf:
  - Flasche – Zucker in den ganzen Sud: Temperatur, Süßkraft, Wasser Zuckerlösung → Zucker gesamt + je Flasche
  - Flasche – Zucker je Flasche: Ziel-CO2, Restextrakt, Temperatur → g/L fest (Rechner S06 als Vorschlag) → g je 0,5 L / 0,33 L
  - Flasche – Speise: verfügbare Speise → Speise gesamt/je Flasche, ggf. Restzucker
  - Spunden: Temperatur → Spundungsdruck, Grünschlauchzeitpunkt
  - Fass – Zwangskarbonisierung: Temperatur → Druck für Ziel-CO2, kein Zucker
  - Altsude: Abfüllart aus `Spunden`/`Speisemenge` ableiten (−1 = abgeleitet), Rechnung unverändert; Wechsel blendet nur um, ändert keine Werte. Offene Rückfrage an Anwender in S13: weitere Varianten (Fass mit Zucker, Speise + Zucker)?

**S13b Gesamtübersicht fertiges Bier (ext-s13b)** – *neu, Anwender 2026-11-21; umgesetzt als Vorlage `fertigesbier.html` im Ausdruck-Dialog, Aufruf Toolbar + Reiter Abfüllen*
- Kompakte Übersicht „Was ist wirklich in der Flasche“: abgefüllte Menge (gemessen) und Anzahl Flaschen, Alkohol fertiges Bier, Stammwürze Ist, Restextrakt und Vergärungsgrad, Bittere und Farbe Ist, CO2 (Ziel/Ist), Abfüllart mit Zucker bzw. Speise je Flasche, Hefe, Brau-, Abfüll- und Reifedatum, Bewertung. Dazu je Wert die Herkunft (gemessen/berechnet) und der Sollwert zum Vergleich.
- Leicht erreichbar: Knopf im Reiter Abfüllen, in der Toolbar bzw. Sudauswahl (ausgewählter Sud) und im Menü. Als Dialog mit Drucken/PDF über die vorhandene Mustache-Vorlagentechnik (`templatetags.cpp`, `data/Webview/`). Vorhandene `zusammenfassung.html` als Ausgangspunkt prüfen.
- Platz nach S13, weil die Übersicht Abfüllart (S13) und gemessene Mengen (S12) braucht. Eine erste Version mit vorhandenen Daten wäre auch früher möglich.

### Stufe 2+
- **S14 Kalibrierung (ext-s14)**: `DlgAusruestung` mit Gültigkeitsregeln, Median, Ausreißern, Vorschau und Historie, ergänzt um die Treberaufnahme aus Messwerten. *Umgesetzt (Anwender 2026-11-28): Ausbeute, Verdampfung, Treberaufnahme; Median oder Mittelwert wählbar; Altsude einbezogen, abschaltbar („nur Sude mit Messwerten“); Historie mit Liste; Rechnung im Core `Kalibrierung`, Dialog `DlgKalibrierung`, Test `--rundlauf-kalibrierung`; keine DB-Änderung. Kein Undo im Dialog Ausrüstung ⇒ Rücknahme über „alten Wert wiederherstellen“ in der Historie.*
- **S14b Heizleistung und Hefe (ext-s14b, DB 2013)** – *Anwender 2026-11-28*: 1 K/min bleibt Zielwert für den Maischplan. Neu `Ausruestung.Heizleistung` (kW, leer = nicht kalibriert) für Zeitschätzungen; Protokoll-Schritt „Aufheizen zum Kochen“: Temperatur und Zeit beim Start des Brenners → geschätzte Zeit bis ~100 °C (Menge × 4,19 × ΔT / Leistung), Zeit bei Kochbeginn als Messwertpaar ⇒ Kalibrierung der Heizleistung (optional auch aus den Maisch-Aufheizzeiten); Schätzung Ende Brautag. `Hefe.VergaerungsgradEigen` (%): gemessener Vergärungsgrad (bevorzugt Schnellgärprobe, nur Sude mit genau einer Hefe) der Hefe zugeordnet, Übernahme mit Historie, im Rezept vor der Herstellerangabe vorgeschlagen. *Umgesetzt: Messwertpaar = vorhandene Zeilen „Temperatur vor dem Aufheizen“ (Erfassungszeitpunkt = Start) und „Aufheizdauer bis zum Kochen“; Soll aus Heizleistung, sonst Richtwert Aufheizrate; Anzeige „kocht ≈ hh:mm“ und „Ende ≈ hh:mm“ beim Kochen; Maisch-Aufheizzeiten nicht ausgewertet (Wärmekapazität Malz wäre Annahme). Kalibrierung über `DlgKalibrierung` (Heizleistung im Dialog Ausrüstung, Vergärungsgrad über Rohstoffe → Hefe „Vergärungsgrad aus eigenen Suden…“).*
- **S15 Diagramme/Statistik erweitert (ext-s15)**: Verluste je Brauschritt, Hefe-Vergleich, Gärverlauf-Vergleich, CSV-Export. Python nur, wenn ein konkretes Diagramm in QCustomPlot unverhältnismäßig aufwendig wäre (vorher abstimmen). *Umgesetzt (Anwender 2026-11-28): eigener Dialog `DlgStatistik` (Toolbar „Statistik“) mit Verluste je Brauschritt (Soll/Ist-Balken + Verlusttabelle), Gärverlauf-Vergleich (Hauptgärverlauf, Restextrakt/sEVG/Temperatur über Tage), Anlagenparameter über die Zeit (Sudwerte + Historie als Stufenlinie, inkl. Heizleistung); CSV-Export je Reiter und in der Brauübersicht. Hefe-Vergleich besteht seit S05. Nur QCustomPlot, kein Python.*
- **S16 Interaktiver Braumodus (ext-s16)** – *neu, Anwender 2026-11-24; **vor der Umsetzung zuerst theoretisch sauber ausarbeiten und abstimmen** (eigenes Konzept: Ablaufmodell, Zustände, Bedienung, Datenablage)*
  - Nach der Planung die Ausführung starten: Schritt-für-Schritt-Führung durch den ganzen Brauprozess (Hauptguss, Maischen, Läutern, Kochen, Whirlpool, Kühlen, Anstellen); Zeitstempel und Dauern werden automatisch ins Brauprotokoll (S12) eingetragen.
  - Parallele Timeranzeige; je Schritt passende Knöpfe (quittieren, Temperatur bestätigen, Messwert eingeben).
  - Beispiel Maischen: Rast läuft mit Timer, Zwischentemperaturen eingebbar, Hinweise zum Halten der Temperatur, ggf. Erinnerung „Temperatur kontrollieren“; Timer abgelaufen → nach Quittierung startet der Aufheiztimer → erreichte Temperatur mit realem Messwert bestätigen usw.
  - Kochen: Checkliste Hopfengaben/Zutaten nach Plan (Zeitpunkt erreicht → Erinnerung → quittiert) – die einfache Hopfen-Checkliste im Protokoll wurde dafür zurückgestellt.
  - *Ausgearbeitet und freigegeben 2026-11-29* (Konzept `konzept-braumodus.md`, Plan im Planmodus): zuerst eigenständige Spezifikation `doc/braumeister-spezifikation.md` für eine spätere Android-App (ganz eigenständig, eigene Rezepteingabe; dokumentiert Wissen und Funktion, nicht die Qt-Struktur), dann zwei Stufen. Anwendervorgaben: Schritt und Sollwerte auf einen Blick; Timer starten mit der Quittung; Zwischenmessungen werden abgefragt; Verlauf/weitere Schritte als aufklappbare Menüseite; Vorbereitungen in die Wartezeiten einplanen; Hauptguss-Temperatur vor dem Aufheizen messen mit Warmwasser-Hinweis; Nachgusstemperatur als Messwert (Soll 78 °C) mit Hinweis Warmwasser ohne Heizgefäß; automatisch speichern nach jedem Schritt; keine DB-Änderung (neue Codes in Messwerte); am Ende „Sud gebraut“ anbieten.
  - **S16a Grundgerüst (ext-s16a)** – *umgesetzt 2026-11-29*: Core `Brauablauf` (Schrittliste, Zeitplan, Nebenaufgaben first fit, Fortsetzen aus dem Protokoll), Dialog `DlgBraumodus` (Hauptansicht, Menüseite, Messkarten, Checkliste Nebenaufgaben, Alarm, Zurück/Überspringen, Einstellungen, Zeitraffer nur Debug), `AddMesswertCommand`/`RemoveMesswertCommand`, Protokoll-Zeilen „Temperatur erreicht“ und „Nachguss: Temperatur“, Zeitspanne Beginn–Ende, Zwischenwerte als Unterzeilen; Tests `--braumodus`, `--rundlauf-braumodus`.
  - **S16b Erinnerungen und Komfort (ext-s16b)** – *umgesetzt 2026-11-29; Test und Commit gemeinsam mit S16a (Anwender)*: Leiste „Als Nächstes“ mit Gaben-Erinnerungen (Kochen/Whirlpool, Quittung 200+n/300+n) und Alarmen der zeitgebundenen Nebenaufgaben, Dauern der Dekoktions-Teilschritte als Zwischenwert, Rast verlängern (+5 min) und Jodprobe-Verlängerung, Vollbild (F11), Standby-Sperre (Windows), Gaben-Quittungen im Protokoll. *Umsetzung: `Brauablauf::ereignisse` (Gaben + zeitgebundene Nebenaufgaben, Bezugsschritt), Verlängerung als Sollwert der Beginn-Zeile (`Brauablauf::verlaengerung`, im Zeitplan berücksichtigt); Dekoktions-Teilschritte haben seit S16a eigene Codes 1000+10n+t (statt Zwischenwert) und eigene Protokollzeilen.*
  - **S16c Korrekturen nach dem ersten Anwendertest** – *2026-11-29, gemeinsam mit S16a/b committen*: Läuterruhe Standard 30 min; Farbmalz (letzte Maischplan-Zeile Zuschütten mit Malzen, ohne Wasser) wird in der Läuterruhe aufgestreut statt als Rast (Erinnerung, Kontaktzeit aus dem Rezept, `Schritt::zugabeSchritt/zugabeNach`, abschaltbar `FarbmalzLaeuterruhe`); Warmwasser-Nachguss erst ab der Läuterruhe; Abwiegelisten (`Brauablauf::abwiegeliste`) und Hopfen-Stückelung (`Brauablauf::hopfenposten/stueckeln`, `DlgHopfenAbwiegen`); Knopf „Temperatur eintragen“ und Anzeige der nächsten Kontrolle; Fix Kontrollabstand gilt sofort; Erinnerungen in Minuten; offene Kochgaben bei frühem Kochende fällig. Danach: Fortsetzen-Abfrage mit „Neu beginnen, Protokoll löschen“ (Undo bis zur nächsten Quittung), Hopfen-Stückelung mit Chargen und drei Modi (Dreisatz Alpha / gleiche Menge / Dreisatz Öl) und Hinweis-Box. Nach dem abschließenden Anwendertest (2026-12-04/05): Sollwert-Übernahme nach „Zurück“ sichtbar, erste Rastkontrolle nach eingestelltem Abstand, lauter Weckton (Dauerton bis Quittung, `PlaySound`/winmm) und eigener Gong für „Messung fällig“, Enter beendet keine Countdown-Schritte, Messungen des aktiven Schritts über den Knöpfen, ausklappbare Liste „Werte“. **S16a/b/c und S17 gemeinsam committet, ein Tag `ext-s16` (Anwender 2026-12-04; keine Einzel-Tags ext-s16a/b, ext-s17).**
- **S17 (optional) Export ins alte Datenbankformat 2009 (ext-s17)** – *verschoben von S16 (Anwender 2026-11-29); umgesetzt 2026-11-29: Core `DatenbankExport` (Liste der Verluste mit Anzahlen, Kopie mit `ALTER TABLE … DROP COLUMN` der ab 2010 angehängten Spalten, `DROP TABLE` Messwerte/AusruestungHistorie, Hopfen-Modus 2 → −1, Version 2009, VACUUM; bei Fehler keine Zieldatei), Knopf „Kopie für das Original-Programm (2.6.5) speichern...“ in Einstellungen → Datenbank (vorher speichern, Warnung mit Verlusten, Dateiauswahl). Geprüft: Schema identisch zur Vorlage des Originals (master), alle Daten gleich, Core des Originals öffnet die Kopie (`orig-check`), Rückmigration auf 2013 verliert nur die gelisteten Daten.* – *Anwender 2026-11-21*: Kopie der aktuellen Datenbank als Version 2009 speichern, damit das Original-Programm (2.6.5) sie öffnen kann. Vorher Warnhinweis mit Liste der dabei verlorenen Daten (neue Sud-Spalten: Malz-/Wasser-/Whirlpool-Modus, Wasser-Preset, Nachguss-Faktor, Abfüllart, Zucker g/L; Ausrüstung.Treberaufnahme; ab 2011 Sud.Aussentemperatur, Sud.WhirlpoolDeckel, Ausrüstung.WhirlpoolFaktor; Tabellen Messwerte und AusruestungHistorie). Hopfen-Modus 2 wird dabei auf „Keine“ (−1) gesetzt. Zugang unauffällig im Einstellungsdialog, Bereich Datenbank. Umsetzung: Kopie anlegen, neue Spalten/Tabellen per Tabellenumbau entfernen, `Global.db_Version = 2009`.
- **S18 Braumodus-Vorbereitung und Brauanlage als Stückliste (ext-s18a/b/c)** – *Anwender 2026-12-05, Konzept `konzept-vorbereitung-ausruestung.md` (Entscheidungen, Schema freigegeben)*
  - **S18a Datenmodell 2014 und Dialog Ausrüstung** – *umgesetzt 2026-12-05*: `Geraete` erweitert (Art, Anzahl, Maße Kegelstumpf, Material, Hitzefestigkeit, Leistung, Wirkungsgrad, Einsatz-Bitmaske, Reinigung, Desinfizieren, Beschreibung; virtuell VolumenMasse/Info, `stuecklisteHtml`), `Ausruestung` + Verfahren, Kuehlart, Füllgrade, Kurzbeschreibung, neue Tabelle `SudGeraete` (`ModelSudGeraete`; Teilen ja, Kopieren nein, Löschen mit Sud); Migration 2013 → 2014, Vorlage-DB, Export 2009; Dialoge `DlgGeraet`, `DlgStueckliste`; Template-Tags; Test `--rundlauf-geraete`.
  - **Neu (Anwender 2026-12-05, mit S18b umsetzen): Plausibilitätsprüfung von Eingaben.** Wertebereiche gegen Tippfehler, z. B. Umgebungs-/Außentemperatur −30 … 45 °C, Würze-/Kesseltemperatur 0 … 100 °C, weitere sinnvolle Grenzen (Mengen, Stammwürze, Zeiten, Leistungen, Behältermaße). Bei Über-/Unterschreiten Meldung mit Rückfrage „Ist der Wert wirklich richtig?“ (übernehmen oder korrigieren), kein hartes Sperren.
  - **S18b Startseite und Plausibilitätsprüfung** – *umgesetzt 2026-12-05*: Core `Brauvorbereitung` (Zuordnung aus `SudGeraete`/Vorschlag, Behälterbedarf, Warnungen, Checkliste, Code `SchrittVorbereitung` 500+n) und `Plausibilitaet` (Bereiche je Messwert/Sud-Spalte/Gerät); Dialog `DlgBrauvorbereitung` (3 Reiter), Knopf „Vorbereitung“ im Braumodus; Rückfrage über `Plausibel::bestaetigen` in Braumodus, Brauprotokoll, `DoubleSpinBox(Sud)`, `DoubleSpinBoxDelegate`, Gärverlauf, `DlgGeraet`, `DlgAusruestung`; Test `--rundlauf-vorbereitung`.
  - **S18c Ablauf je Verfahren, Heizquellen, Abkühlen, DMS, Faktor K** – *umgesetzt 2026-12-05*: `BierCalc` Wärmemodelle (`waermeverlust`, `abkuehlen`, `abkuehlDauer`, `aufheizdauer`, `leistungKochen`) und DMS (`smmMalz`, `smmRate`, `dms`); `Brauvorbereitung` (Leistung effektiv, Topf/Behälter-Gefäß, DMS-Schätzung/-Text, Schalterstand, Koch-Empfehlung, `faktorK`, `heizfaktorSud`); `Brauablauf` je Verfahren/Kühlart, Nebenaufgaben 11/12 und gerätebezogen; Messwerte-Codes `SchrittHeizquelle` 10000 + GeraetID, `GroesseDeckelAb` 11; Heizquellen-Leiste in `DlgBraumodus`, DMS + „offen bis“ in `DlgBrauvorbereitung`, Anzeige im Brauprotokoll; Kalibrierung `Heizfaktor` (6, nur Verlauf); Test `--rundlauf-waerme`, Option `--anlage-standard`. Danach: Etiketten.
- **S19 Etiketten (ext-s19a/b/c)** – *Anwender 2026-12-05, Konzept `konzept-etiketten.md`*
  - **S19a Bögen und Druck** – *umgesetzt 2026-12-05*: Core `Etikettenbogen` (Raster ab Papierkante, Zeile/Spalte, Seiten, Warnungen, JSON); `DlgEtikett` Bereich „Etikettenbogen“ (mitgelieferte und eigene Bögen, Startposition je Bogen mit Weiterschalten nach dem Druck, Druckversatz je Drucker, „Bogen füllen“, Testbogen), Rasterdruck auf ganzer Seite, Vorlage unverzerrt eingepasst; Einstellungen in der INI-Gruppe `DlgEtikett` (`Bogen`, `BoegenEigen`, `Start/<Bogen>`, `Versatz/<Drucker>`); keine DB-Änderung; Test `--rundlauf-etiketten`.
  - **S19b Vorlagen erstellen** – *umgesetzt 2026-12-05*: Core `Etikettvorlage` (Katalog mit Gruppe/Bedeutung/Entwurfszeile, eigene Tags aus dem Kontext, `wert()` für Pfade, `svgErzeugen()` in mm mit Inkscape-Führungslinien für den Sicherheitsabstand, `pruefen()`: zerteilte/unbekannte Platzhalter, Fließtext mit Inhalt, shape-inside, Filter, Masken, Platzhalter in style, viewBox/mm, fehlende Bilder; XML-Kommentare ausgenommen); `DlgEtikett` Bereich „Platzhalter und Vorlage“ (anhakbare Liste mit Wert, Doppelklick einfügen/kopieren, „Etikettvorlage erstellen…“ mit Name/Größe/Sicherheitsabstand, Zuordnung zum Sud, Prüfung, Hilfe „Inkscape“); rechter Bereich nicht mehr komplett gesperrt ohne Vorlage; keine DB-Änderung; Test `--rundlauf-etiketten` erweitert.
  - **S19c Erweiterungen** – *umgesetzt 2026-12-05*: Core `Etikettvorlage::Daten/datenAusSud()/kontext()/getreide()` → Bereich `{{Etikett.*}}` (Flaschen, Flaschengroesse, MHD, MHDMonat, Zutaten mit glutenhaltigem Getreide in Großbuchstaben, Allergene, Sterne); `DlgEtikett` MHD-Monate (INI `DlgEtikett/MHDMonate`), Bereich „Weitere Motive auf dem Bogen“ (INI `DlgEtikett/Motive/<SudID>`, JSON pfad/anzahl), Druck im Bogenraster nacheinander, `{{n}}`/`{{N}}` über alle Motive; Trennlinie auch im Bogenraster bedienbar. QR-Code zurückgestellt.
- **S20 Bugfix (ext-s20)** – *Anwender 2026-12-05 („ja passt, mach das so“)*
  - **Braumodus**: neuer Schritt 1 `start.anlage` „Brauanlage und Einstellungen“ (Kennwerte der Anlage, Auswahl/Bearbeiten der Anlage, Quittung Code `SchrittAnlage` 16 / GroesseBeginn); danach einmalig `DlgBrauvorbereitung` (Anlage dort nicht wählbar), Knopf „Vorbereitung“ entfällt.
  - **Flaschen je Sud, DB 2015**: Spalte `Sud.Flaschen` („Groesse:Anzahl;…“, `ModelSud::flaschenLesen/Text/Anzeige/Anzahl/Liter`); Reiter Abfüllen Tabelle Größe/Anzahl mit Vorschlag, Rest, Zucker/Speise je Flasche; Standard-Flaschengröße sofort in der INI; Kopieren/Teilen ohne Flaschen; Export 2009.
  - **Etiketten**: Umschalter „Etiketten für alle Flaschen des Suds“ (INI `DlgEtikett/AlleFlaschen/<SudID>`, Vorlage je Größe `DlgEtikett/FlaschenVorlagen/<SudID>`), Motive mit Flaschengröße, `{{Etikett.FlaschenListe}}`, `{{Etikett.Flaschengroesse}}` je Auftrag.
  - **Doku Android**: `doc/android-uebertragung.md` (Bestand, zu portierende Dateien, Lücken).
- **S21 Bugfix (ext-s21)**: *Anwender 2026-12-10*, Bugliste und Umsetzungsplan in `bugliste-s21.md`. Keine DB-Änderung (DB bleibt 2015). Danach vollständiger Endtest (`endtest-s21.md`, `optimierungsliste.md`).
  - Bug 1 Neue Rast ohne Namen (Platzhalter „Rast“): *umgesetzt 2026-12-11* (dazu: Listenauswahl über `activated`)
  - Bug 2 Hefe-Auswahl in Braudaten/Braumodus (Trockenhefe): *umgesetzt 2026-12-11* (`hefeanstellen.*`, Filter in `DlgRohstoffAuswahl`)
  - Bug 3 Anstellen an einem späteren Tag („Jetzt anstellen“): *umgesetzt 2026-12-11* (`DlgAnstellen`, `ModelSud::gaerbeginn/anstellenOffen`, Messwert 9/9)
  - Bug 4 Zucker reagiert auf den Restextrakt des Jungbiers: *umgesetzt 2026-12-11* (`ModelSud::sreEnde`)
  - Bug 5 Abfüllart springt (Mausrad/Tastatur): *umgesetzt 2026-12-11* (`ComboBox::setNurAuswahlliste`)
- **S22 Befunde Endtest S21 (ext-s22)**: *Anwender 2026-12-11 („mache mit s22 dem fix aller befunde weiter“)*. Keine DB-Änderung. Umgesetzt B1–B5, V1–V4, V6, O2–O6 (V5 kein Fehler); O1 (Übersetzungen) und O7 (Mausrad Spinfelder) nicht gefordert. Status je Befund: `optimierungsliste.md` Abschnitt E, Test: `endtest-s22.md`, neuer Test `--rundlauf-s22`.
- **Zurückgestellt**: Malzpotential, Zuckerarten-Liste.

## Kritische Dateien
`kleiner-brauhelfer-core/modelsud.{h,cpp}` (dataExt, setDataExt_impl, update, updateWasser) · `modelhopfengaben.cpp` · `modelmalzschuettung.cpp` · `biercalc.{h,cpp}` · `database.cpp`, `database_update.cpp` · `brauhelfer.{h,cpp}` · `importexport.cpp` · `sudobject.*` · `kleiner-brauhelfer/tabrezept.{cpp,ui}`, `tababfuellen.{cpp,ui}`, `dialogs/dlgbrauuebersicht.*`, `dialogs/dlgausruestung.*`, `widgets/` · `templatetags.cpp` · `.pro`-Dateien.

## Verifikation
- Jede Stufe: Build mit qmake fehlerfrei, App startet.
- Regressionsvergleich: Alle Sude der Referenz-DB haben vor und nach der Stufe identische `erg_*`- und Virtualwerte (Ausnahme: bewusst neue Felder).
- Moduswechsel-Test: In jedem neuen Dropdown hin und zurück schalten, dabei bleiben alle Werte unverändert. Danach eine Eingabe machen, dann wird wie gewohnt nachgerechnet.
- Ab S07: Alte 2009-DB wird migriert, Backup ist vorhanden, Daten sind vollständig, ein kbh-Export lässt sich in v2.6.5 importieren.
- Manuelle Testcheckliste je Stufe im Commit bzw. in der Doku festhalten.
