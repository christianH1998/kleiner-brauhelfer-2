# Konzept S18 – Brauanlage als Stückliste, Vorbereitungsseite, Heizquellen, Abkühlen

Stand 2026-12-05, Entwurf zur Abstimmung. Grundlage: Anwenderwünsche vom 05.12. (zwei Runden).
Reihenfolge freigegeben: S18a → S18b → S18c, danach Etiketten.

## 1 Entscheidungen des Anwenders (05.12.)

| Nr. | Thema | Entscheidung |
|---|---|---|
| 1 | Abkühlen | Gemeint ist die **Ausschlagwürze**. Zusätzlich die **Läuterwürze in den Zwischenbehältern** von Beginn des Läuterns bis der Topf wieder auf der Heizquelle steht: Abkühlung aus Bottichmaßen, Material und „Deckel ja/nein“ ⇒ Starttemperatur für das Aufheizen zum Kochen. |
| 2 | Hitzefestigkeit | Wird geprüft: max. Temperatur je Behälter gegen die Würzetemperatur beim Umfüllen. Außerdem die geschätzte Temperatur nach der Whirlpoolruhe im offenen Topf, und ob die Ruhe reicht, um unter die Grenze zu kommen. |
| 3 | Anlage im Braumodus | Die Brauanlage ist auf der Startseite **auswählbar**, mit Kurzbeschreibung und Knopf „Stückliste anzeigen“. |
| 4 | Bittere bei No-Chill | **Erst erklären, nicht umsetzen** (siehe Abschnitt 7). |
| 5 | Füllgrade | Standard 80 % (Gärung) und 90 % (Umfüllen) passen. **Maße der Behälter und Füllgrade sind einstellbar.** |
| 6 | Reihenfolge | S18a → b → c, dann Etiketten |
| Zusatz | Heizquellen | Art und Anzahl wählbar (z. B. Gasbrenner + 2 Tauchsieder). Zuordnung je Brauschritt, **während des Brauens ein-/ausschaltbar** (sichtbare Schalter). Zeitschätzungen und Rechnungen berücksichtigen die tatsächlich eingeschaltete Leistung, z. B. 1 statt 2 Sieder. |

## 2 Datenmodell (Datenbank 2014)

### 2.1 Tabelle `Geraete` erweitern (heute: ID, Bezeichnung, AusruestungAnlagenID, Deleted)
Neue Spalten werden **hinten angehängt**, damit der Export ins Format 2009 sie per `DROP COLUMN` entfernen kann:

| Spalte | Typ | Bedeutung |
|---|---|---|
| `Art` | INTEGER | 0 Sonstiges, 1 Topf/Kessel, 2 Läutereinsatz (Läuterhexe, Senkboden), 3 Läuterbottich, 4 Gärbottich/Behälter, 5 Kühler Tauch, 6 Kühler Gegenstrom/Platte, 7 Heizquelle Gas, 8 Heizquelle Elektro-Platte/Induktion, 9 Tauchsieder, 10 Messgerät, 11 Malzrohr/All-in-One, 12 Beutel (BIAB) |
| `Anzahl` | INTEGER | Standard 1 |
| `Volumen` | REAL | L (Behälter) |
| `DurchmesserOben`, `DurchmesserUnten`, `Hoehe` | REAL | cm (Behälter, Kegelstumpf; unten leer = Zylinder; aus Volumen geschätzt, wenn leer) |
| `Material` | INTEGER | 0 Edelstahl, 1 Kunststoff HDPE, 2 Kunststoff PP, 3 Aluminium, 4 Emaille, 5 Glas |
| `MaxTemperatur` | REAL | °C, Vorschlag aus dem Material (HDPE 80, PP 100, Metall/Glas leer = unkritisch) |
| `Leistung` | REAL | kW Nennleistung (Heizquellen) |
| `Wirkungsgrad` | REAL | % (Vorschlag: Gas 40, Platte 70, Induktion 85, Tauchsieder 95) |
| `Einsatz` | INTEGER | Bitmaske der Standard-Brauschritte: Hauptguss, Maischen, Läutern, Zwischenbehälter, Kochen, Whirlpool, Kühlen, Gärung, Nachguss |
| `Reinigung` | REAL | min Reinigungszeit, 0 = keine Aufgabe |
| `Desinfizieren` | INTEGER | 0/1 |
| `Beschreibung` | TEXT | Kurzbeschreibung des Geräts |

Bestehende Einträge: `Art` = 0, `Anzahl` = 1, alles andere leer ⇒ Verhalten unverändert.

### 2.2 Tabelle `Ausruestung` (Brauanlage) ergänzen
| Spalte | Bedeutung |
|---|---|
| `Verfahren` | 0 Maischtopf + Läuterbottich (bisher), 1 Ein-Topf mit Läutereinsatz, 2 Drei-Gefäß, 3 BIAB, 4 All-in-One |
| `Kuehlart` | 0 Tauchkühler (bisher), 1 Gegenstrom/Platte, 2 Wasserbad, 3 ohne Kühler (No-Chill im Behälter) |
| `FuellgradGaerung` | % Standard 80 |
| `FuellgradUmfuellen` | % Standard 90 |
| `Kurzbeschreibung` | Text für die Startseite. Die bestehende `Bemerkung` bleibt die ausführliche Notiz. |

Migration: bestehende Anlagen erhalten Verfahren 0 und Kühlart 0. Die bisherige `Heizleistung` (kalibriert, effektiv) bleibt erhalten: Ist keine Heizquelle erfasst, wird sie wie bisher genutzt (Abschnitt 4).

### 2.3 Neue Tabelle `SudGeraete` (tatsächlicher Einsatz am Brautag)
`ID, SudID, GeraetID, Einsatz (Bitmaske), Anzahl, Deleted`. Sie wird beim Bestätigen der Startseite angelegt. Ohne Einträge gilt der Standard der Anlage. Damit ist im Protokoll nachvollziehbar, womit gebraut wurde. Beim Kopieren/Teilen des Suds nicht übernehmen (gehört zum Brautag).

### 2.4 Protokoll (Tabelle `Messwerte`, keine neue Tabelle)
- Abhaken der Vorbereitungs-Checkliste: neue Schritt-Codes `SchrittVorbereitung + k`.
- **Heizquellen schalten**: Code `SchrittHeizquelle + GeraetID`, Größe „Ein/Aus“, Zeitstempel. Daraus werden die Leistung über der Zeit und die Kalibrierung rekonstruiert.

### 2.5 Mitzuziehen
Spalten-Enums (`ModelGeraete`, `ModelAusruestung`, neues `ModelSudGeraete`), `database_update.cpp` (2013 → 2014), Template-DB `data/kb_daten.sqlite`, Import/Export kbh (Anlage mit Geräten), `DatenbankExport` (Liste der Verluste ergänzen), `kbh-dump`/Regression, `datenmodell.md`.

## 3 Bedienung

### 3.1 Dialog Ausrüstung (S18a)
- Felder für Verfahren, Kühlart, Füllgrade und Kurzbeschreibung.
- Tabelle Geräte mit den neuen Spalten. Je nach Art werden nur die passenden Felder angezeigt (Behälter: Volumen/Maße/Material, Heizquelle: Leistung/Wirkungsgrad).
- Knopf „Stückliste“: druckbare Übersicht.

### 3.2 Braumodus-Startseite(n) (S18b) – umgesetzt 05.12.
Umsetzung als eigener Dialog mit drei Reitern (`DlgBrauvorbereitung`), Logik im Core (`Brauvorbereitung`). Die Verknüpfung „Abgehakt ⇒ Nebenaufgabe erledigt“ gilt für k = 1, 2, 3, 6, 8; die Ablösung der festen Reinigungsaufgaben durch Aufgaben je Gerät folgt mit S18c.
Vor Schritt 1 gibt es eine Startseite mit drei Reitern. So bleibt sie auch im Vollbild übersichtlich.
1. **Übersicht**
   - Anlage (Auswahl), Kurzbeschreibung, Knopf „Stückliste“
   - Rezeptkennzahlen; Hauptguss L und Einmaischtemperatur; Nachguss L und °C; Kochzeit; Gaben; Hefe; Anstellmenge
   - geplanter Zeitplan mit Ende, bei No-Chill „Anstellen ≈ morgen hh:mm“
2. **Geräte je Brauschritt**
   - Vorschlag aus `Einsatz`, je Schritt änderbar
   - Anzahl verfügbar (z. B. „Tauchsieder: 1 von 2“)
   - Zahl der Behälter mit Begründung: Gärung ⌈Anstellmenge / (V · Füllgrad Gärung)⌉, Zwischenbehälter ⌈Pfannevollwürze / (V · Füllgrad Umfüllen)⌉, vorbereitet wird das Maximum
   - Warnungen: zu wenig Behälter, Hitzefestigkeit, Topf zu voll zum Kochen
3. **Checkliste „vor Schritt 1“**
   - wird aus der Zuordnung erzeugt (Topf sauber, Läuterhexe eingesetzt, N Behälter gereinigt/desinfiziert, Heizquellen angeschlossen, Gas voll, Messgeräte …)
   - Abgehaktes entfällt als spätere Nebenaufgabe

### 3.3 Heizquellen-Schalter (S18c) – umgesetzt 05.12.
- Im Kopf der Hauptansicht eine Leiste mit einem Schalter je Heizquelle (Symbol Flamme/Blitz/Sieder, **an = farbig leuchtend, aus = grau**, darunter kW).
- Beim Beginn eines Heizschritts werden die Schalter nach der Zuordnung vorgeschlagen und ein Hinweis eingeblendet („Brenner + 2 Sieder einschalten“).
- **Umschalten jederzeit** möglich; wird protokolliert. Die Restzeit des laufenden Aufheizens wird sofort mit der neuen Leistung neu geschätzt.
- Ab 100 °C/Kochbeginn eine Empfehlung: „Zum Halten des Kochens reichen ≈ x kW, z. B. Brenner allein. Bei sehr vollem Topf nur einen Sieder.“ Die Rechnung dazu steht in 4.2.

## 4 Rechnungen

### 4.1 Effektive Heizleistung
P_eff = Σ (eingeschaltet) Anzahl · Leistung · Wirkungsgrad · K. K ist der Kalibrierfaktor der Anlage (Standard 1).
- Kalibrierung: Aus jedem gemessenen Aufheizabschnitt mit bekannter Schalterstellung ergibt sich ein Wert für K (Wärmebilanz in 4.2). Laufen Quellen einmal allein, lässt sich ihr Wirkungsgrad einzeln nachstellen (Erweiterung von `Kalibrierung`/`DlgKalibrierung`).
- Ohne erfasste Heizquellen gilt wie bisher `Ausruestung.Heizleistung` bzw. die Aufheizrate in K/min.

### 4.2 Aufheizen mit Wärmeverlusten
Bisher gilt: t = V · 4,19 · ΔT / P (ohne Verluste). Neu wird schrittweise gerechnet:
C · dT/dt = P_eff − Verlust(T). Dabei kommt `Verlust(T)` **aus dem vorhandenen Whirlpool-Modell** (S11: Verdunstung, Konvektion, Strahlung; offen/Deckel).
- Damit wird sichtbar, warum ein Brenner kurz vor 100 °C langsam wird: Beim offenen Topf (45 L, Ø 45 cm) liegen die Verluste nahe 100 °C bei ≈ 2 kW. Ein Gasbrenner mit z. B. 3 kW effektiv hat dann nur noch ≈ 1 kW Überschuss.
- **Kochen halten:** Für die geplante Verdampfung braucht es P ≥ Verdampfung [L/h] · 2257 kJ/kg / 3600 + Verlust(100 °C), z. B. 4 L/h ⇒ 2,5 kW + ≈ 1 kW.
- **Weniger Leistung als geplant** (1 statt 2 Sieder): Anzeige „Verdampfung ≈ y L/h statt x“ mit Folge für Ausschlagmenge und Stammwürze, als **Schätzung am Brautag** (wie Abschnitt 8 der Spezifikation). Die Rezeptrechnung bleibt unverändert.
- Für den Maischplan bleibt 1 K/min das Ziel. Die Schätzung der Aufheizzeiten nutzt optional die Leistung; die Wärmekapazität des Malzes geht als Annahme ein (≈ 1,7 kJ/(kg·K)) [U].

### 4.3 Abkühlen in Behältern (allgemein)
Das Whirlpool-Modell wird verallgemeinert (Starttemperatur frei, Material ⇒ Emissionsgrad der Wand: Metall 0,3, Kunststoff/Emaille/Glas 0,9; Deckel ja/nein). Damit gerechnet werden:
- **Läuterwürze im Zwischenbehälter:** Füllung über die Läuterdauer, Abkühlung bis zum Zurückfüllen ⇒ Starttemperatur für „Aufheizen zum Kochen“. Bisher war das fest 75 °C. Modellrechnung: 22,5 L in Kunststoff von 76 °C ⇒ nach 60 min 60 °C offen bzw. 66 °C mit Deckel.
- **Whirlpoolruhe im Topf:** Temperatur am Ende der Ruhe (vorhanden) plus **Prüfung gegen `MaxTemperatur`** der Behälter, in die ausgeschlagen wird. Wenn nötig: „Noch ≈ z min offen stehen lassen“ (Modell: 45 L, Ø 45 cm, offen: 30 min ⇒ 85 °C, 45 min ⇒ 80 °C; mit Deckel nach 60 min noch 92 °C).
- **No-Chill im Gärbehälter:** Abkühlkurve je Behälter (Füllmenge nach Aufteilung, Deckel zu) ⇒ Zeit bis Anstelltemperatur. Modellrechnung: 22,5 L in 28-L-Kunststoffbottich ab 90 °C ⇒ 2 h 67 °C, 8 h 37 °C, 24 h 22 °C (bei 20 °C Umgebung). Kalibrierbar über die Kühl-Zwischenwerte (Faktor wie beim Whirlpool).
- Wasserbad: höherer Wärmeübergang an der Wand (Richtwert, kalibrierbar) [U].

### 4.4 Hitzefestigkeit
Würzetemperatur beim Befüllen (Läuterwürze: Nachgusstemperatur − ≈ 3 K, Ausschlagen: Whirlpool-Endtemperatur) > `MaxTemperatur` ⇒ Warnung auf der Startseite und beim Schritt. Vorschlag: Ruhe verlängern oder anderen Behälter wählen. Materialgrenzen sind Richtwerte; maßgeblich ist die Herstellerangabe [U].

## 5 Ablauf je Verfahren (S18c) – umgesetzt 05.12.

Verfahren 1 (Ein-Topf mit Läutereinsatz, Anwender):
- Hauptguss und Maischen im Topf mit Läutereinsatz
- Läuterruhe; Läutern über den Hahn in Behälter 1…N
- **neu: Umbau** „Läutereinsatz und Treber entnehmen, Topf ausspülen“
- **neu: Zurückfüllen** „Würze aus Behälter 1…N in den Topf“
- Nebenaufgabe „Behälter ausspülen“ nur für die Behälter, die zur Gärung wieder gebraucht werden
- Kochen ohne Einsatz, Whirlpool, Ausschlagen in die Gärbehälter
- bei No-Chill: Schritt „Abkühlen lassen“ mit Zieltemperatur, Fortsetzen am Folgetag

Weitere Verfahren:
- Verfahren 0 bleibt wie bisher.
- BIAB: „Beutel ziehen und abtropfen lassen“ statt Läutern.
- All-in-One: „Malzrohr ziehen“.
- Drei-Gefäß: Nachguss aus dem eigenen Kessel.

Reinigung: Eine Aufgabe je verwendetem Gerät, sobald es frei ist (Einstellung „Reinigung einplanen“), statt der festen Aufgaben 3/7/8/9. Ohne Kühler entfällt „Kühler anschließen“.

## 6 Stufen
- **S18a** Datenmodell 2014, Dialog Ausrüstung, Import/Export, Export 2009, Template-DB, Tests (Migration, Rundlauf, Export 2009).
- **S18b** Startseite(n) im Braumodus mit Anlagenauswahl, Übersicht, Geräte-Zuordnung (`SudGeraete`), Behälterzahl, Checkliste.
- **S18c** Ablauf je Verfahren, Heizquellen-Schalter + Rechnung 4.1/4.2, Abkühlmodell 4.3, Hitzefestigkeit 4.4, Kalibrierung (9), DMS-Schätzung mit Ampel und Eingabe „Bottich offen bis °C“ (8). Spezifikation `braumeister-spezifikation.md` je Stufe fortschreiben. – *umgesetzt 05.12.*; Abweichungen: Faktor K ist ein Kalibrier-Parameter der Anlage (nur im Verlauf `AusruestungHistorie`, Parameter 6, keine neue Spalte), nicht je einzelner Heizquelle; Wind/Außenbedingungen nicht berücksichtigt; „Bottich offen bis“ als Messwert Schritt Kühlen, Größe 11.

## 7 Erklärung: Was isomerisiert bei Whirlpool + Sieb noch? (nicht umsetzen)
- Bitterwirkung entsteht, wenn Alphasäuren bei Hitze in Iso-Alphasäuren umgelagert werden. Unter ≈ 80 °C passiert praktisch nichts mehr (Annahme des Programms). Bei 90 °C liegt die Rate bei ≈ 75 % von 100 °C, bei 80 °C bei ≈ 55 %.
- **Whirlpoolruhe:** Der Hopfen ist noch im Topf, die Würze ist 100 → ~85 °C heiß. Diese Nachisomerisierung **ist bereits im Rezept-Modell aus S11 enthalten**: Whirlpool-Modus mit Abkühlkurve, offen/Deckel, Kalibrierfaktor.
- **Nach dem Ausschlagen durch das Sieb:** Die Hopfenteile bleiben zurück. Weiter umgelagert werden kann nur die Alphasäure, die **bereits gelöst** in der Würze schwimmt und noch nicht isomerisiert ist. Alphasäuren lösen sich in Würze schlecht. Ein großer Teil bleibt an Hopfenteilen und Heißtrub, und gelöst sind vor allem Anteile später Gaben. Wie groß der gelöste Rest ist, ist in der Literatur nicht sauber belegt [U].
- **Größenordnung bei No-Chill:** Ein Kunststoffbottich mit Deckel bleibt ab 90 °C nur ≈ 50 min über 80 °C. Das entspricht ≈ 25–30 „wirksamen Kochminuten“, aber **nur für den kleinen gelösten Rest**. Geschätzt sind das wenige IBU (≈ 1–5, stark rezeptabhängig, ungeprüft) und deutlich weniger als ohne Sieb.
- Vorschlag (später, optional): nur als Hinweis/Schätzung am Brautag anzeigen, Rezept-IBU unverändert. Erst mit Messungen oder Verkostung eine Rezeptrechnung erwägen.
- Wichtiger bei No-Chill: **DMS** bildet sich über ≈ 80 °C im geschlossenen Behälter weiter und kann nicht ausdampfen (Pilsner Malz, kurze Kochzeit), Hinweis einplanen. **Hygiene:** Heiß füllen (> 80 °C) und Luft herausdrücken. Hopfenaroma geht teilweise verloren.

## 8 DMS (Dimethylsulfid) – Erklärung, Abschätzung, Hinweis (Anwender 05.12.)

### 8.1 Fachlich
- Helles Malz (v. a. Pilsner, schwach abgedarrt) enthält S-Methylmethionin (SMM, „DMS-Vorläufer“). Über ≈ 80 °C zerfällt es zu DMS. Bei 100 °C beträgt die Halbwertszeit ≈ 38 min [S], bei 90 °C ≈ 3-mal, bei 80 °C ≈ 10-mal so lang (Arrhenius mit E_a ≈ 124 kJ/mol, aus diesen Verhältnissen abgeleitet [U]).
- DMS siedet bei 37 °C. **Sprudelndes, offenes Kochen** treibt es laufend aus (Annahme Halbwertszeit gelöstes DMS ≈ 5 min [U]). Im offenen Topf ohne Kochen geht es nur langsam (Annahme ≈ 60 min [U]), im geschlossenen Behälter gar nicht.
- Geschmack: gekochter Mais, Gemüse, Kohl. Wahrnehmungsschwelle ≈ 30–60 µg/L [S]. Die Gärung treibt mit dem CO₂ einen Teil aus (≈ 30–60 % [U], warm/obergärig mehr).
- Nicht umgesetztes SMM bleibt geschmacklos im Bier.

### 8.2 Abschätzung (Modell für den Braumodus/Startseite)
- DMS-Potential der Würze [µg/L] = Σ Malz (kg · SMM-Gehalt mg/kg) · 1000 · 0,8 (Übergang in die Würze [U]) / Pfannevollwürze [L].
- SMM-Richtwerte je Malztyp [S/U]: Pilsner/Lager 4 (2–8), Pale Ale 1,5, Wiener 1,5, Weizen hell 3, Münchner/Karamell/Röst ≈ 0,5.
  - Neue optionale Spalte `Malz.SMM` (mg/kg) oder Ableitung aus der Malzfarbe (≤ 4 EBC ⇒ Pilsner-Wert, ≥ 15 EBC ⇒ 0,5). Vorschlag: Ableitung aus der Farbe, keine neue Spalte.
- Zeitschritte (gleiche Abkühlmodelle wie 4.3):
  - Kochen: Bildung k(100) · SMM, Austreiben mit Halbwertszeit 5 min. Bei zu wenig Leistung (nicht sprudelnd) langsamer.
  - Whirlpool: Temperaturkurve, langsames Austreiben (offen) bzw. keins (Deckel).
  - Kühlen: mit Kühler in ≈ 10 min unter 60 °C; ohne Kühler die Bottich-Kurve (Deckel zu, oder offen bis eingestellter Temperatur, siehe 8.3).
- Beispiel (Rechnung 05.12.): 100 % Pilsner Malz mit 4 mg/kg, 12 °P (0,18 kg/L) ⇒ Potential ≈ 580 µg/L, Topf 48 L, Bottich 24 L, 20 °C. **DMS in der Würze vor der Gärung** [µg/L]:

| Kochzeit | Whirlpool | ohne Kühler (Deckel zu) | mit Kühler |
|---|---|---|---|
| 60 min | 0 min | 96 | 36 |
| 60 min | 15 min | 84 | 56 |
| 60 min | 30 min | 71 | 57 |
| 75 min | 15 min | 64 | 43 |
| **90 min** | 0 min | **55** | 21 |
| **90 min** | 15 min | **48** | 32 |
| **90 min** | 30 min | **41** | 33 |

  Nach der Gärung (−30 bis −60 %) heißt das:
  - 60 min + No-Chill ≈ 35–65 µg/L ⇒ **wahrscheinlich wahrnehmbar**
  - 90 min + No-Chill ≈ 20–35 µg/L ⇒ **an der Schwelle, meist unauffällig**
  - mit Kühler ≈ 10–25 µg/L ⇒ unkritisch

  Bei hellen Bieren mit Anteil Spezialmalz sinkt das entsprechend. Alle Werte sind Größenordnungen [U] und gelten nur als Hinweis.
- Anzeige: Startseite (Übersicht) und Schritt „Kochen“: „DMS-Schätzung ≈ x µg/L im Bier (Schwelle ≈ 30–60)“ mit Ampel: < 25 grün, 25–45 gelb, > 45 rot. Wenn gelb/rot, Vorschläge mit neu gerechnetem Wert: „90 min statt 60 min kochen ⇒ ≈ y“, „sprudelnd kochen (Leistung prüfen)“, „Bottich bis 80 °C offen lassen ⇒ ≈ z (Infektionsrisiko!)“.
- Kochzeit am Brautag: Verlängert der Brauer das Kochen, verschieben sich die Hopfengaben (Zeitpunkte relativ zum Kochende) und die Verdampfung steigt. Wird angezeigt (Menge/Stammwürze als Schätzung am Brautag); die Rezeptrechnung bleibt unverändert.

### 8.3 Entscheidung Bottich offen/zu (Anwender 05.12.)
- **Standard: Deckel sofort zu** – Infektionsgefahr wiegt schwerer als DMS.
- Offen-Lassen wird nur als **Option** zur DMS-Senkung angeboten. Die Abschätzung zeigt die Wirkung beider Wege (länger kochen / offen lassen). Die Entscheidung trifft der Brauer.
- **Eingabe je Sud** (Startseite oder Schritt „Ausschlagen“): „Bottich: zu | offen bis [°C]“ (Vorgabe zu, Feld Standard 80 °C). Gespeichert wird das im Protokoll (Schritt Kühlen, Größe „Deckel ab °C“, leer = sofort zu). Die Abkühl- und DMS-Rechnung nutzt das abschnittsweise.
- Modell offen/zu (25 L, ab 90 °C, Altwerte mit Ø 33 cm): offen kühlt etwa doppelt so schnell (1 h 68 statt 77 °C).

## 9 Kalibrierung der Heizquellen (Erweiterung von S14b)
- Vorhanden (S14b): **effektive Heizleistung** der Anlage aus „Temperatur vor dem Aufheizen“ + „Aufheizdauer bis zum Kochen“ (`DlgKalibrierung`, Historie). Bei „Meine Brauanlage“ ist sie noch leer (kein auswertbares Messwertpaar).
- Neu: Wirkungsgrad je Heizquelle statt eines Anlagenwerts. Ausgewertet werden die Aufheizabschnitte mit bekannter Schalterstellung (Protokoll):
  - **Hauptguss aufheizen** (nur Wasser, meist nur Brenner) ⇒ sauberster Wert für den Brenner (keine Malz-Wärmekapazität).
  - Maisch-Aufheizen (Brenner, Malz als Annahme 1,7 kJ/(kg·K)) ⇒ zusätzlicher Brennerwert, schwächer gewichtet.
  - Aufheizen zum Kochen (Brenner + Sieder) ⇒ Sieder mit η ≈ 95 % gelten als bekannt, der Rest geht auf den Brenner; zugleich Plausibilitätsprüfung.
  - Mit Verlustmodell (4.2) statt „ohne Verluste“, sonst wirkt der Brenner nahe 100 °C schlechter, als er ist.
- Wind/Wetter: Der Gasbrenner (7 kW nominal) streut stark. Je Brautag optional „Bedingungen: windstill / leicht windig / windig“ und Außentemperatur (Sud.Aussentemperatur gibt es seit S11). Die Kalibrierung zeigt Median und Spanne je Bedingung. Die Zeitschätzung nutzt den Wert der gewählten Bedingung, sonst den Median. Live-Korrektur: Laufen die gemessenen Temperaturen hinter dem Soll her, rechnet der Braumodus die Restzeit aus der beobachteten Rate (wie bei der Rastkontrolle).


## 10 Anlagendaten des Anwenders (Testdatenbank)
- „Meine Brauanlage“: Topf Ø 46 cm, Höhe 46 cm, max. Füllhöhe 43 cm (≈ 76 L brutto, ≈ 71 L nutzbar), Edelstahl, mit Läuterhexe. Heizleistung noch nicht kalibriert.
- Heizquellen: Gasbrenner 1 × 7 kW nominal (η Startwert 40 %, zu kalibrieren); Tauchsieder 2 × 1,5 kW (η 95 %).
- Gärbottiche: 4 × „Brau- und Gäreimer mit Skala 30 L“ (braumarkt.com Nr. 20826): **PP, bis 100 °C** (Herstellertext), Deckel vorhanden. Die Maße vom Anwender (H 410, Ø 390 mm) gelten mit Griff/Gärventil ⇒ **Annahme (Anwender 05.12.): Zylinder, etwa so hoch wie breit, Ø 34 cm × 34 cm, Nennvolumen 30 L**. Nutzbar laut Anwender ≈ 28 L, mit Hochkräusen weniger ⇒ über die einstellbaren Füllgrade abgebildet (Umfüllen 90 % ≈ 27 L, Gärung 80 % ≈ 24 L).
  - Für spätere konische Behälter trotzdem `DurchmesserOben`/`DurchmesserUnten` vorsehen (unten leer = Zylinder).
- Hitzefestigkeit PP 100 °C ⇒ Ausschlagen ohne Whirlpoolruhe ist unkritisch. Die Warnung greift nur bei HDPE-Behältern.

## 11 Plausibilitätsprüfung (Anwender 05.12., mit S18b) – umgesetzt in S18b
Bereiche und Prüfstellen: siehe `braumeister-spezifikation.md` 7.2 (Tabelle) und `Plausibilitaet` im Core.
- Eingaben bekommen Wertebereiche gegen Tippfehler: Umgebungs-/Außentemperatur −30 … 45 °C, Würze-/Kesseltemperatur 0 … 100 °C, dazu sinnvolle Grenzen für Mengen, Stammwürze, Zeiten, Leistungen und Behältermaße.
- Außerhalb des Bereichs: Meldung mit Rückfrage „Ist der Wert wirklich richtig?“ (übernehmen oder korrigieren), kein hartes Sperren.
