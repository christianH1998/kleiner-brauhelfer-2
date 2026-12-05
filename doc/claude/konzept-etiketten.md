# Konzept S19 – Etiketten: Bögen, Startposition, Vorlagen erzeugen

Stand 2026-12-05, Freigabe durch den Anwender („19 a, b und c klingen gut, mach das so“).

## Ausgangslage (Code `kleiner-brauhelfer/dialogs/dlgetikett.cpp`)
- Je Sud eine Zeile `Etiketten` (Pfad der SVG-Vorlage, Anzahl, Breite/Höhe, Abstände, Ränder, Papier, Ausrichtung, Hintergrundfarbe).
- Druck `onPrinterPaintRequested`: Etiketten zeilenweise ab der linken oberen Ecke des **bedruckbaren Bereichs** (Seitenränder über `QPageLayout`, Druckerminimalränder verschieben das Raster). Keine Startposition, keine Bogen-Vorlagen.
- Platzhalter: Mustache `{{…}}` aus `TemplateTags::erstelleTagListe` (Bereiche `Rezept`, `Sud`, `Anlage`, `Fertig`, `Tags` …), dazu `{{n}}`/`{{N}}`. Qt zeigt SVG Tiny 1.2.

## Anlage des Anwenders
Versandetiketten 70 × 36 mm, 24 je A4 (2400 Etiketten / 100 Blatt) ⇒ 3 Spalten × 8 Zeilen, kein Zwischenabstand, Rand oben/unten 4,5 mm, links/rechts 0 mm.

## Entscheidungen
| # | Thema | Entscheidung |
|---|---|---|
| 1 | Umfang | S19a, S19b, S19c umsetzen |
| 2 | Startposition | gehört zum **Bogen**, nicht zum Sud: je Bogen wird „nächstes freies Etikett“ gespeichert (Einstellungen). Nach dem Drucken fragt die App, ob die Startposition weitergeschaltet werden soll. |
| 3 | Platzhalter | Katalog mit Beschreibung; anhakbar; Knopf „Etikettvorlage erstellen“ erzeugt ein SVG in Etikettengröße mit den angehakten Platzhaltern, Hinweis „Entwurf – in Inkscape gestalten“ |
| 4 | Grafikprogramm | Inkscape (kostenlos, SVG ist sein Standardformat, mm-Einheiten); Hinweise zu den Grenzen der Qt-Anzeige in der Hilfe des Dialogs |

## S19a – Bögen und Druck (keine DB-Änderung) – umgesetzt 05.12.
- **Bogen** = Name, Papier (A4 hoch), Etikett B × H, Spalten × Zeilen, Rand oben/links, Abstand horizontal/vertikal. Mitgeliefert (nach Geometrie benannt, ohne Herstellernummern): A4 70 × 36 (3 × 8), 70 × 37 (3 × 8), 70 × 42,3 (3 × 7), 105 × 37 (2 × 8), 105 × 48 (2 × 6), 105 × 74 (2 × 4), 210 × 297 (1 × 1). Eigene Bögen: „Als Bogen speichern…“, „Bogen löschen“ (nur eigene); Ablage in den Einstellungen (INI, JSON).
- Auswahl „frei (wie bisher)“ = bisheriges Verhalten unverändert.
- Auswahl eines Bogens schreibt Etikettgröße, Abstände und Ränder in die Etiketten-Zeile des Suds (wie bisher je Sud gespeichert) und druckt im **Bogenraster**: ganze Seite (`setFullPage`), Position je Zelle ab Papierkante = Rand + Index · (Maß + Abstand) + Druckversatz, unabhängig von den Druckerminimalrändern.
- **Startposition** (Zeile/Spalte) je Bogen; Druck beginnt dort, Folgeseiten ab Zelle 1. Nach Druck/PDF Rückfrage „Startposition auf Zeile x, Spalte y weiterschalten?“.
- **Anzeige**: „3 × 8 = 24 je Bogen · 20 Etiketten ab Zeile 2, Spalte 1 ⇒ 1 Bogen“; Warnungen: Raster passt nicht aufs Papier; Rand < 4 mm („Drucker drucken meist nicht bis zum Rand: wichtige Inhalte ≥ 4 mm vom Etikettenrand“).
- **„Bogen füllen“**: Anzahl = freie Etiketten bis zum Bogenende ab Startposition.
- **Testbogen**: druckt nur die Zellränder mit Nummern (auf Normalpapier, gegen das Licht auf den Etikettenbogen legen).
- **Druckversatz** x/y in mm je Drucker (Einstellungen); PDF nutzt den Versatz des Etikettendruckers.

## S19b – Vorlagen erstellen – umgesetzt 05.12.
Abweichungen: Hilfsrahmen als Inkscape-Führungslinien (werden nicht gedruckt) statt eigener Ebene; Gruppen Bier, Daten, Abfüllen, Nummerierung, eigene Tags (Zutaten folgt mit S19c); leere Fließtext-Reste (wie in den mitgelieferten Vorlagen) werden nicht gemeldet.
- Platzhalter-Katalog (Gruppen Bier, Brauen, Abfüllen, Zutaten, Nummerierung, eigene Tags) mit Beschreibung und aktuellem Wert des gewählten Suds; anhakbar.
- „Etikettvorlage erstellen…“: SVG in Etikettengröße (mm, viewBox in mm), Hilfsrahmen Beschnitt/Sicherheitsabstand auf eigener Ebene, angehakte Platzhalter als einfache Textzeilen, Name wählbar, Ablage in `data/Etiketten/`, Zuordnung zum Sud. Hinweis: Entwurf, Gestaltung in Inkscape.
- Platzhalter per Doppelklick an der Cursorposition einfügen (Editiermodus).
- **Vorlagenprüfung**: unbekannte Platzhalter, zerrissene `{{…}}` (über mehrere `tspan`), `flowRoot`, Filter/Masken; Anzeige als Liste.
- Hilfe-Text „Eigenes Etikett mit Inkscape“ (Schritte und Fallstricke).

## S19c – Erweiterungen – umgesetzt 05.12.
Abweichungen: Platzhalter unter `{{Etikett.*}}`; Abfüllart gab es schon (`Fertig.Abfuellart`); Bewertung als Sterne (`Etikett.Sterne`, Zahl weiterhin `Sud.Bewertung`); weitere Motive nur im Bogenraster.
- Neue Platzhalter: Abfüllart, Flaschen (Anzahl/Größe aus Abfüllen, soweit vorhanden), Mindesthaltbarkeit (Abfülldatum + einstellbare Monate), Zutatenliste mit Allergenhinweis (Gerste, Weizen u. a. aus Malz-Namen), Bewertung.
- Mehrere Motive auf einem Bogen: Liste (Vorlage, Anzahl) je Sud, Druck nacheinander im Raster. Speicherort: Einstellungen (INI) je Sud – Entscheidung des Anwenders 05.12.
- QR-Code: zurückgestellt (kein Generator in Qt), auf Nachfrage.

## S20 – Flaschen je Sud (Bugfix-Stufe, umgesetzt 05.12.)
Anwender: „Pro Sud sollte die Auswahl der Flaschen einstellbar sein … Etiketten nach Anzahl / Etiketten für kompletten Sud“.
- Quelle der Flaschen: neue Spalte `Sud.Flaschen` (DB 2015), Eingabe im Reiter Abfüllen (Tabelle Größe/Anzahl). Ohne Einträge gilt wie bisher die Standard-Flaschengröße der INI (`TabAbfuellen/FlaschenGroesse`, jetzt sofort gespeichert).
- Umschalter „Etiketten für alle Flaschen des Suds“ (je Sud, INI): je Flaschengröße ein Druckauftrag mit der Anzahl aus Abfüllen und wählbarer Vorlage (Standard Vorlage des Suds); danach im Raster die weiteren Motive. Ohne eingetragene Flaschen gilt die freie Anzahl.
- Platzhalter: `{{Etikett.Flaschengroesse}}` je Auftrag (Größe der Flaschen bzw. des Motivs, sonst erste Größe des Suds bzw. Standard), `{{Etikett.Flaschen}}` = Summe, `{{Etikett.FlaschenListe}}` = „40 × 0,5 L, 12 × 0,33 L“. Motive haben eine Spalte Flaschengröße.
