# GUI-Schicht (`kleiner-brauhelfer/`)

## Start & Hauptfenster
- `main.cpp`: Settings (INI `kleiner-brauhelfer-2.ini`), DB-Wahl/-Kopie aus Ressource, Versionsprüfung + Update, `bh = new Brauhelfer(path)`, Ressourcen kopieren, `MainWindow`.
- `mainwindow.cpp/.ui`: `QTabWidget tabMain` mit `TabSudAuswahl`, `TabRezept`, `TabBraudaten`, `TabGaerverlauf1` (Hauptgärung), `TabAbfuellen`, `TabGaerverlauf2` (Nachgärung). Tabs erhalten `setup(mSud)`.
- Dialoge über Toolbar-Actions: `DlgAbstract::showDialog<DlgX>(this, action)` (nicht-modal, max. eine Instanz je Typ über statisches `DLG::Dialog`, `dialogs/dlgabstract-inl.h`). Beispiele: `DlgRohstoffe`, `DlgAusruestung`, `DlgBrauUebersicht`, `DlgPrintout`, `DlgEtikett` (ext-s19a: Bereich „Etikettenbogen“ im Code aufgebaut – Core `Etikettenbogen`, Rasterdruck ab Papierkante, Startposition je Bogen, Druckversatz je Drucker, INI-Gruppe `DlgEtikett`; ext-s19b: Bereich „Platzhalter und Vorlage“ – Core `Etikettvorlage`: Platzhalter-Katalog anhakbar mit Wert des Suds, Doppelklick fügt im Bearbeitungsmodus ein bzw. kopiert, „Etikettvorlage erstellen…“ schreibt einen SVG-Entwurf nach `data/Etiketten/` und ordnet ihn dem Sud zu, Vorlagenprüfung nach jedem Neuladen, Hilfe „Inkscape“, `QFileSystemWatcher` auf die Vorlagendatei (Neuladen nach 500 ms, Beobachtung nach jedem Ersetzen erneuert, im Bearbeitungsmodus Abgleich über Änderungszeit); Spinboxen der Projektklassen wegen Mausrad; PDF-Ausgabe immer über `QImage` mit höchstens 600 dpi (`alsBild()`/`bildFaktor()`), weil `QPdfEngine` in Qt 6.11 gefüllte SVG-Pfade zusätzlich mit schwarzer Kontur der Breite `stroke-width` bzw. 1 Einheit zeichnet, auch bei `stroke:none`; Windows-Druck ist korrekt, bleibt Vektor), `DlgBewertungen`, `DlgEinstellungen`, `DlgDatenbank`, `DlgEinstellungen` (ext-s17: Knopf „Kopie für das Original-Programm (2.6.5) speichern...“ im Bereich Datenbank, `DatenbankExport`), `DlgBrauprotokoll` (ext-s12, `setSud(mSud)`, Tabelle mit Zell-Widgets, Aktualisierung gebündelt per `QTimer` bei `Brauhelfer::modified`; Richtwert Aufheizrate in den Einstellungen der Dialoggruppe), `DlgBraumodus` (ext-s16, Toolbar „Braumodus“ und Knopf im Tab Braudaten; UI im Code aufgebaut, keine .ui: Hauptansicht + überlagernde Menüseite ☰/F2; Schritte aus Core `Brauablauf`; Timer über Zeitstempel, QTimer 1 s nur Anzeige; quittieren = Undo-Makro aus Messwerten, Dauer und Beginn des Folgeschritts; automatisch speichern über `actionSpeichern`; Abschluss über `btnSudGebraut`; Einstellungen INI-Gruppe `DlgBraumodus`, Zeitraffer nur im Debug-Build; ab ext-s16b Leiste „Als Nächstes“ (Erinnerungen, „Erledigt“ = Quittung Größe 9), „+5 min“/Jodprobe-Verlängerung, F11 Vollbild, `SetThreadExecutionState` gegen Standby unter Windows; ab S16c Knopf „Temperatur eintragen“, Listen-Knöpfe bei Nebenaufgaben, modaler `DlgHopfenAbwiegen` für die Hopfen-Stückelung, Stand nur im Speicher des Braumodus).
- Speichern/Verwerfen: `MainWindow::saveDatabase/discardDatabase` → `bh->save()/discard()`.
- Module ein-/ausblendbar: `Settings::Module` Flags (`settings.h`), `modulesChanged()` in Tabs. `gSettings->ForceEnabled` hebelt Status-Sperre aus („Eingabefelder entsperren“).

## Bindung UI ↔ Sud
- `SudObject mSud` (core) hält aktuelle SudID/Zeile, Getter/Setter je Sud-Spalte (`getSW()`, `setSudhausausbeute()` …, Makro `Q_PROPERTY_SUD`) und `ProxyModel`s der Kindtabellen (`mSud->modelMalzschuettung()` …).
- Sud laden: `TabSudAuswahl::doubleClicked` → `MainWindow::loadSud` → `mSud->load(id)` → `loadedChanged`.
- Einfache Felder: `DoubleSpinBoxSud`/`SpinBoxSud` (`widgets/`) mit `setColumn(mSud, ModelSud::ColX)`; schreiben nur bei Fokus via Undo-Command; `updateValue()` in `updateValues()` der Tabs. Ab ext-s12 `setMesswert(schritt, groesse)`: Eingabe → `SetMesswertCommand` (Messwert + Sud-Feld), Anzeige kursiv/Tooltip, solange nicht gemessen (Braudaten, Abfüllen).
- Listen von Gaben: dynamische Widgets `WdgMalzGabe`, `WdgHopfenGabe`, `WdgHefeGabe`, `WdgWeitereZutatGabe`, `WdgRast`, `WdgWasseraufbereitung` (Basis `WdgAbstractProxy`: `data(col)`, `setData(col,v)` → Undo, `remove/moveUp/moveDown`). Aufbau in `TabRezept::*_modified()` bei `rowsInserted/Removed/layoutChanged`.
- Neue Gabe: `DlgRohstoffAuswahl` (Rohstoff aus Lager wählen) → `mSud->modelX()->append({SudID, Name, …})`. Übernahme aus anderem Sud: `DlgUebernahmeRezept` + `bh->sudKopierenModel`.
- Fehlende Rohstoffe: `TabRezept::checkRohstoffe()` bietet `Model*Gaben::import()` an.
- Status-Sperren: `TabRezept::checkEnabled()` (Felder bei Status ≠ Rezept deaktiviert).

## Undo
- `commands/undostack.h` (`gUndoStack`), `SetModelDataCommand(model,row,col,value)` mit Merge; `SetMesswertCommand(bh,sudRow,schritt,groesse,wert,methode,…)` (ext-s12) für Messwerte inkl. Sud-Feld, Undo stellt Messwert und Feld wieder her; `AddMesswertCommand`/`RemoveMesswertCommand` (ext-s16) für Zwischenwerte (Zuordnung über Zeitstempel, sekundengenau). Abschaltbar per INI `[General] UndoEnabled`. Programmatische Massenänderungen (Import, Kopieren) laufen **ohne** Undo direkt über die Modelle.

## Darstellung/Ausgabe
- Charts: `charts/chart*.cpp` (QCustomPlot), z. B. `ChartMalz`, `ChartHopfen`, `ChartMaischplan` im Rezept-Tab.
- HTML-Ansichten (Spickzettel, Zusammenfassung, Sudinfo, Ausdruck): `templatetags.cpp` baut Mustache-Kontext (`Rezept`, `Sud`, `Zutaten`, `Maischplan`, `Wasser`, `Anlage`, `Tags`), Templates `data/Webview/*.html` (+ `_en/_nl/_sv`), Rendering `helper/mustache.cpp`, `widgets/wdgwebvieweditable`.
- Hilfe-Dock: Tooltip des fokussierten Widgets wird angezeigt (`MainWindow::focusChanged`).

## Konventionen
- UI in Qt Designer `.ui`; eigene Widgets als promoted custom widgets (`widgets/*.h`, `charts/*.h`).
- `WidgetDecorator::addDecorator(...)` am Ende von `setup()` (Hervorhebung geänderter Werte; bei programmatischen Massenänderungen `WidgetDecorator::suspendValueChangedClear = true/false` setzen, siehe `TabRezept::on_btnMalzAusgleichen_clicked`).
- UI-Texte deutsch mit `tr()`; Übersetzungen `translations/kbh_{en,nl,sv}.ts/.qm` (+ `.qph`), Templates je Sprache separat.
- Tabellen: `widgets/tableview.h` mit `appendCol({col, visible, canHide, width, delegate})` (`TableView::ColumnDefinition`) + Delegates aus `model/`.
- Neue Dateien in `kleiner-brauhelfer.pro` (`SOURCES`, `HEADERS`, `FORMS`) eintragen.
- Kennzeichnung (ab ext-s04): schreibgeschützte `DoubleSpinBox`/`SpinBox` = berechneter Wert ⇒ automatisch `gSettings->paletteBerechnet` (Priorität: geändert > Fehler > berechnet > normal). Berechnete Felder daher per `setReadOnly(true)` (nicht `setDisabled`) darstellen; `setDisabled` bleibt für Status-Sperren.
- Exakte Werte (ab ext-s01b): `DoubleSpinBoxSud`/`SpinBoxSud` schreiben beim Zurückstellen auf den Anzeigewert vom Fokusbeginn den exakten Modellwert zurück.
- Modus-Auswahlen (ab ext-s01): `ComboBox` mit Gesamt-Tooltip (alle Modi erklärt) + Tooltip je Eintrag via `setItemData(i, text, Qt::ToolTipRole)`; Index = Enum + Offset; Moduswechsel darf keine Werte ändern.
