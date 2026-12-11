# Braumeister – Spezifikation interaktiver Braumodus

Fachliche und funktionale Spezifikation für einen **eigenständigen Brautag-Begleiter** (Zielplattform: Android-App „Braumeister“). Die Datei ist in sich abgeschlossen. Sie beschreibt Wissen, Formeln, Datenmodell, Ablauflogik und Bedienkonzept, aber keine Programmstruktur.

- Stand: 2026-12-11, Version 0.11 (nach der Referenzumsetzung des Braumodus, der Startseite mit Geräten und Wärmemodellen sowie dem Schritt „Brauanlage und Einstellungen“; ab 0.9 Teil B mit Gärung und Abfüllen; 0.9.1 Präzisierungen für die Android-Umsetzung der Formeln; 0.10 Hefe-Auswahl am Brautag, Anstellen an einem späteren Tag, geschätzte Endvergärung beim Abfüllen; 0.11 Abkühlen bei fallender Rasttemperatur, unbestätigte Erinnerungen im Endschritt). Wird nach jeder Umsetzungsstufe ergänzt (Abschnitt 13).
- Referenz: Die Inhalte stammen aus dem Desktop-Programm *kleiner-brauhelfer-2* (Fork) und werden dort als „Braumodus“ umgesetzt. Die App soll **ganz eigenständig** arbeiten, also mit eigener Rezepteingabe und eigener Rechnung, ohne Datenaustausch mit dem Desktop.
- Kennzeichnung der Herkunft: **[C]** entspricht dem Referenzprogramm · **[Q]** in Quelle geprüft · **[S]** nur Sekundärquelle · **[A]** eigene Ableitung · **[U]** ungeklärte Annahme/Richtwert.
- Einheiten: Volumen in L (bei 20 °C, wenn nicht anders gesagt), Masse in kg (Malz) bzw. g (Hopfen), Temperatur in °C, Extrakt in °P (Masseprozent), Zeit in min, Leistung in kW.

---

## Inhalt
1. Zweck und Umfang
2. Begriffe
3. Datenmodell Rezept und Anlage
4. Rezeptberechnung (für den Brautag nötige Formeln)
5. Brauplan-Erzeugung (Schrittkatalog, Nebenaufgaben, Einplanung)
6. Ablaufmodell (Schritt-Arten, Zustände, Timer, Ereignisse, Fortsetzen)
7. Protokoll-Datenmodell
8. Schätzungen am Brautag
9. Auswertung und Kalibrierung
10. Bedienkonzept (mobil)
11. Prüfszenarien und Beispiel-Brautag
12. Offene fachliche Punkte
13. Änderungsverlauf

Teil B – Nach dem Brautag

14. Gärung und Messung
15. Abfüllen und Karbonisierung

---

## 1 Zweck und Umfang
Der Braumeister begleitet einen Hobbybrauer vom Rezept bis zur angestellten Würze:

```
Rezept + Anlage ──► Brauplan (Schrittliste mit Sollwerten, Wartefenstern, Nebenaufgaben)
                      │
                      ▼
            geführter Ablauf am Brautag ──► Protokoll (Messwerte mit Zeitstempel)
                                               │
                                               ▼
                                 Auswertung (Ausbeute, Verdampfung …) ──► Kalibrierung der Anlage
```

Ziele:
- Auf den ersten Blick sieht man, *was jetzt zu tun ist* und *welche Sollwerte gelten*.
- Timer laufen automatisch. Messungen werden zum richtigen Zeitpunkt abgefragt. Vorbereitungen werden in die Wartezeiten gelegt.
- Alle Zeiten und Messwerte werden ohne Zusatzaufwand protokolliert und verbessern die nächsten Planungen (Kalibrierung).
- Ein Absturz, Neustart oder gesperrtes Gerät verliert nichts. Laufende Timer laufen nach Uhrzeit weiter.

Teil B (Abschnitte 14, 15) ergänzt die Zeit nach dem Brautag: Gärung mit Messung des Restextrakts und Abfüllen mit Karbonisierung.

Nicht im Umfang (nur Ausblick): Wasseraufbereitung/pH, Rohstofflager, Gerätesteuerung.

## 2 Begriffe
| Begriff | Bedeutung |
|---|---|
| Schüttung | Gesamtmasse Malz [kg] |
| Hauptguss (HG) | Wasser zum Einmaischen [L] |
| Nachguss (NG) | Wasser zum Auswaschen des Trebers beim Läutern [L], üblich 76–78 °C |
| Einmaischen | Malz in das vorgeheizte Hauptgusswasser einrühren |
| Rast | Halten einer Temperatur für eine Dauer (Enzymwirkung) |
| Aufheizen (Infusion durch Heizen) | Maische direkt auf die nächste Rasttemperatur erhitzen |
| Zubrühen | Heißes Wasser zugeben, um die Maische auf die nächste Rasttemperatur zu bringen |
| Zuschütten | Malz (ggf. mit Wasser) später zugeben, z. B. Farbmalz |
| Dekoktion | Teil der Maische entnehmen, getrennt rasten/kochen, zurückgeben (Temperatur steigt) |
| Abmaischen | Maische auf ca. 76–78 °C bringen und in den Läuterbottich umfüllen |
| Läuterruhe | Wartezeit, in der sich der Treber als Filterschicht setzt (Standard 30 min, Praxis 10–30 min) |
| Trübwürze | Erste, trübe Würze; wird zurückgegeben, bis die Würze klar läuft |
| Vorderwürze | Würze, die vor dem ersten Nachguss abläuft |
| Pfannevollwürze | Würze in der Sudpfanne zu Kochbeginn |
| Ausschlagwürze | Würze am Kochende nach dem Hopfenseihen |
| Anstellwürze | Würze im Gärbehälter, der die Hefe zugegeben wird |
| Whirlpool / Nachisomerisierung | Nach Kochende kreisende Strömung zum Trubabsetzen; Hopfen isomerisiert bei > 80 °C weiter |
| Hopfenseihen | Hopfen/Trub abtrennen |
| Speise | Zurückgehaltene Würze für die Nachgärung |
| °P / °Brix | Extrakt in Masseprozent; Refraktometer misst °Brix (≈ °P · 1,03) |
| Sudhausausbeute (SHA) | Extrakt in der Ausschlagwürze bezogen auf die Schüttung [%] |
| Effektive Ausbeute | Extrakt in der Anstellwürze bezogen auf die Schüttung [%]; **Planungsgröße der Schüttungsrechnung** |
| HGF | High-Gravity-Faktor: Würze stärker einbrauen und beim Anstellen verdünnen [%] |

## 3 Datenmodell Rezept und Anlage
Minimal nötige Daten. Standardwerte entsprechen dem Referenzprogramm [C].

### 3.1 Anlage (Brauausrüstung)
| Feld | Einheit | Standard | Bedeutung |
|---|---|---|---|
| Name | – | – | |
| effektive Ausbeute | % | 60 | Planungswert der Schüttungsrechnung (kalibrierbar) |
| Verdampfungsrate | L/h | 2 | Kochverlust (kalibrierbar) |
| Treberaufnahme | L/kg | 0,96 | im Treber gebundenes Wasser (kalibrierbar) |
| Korrektur Wasser | L | 0 | Zusatzwasser/Totraum Läuterbottich, erhöht den Nachguss |
| Korrektur Menge | L | 0 | Verluste nach Kochende (Trub, Hopfen); erhöht die Soll-Anstellmenge |
| Sudpfanne Durchmesser / Höhe | cm | 0 | für Füllhöhe und Whirlpool-Abkühlung |
| Heizleistung | kW | 0 (unbekannt) | effektive Heizleistung beim Aufheizen zum Kochen (kalibrierbar) |
| Abkühlfaktor Whirlpool | – | 1 | skaliert den Wärmeverlust im Abkühlmodell (kalibrierbar) |
| Maischgefäß/Sudpfanne Volumen | L | – | Warnung bei Überfüllung |
| Verfahren | – | Maischtopf + Läuterbottich | weitere: Ein-Topf mit Läutereinsatz (Läuterwürze in Zwischenbehälter, danach zurück in den Topf), Drei-Gefäß, BIAB, All-in-One |
| Kühlart | – | Tauchkühler | weitere: Gegenstrom/Platte, Wasserbad, ohne Kühler (Abkühlen im Gärbehälter) |
| Füllgrad Gärung / Umfüllen | % | 80 / 90 | nutzbarer Anteil des Behältervolumens (Kräusen bzw. Umfüllen) |
| Kurzbeschreibung | – | – | Text für die Startseite des Braumodus |

**Geräte (Stückliste) je Anlage:** Bezeichnung, Art (Topf, Läutereinsatz, Läuterbottich, Gärbottich/Behälter, Tauchkühler, Durchlaufkühler, Gasbrenner, Kochplatte/Induktion, Tauchsieder, Messgerät, All-in-One, Maischebeutel), Anzahl; Behälter: Nennvolumen [L], Innendurchmesser oben/unten und Höhe [cm] (Kegelstumpf V = π·h/3·(R² + R·r + r²); unten leer = Zylinder), Material (Edelstahl, HDPE, PP, Aluminium, Emaille, Glas), hitzefest bis [°C] (Vorschlag HDPE 80, PP 100, sonst unkritisch); Heizquellen: Nennleistung je Gerät [kW], Wirkungsgrad [%] (Vorschlag Gas 40, Platte/Induktion 75, Tauchsieder 95, All-in-One 90); Standard-Einsatz als Menge von Brauschritten (Hauptguss, Maischen, Läutern, Zwischenbehälter, Kochen, Whirlpool, Kühlen, Gärung, Nachguss; Vorschlag je Art); Reinigungszeit [min] und „desinfizieren“. Am Brautag wird je Gerät der tatsächliche Einsatz (Brauschritte, Anzahl) beim Sud gespeichert.

### 3.2 Sud/Rezept
| Feld | Einheit | Beispiel | Bemerkung |
|---|---|---|---|
| Menge (Anstellmenge) | L | 20 | Ziel im Gärbehälter (ohne Korrektur Menge) |
| Stammwürze SW | °P | 12 | Ziel Anstellwürze |
| Bittere IBU | IBU | 30 | |
| Kochdauer | min | 70 | |
| Nachisomerisierungszeit / Whirlpoolzeit | min | 20 | Zeit vom Kochende bis zum Ablassen |
| Faktor Hauptguss | L/kg | 4,0 (hell) … 3,0 (dunkel) | |
| HGF | % | 0 | |
| Hefestarter Menge / SW | L / °P | 0 | |
| Außentemperatur | °C | 18 | für Abkühlmodell |
| Whirlpool mit Deckel | ja/nein | nein | |

### 3.3 Malzschüttung
Je Malz: Name, Anteil [%] (Summe 100), Farbe [EBC], daraus Menge [kg] = Anteil · Schüttung. Optional Zuordnung zu einer Zuschütten-Zeile des Maischplans (späte Zugabe, z. B. Farbmalz).

### 3.4 Maischplan
Geordnete Liste von Zeilen. Jede Zeile hat einen **Typ** und je nach Typ die folgenden Felder (Standardwerte beim Anlegen [C]):

| Typ | Felder | Standard beim Anlegen |
|---|---|---|
| Einmaischen | Anteil Wasser % (vom HG), Anteil Malz % (der Schüttung), Temp. Malz, Rasttemperatur, Rastdauer; berechnet: Wassertemperatur | Wasser 100 %, Malz 100 %, Malz 21 °C, Dauer 5 min |
| Aufheizen | Rasttemperatur, Rastdauer | Dauer 15 min |
| Zubrühen | Anteil Wasser %, Rasttemperatur, Rastdauer; berechnet: Wassertemperatur | Wasser 33,33 %, Dauer 15 min |
| Zuschütten | Anteil Wasser %, Anteil Malz %, Temp. Malz, Rasttemperatur, Rastdauer, Malze (Namen); berechnet: Wassertemperatur bzw. Malztemperatur | Wasser 20 %, Malz 20 %, Malz 21 °C, Dauer 15 min |
| Dekoktion | Anteil Maische %, Temp./Dauer Teilmaische-Kochen (Extra1), Temp./Dauer Teilmaische-Zwischenrast (Extra2), Rasttemperatur nach Rückgabe, Rastdauer | Kochen 95 °C 15 min, Zwischenrast aus, Anteil 50 %, Dauer 15 min |

- Die Summe der Wasseranteile aller Zeilen ergibt den Hauptguss. Die Summe der Malzanteile ergibt die Schüttung.
- Menge Wasser der Zeile = Anteil · HG; Menge Malz = Anteil · Schüttung; Menge Teilmaische = Anteil · (0,75 · Malz bis hier + Wasser bis hier) [C] (Malzverdrängung 0,75 L/kg [U]).
- Reihenfolge bei der Dekoktion: zuerst die Zwischenrast der Teilmaische (Extra2, falls Dauer > 0), dann Kochen der Teilmaische (Extra1), dann Rückgabe [C].

### 3.5 Hopfengaben
Je Gabe: Name, α-Säure [%], Pellets ja/nein, Menge [g], **Zeit** [min], **Zeitpunkt**.
Zeitpunkt-Semantik [C]:
- Zeitpunkt *Vorderwürze*: wird beim Läutern in die Sudpfanne gegeben; Kochzeit = gesamte Kochdauer.
- Zeit > 0: Gabe kocht noch *Zeit* min, also Zugabe **Kochdauer − Zeit** min nach Kochbeginn.
- Zeit ≤ 0: Gabe nach Kochende (Ausschlagen/Whirlpool), Zugabe **−Zeit** min nach Kochende.

### 3.6 Weitere Zutaten
Name, Menge, Einheit, Zeitpunkt (*Maischen*, *Kochen*, *Gärung*), Zugabedauer [min] (bei Kochen wie Hopfen-Zeit), Extraktausbeute [%] (Zucker, Honig, Früchte), Bemerkung. Zutaten der Gärung (z. B. Kalthopfen) sind nicht Teil des Brautags.

### 3.7 Hefe
Name, Typ (trocken/flüssig), Menge (Päckchen/g/mL), Zugabe nach [Tage] (0 = beim Anstellen), Vergärungsgrad [%].
- **Anstell-Hefen:** die Hefegaben mit dem kleinsten „Zugabe nach“. Spätere Hefegaben sind Nachgaben während der Gärung.
- **Anstelltag** = „Zugabe nach“ der Anstell-Hefen (0 = am Brautag). Bei > 0 wird an einem späteren Tag angestellt (5.9).
- **Art** (Trockenhefe/Flüssighefe) wird nicht gespeichert, sondern aus dem Typ der (ersten) Anstell-Hefe abgeleitet; Typ unbekannt zählt als Flüssighefe. Trockenhefe ⇒ kein Hefestarter (Startermenge 0) und Rehydrieren statt Temperieren (5.5, k = 10).
- **Hefe wählen** (am Brautag und in den Braudaten): Auswahl aus den Rohstoffen, gefiltert nach Art (Typ der Art oder unbekannt). Ersetzt den Namen der ersten Anstell-Hefe (Anzahl bleibt) bzw. legt eine Anstell-Hefe mit der empfohlenen Anzahl an (⌈Anstellmenge / Würzemenge je Packung⌉, mindestens 1). Danach Frage nach dem Vergärungsgrad der neuen Hefe (eigener Kalibrierwert vor Herstellerangabe).

### 3.8 Einstellungen des Braumodus
| Einstellung | Standard | Bemerkung |
|---|---|---|
| Aufheizrate Maische/Wasser | 1,0 K/min [U] | wenn keine Heizleistung bekannt |
| Richtzeit Handgriff (Mess-/Hinweisschritte) | 5 min | nur für die Zeitplanung |
| Leitungswasser (Planungsannahme) | 12 °C | Aufheizzeiten, solange keine Wassertemperatur gemessen ist |
| Würze vor dem Aufheizen (Planungsannahme) | 75 °C | Aufheizzeit zum Kochen, solange nicht gemessen |
| Richtzeit Läutern | 60 min | bis zur Kalibrierung aus Protokollen |
| Richtzeit Kühlen | 30 min | dito |
| Läuterruhe | 30 min | Anwendervorgabe; mindestens so lang wie die Kontaktzeit einer Farbmalz-Zugabe |
| Farbmalz in der Läuterruhe | ja | späte Malzzugabe ohne Wasser als letzte Maischplan-Zeile wird in der Läuterruhe aufgestreut (5.3) |
| Nachgusstemperatur | 78 °C | Soll |
| Anstelltemperatur | 20 °C | Soll Kühlen |
| Temperaturkontrolle in Rasten | alle 15 min, erste nach 5 min | 0 = aus |
| Temperaturtoleranz | ±1 K | |
| Puffer je Wartefenster | 5 min | |
| Vorwarnzeit Erinnerungen | 1 min | |
| Nachguss separat beheizt | ja | sonst Warmwasser-Hinweis |
| Rehydrierzeit Trockenhefe | 30 min | |
| Automatisch speichern | ja | nach jeder Quittung |

## 4 Rezeptberechnung
Nur die Rechnungen, die für Sollwerte am Brautag nötig sind.

### 4.1 Dichte und Extrakt
- ρ(P) [kg/L] = 1 + P / (258,6 − 227,1 · P / 258,2) [C]. Beispiel: ρ(12) = 1,04838 [Q].
- Umkehrung SG → °P: P = −616,868 + 1111,14·SG − 630,272·SG² + 135,997·SG³ [C].
- Extraktmasse [kg] = V · ρ(P) · P / 100.
- °Brix ↔ °P (unvergorene Würze): Brix = P · f, f = 1,03 (einstellbar, Refraktometer-Kalibrierfaktor) [C]. 12 °P ≙ 12,36 °Brix; 12,4 °Brix ≙ 12,04 °P.
- Spindel-Temperaturkorrektur: Die Spindel ist auf 20 °C kalibriert. Gemessen wird bei T. Die Korrektur erfolgt über eine Dichtetabelle von Zuckerlösungen in Abhängigkeit von °P und T [C]; Tabelle und Interpolation stehen in 14.3, Prüfwert G7 in 14.6. Empfehlung: Probe auf 20 °C abkühlen, sonst Tabellenkorrektur anwenden.
- Refraktometer *nach* Gärbeginn (Alkohol verfälscht): Terrill-Formel (SG = 1 − 0,0044993·SW + 0,0117741·B + 0,000275806·SW² − 0,00127169·B² − 0,00000727999·SW³ + 0,0000632929·B³, B = Brix/f) [C, Quelle Terrill S]. Am Brautag nicht nötig.

### 4.2 Wasser: Dichte, Volumen heiß ↔ kalt, Füllhöhe
- ρ_Wasser(T) [kg/L] = (999,83952 + 16,952577·T − 0,0079905127·T² − 0,000046241757·T³ + 0,00000010584601·T⁴ − 0,00000000028103006·T⁵) / (1 + 0,016887236·T) / 1000 [C].
- V(T2) = V(T1) · ρ(T1) / ρ(T2). Umrechnung 100 → 20 °C: Faktor 0,9601 [A]. Beispiel: 24,5 L kochend ≙ 23,52 L bei 20 °C.
- Zylindrischer Topf, Durchmesser d [cm]: Füllhöhe h [cm] = V [L] · 1000 / (π · (d/2)²). Messung „von oben“ (Abstand Oberkante zur Oberfläche a): V = π·(d/2)²·(H − a)/1000 [C]. Beispiel d = 36 cm: 23,5 L ≙ 23,1 cm (kalt) bzw. 24,0 cm (kochend).

### 4.3 Volumenkette (Sollmengen) [C]
```
V_Anstellen,Soll  = Menge + Korrektur Menge
V_HGF             = (V_Anstellen,Soll − V_Hefestarter) · HGF / (100 + HGF)
V_Kochende,Soll   = V_Anstellen,Soll − V_HGF − V_Hefestarter
V_Verdampfung     = Verdampfungsrate · Kochdauer / 60
V_Kochbeginn,Soll = V_Kochende,Soll + V_Verdampfung
```
Stammwürze-Kette:
```
SW_Anstellen,Soll = SW − Extraktanteil Gärungs-Zutaten
SW_Kochende,Soll  = (SW_Anstellen·V_Anstellen − SW_Starter·V_Starter)/(V_Anstellen − V_Starter) · (1 + HGF/100)
SW_Kochbeginn,Soll= (SW_Kochende,Soll − Extraktanteil Koch-Zutaten) · V_Kochende / V_Kochbeginn
```
Beispiel (20 L, 12 °P, 70 min, 3 L/h, ohne Korrekturen/HGF): V_Verdampfung = 3,50 L; V_Kochbeginn = 23,50 L; SW_Kochbeginn = 10,21 °P.

### 4.4 Schüttung
- Schüttung S [kg] = SW_Malz · ρ(SW_gesamt) · V_Anstellen,Soll / A [C], mit A = effektive Ausbeute [%] und SW in °P (Prozentzahl). SW_Malz ist der Anteil der Stammwürze, der aus Malz kommt (SW minus Zutatenanteile).
- Beispiel: 12 · 1,04838 · 20 / 65 = **3,871 kg**.
- Umkehrung (Malzmengen fest → SW): Fixpunkt SW_{n+1} = S · A / (ρ(SW_n + z) · V), Start SW_0 = S·A/V, Konvergenz in < 5 Schritten [C][A].

### 4.5 Wasser (Haupt- und Nachguss) [C]
- HG = S · Faktor_HG. Faktor-Richtwerte [U]: hell 4,0, dunkel 3,0–3,5, Weizen 2,5–2,8; Empfehlung aus der Farbe: 4,0 − 0,02 · EBC (EBC < 50), sonst 3,0.
- NG = V_Kochbeginn,Soll − HG + S · Treberaufnahme + Korrektur Wasser (nicht negativ).
- Gesamtwasser = HG + NG + V_HGF.
- Alternative „Nachguss fest über Faktor“: NG = S · Faktor_NG. Die erwartete Kochbeginn-Menge folgt dann aus HG + NG − S·Treberaufnahme − Korrektur Wasser.
- Beispiel: HG = 3,871 · 4 = 15,48 L; NG = 23,50 − 15,48 + 3,871 · 0,96 = **11,73 L**.

### 4.6 Mischungstemperaturen (Maischplan) [C]
Wärmekapazitäten: c_Wasser = 4,2 kJ/(kg·K), c_Malz = 1,7 kJ/(kg·K) [C]. Wassermasse = V · ρ_Wasser(20).
- Mischtemperatur: Tm = (m1·c1·T1 + m2·c2·T2) / (m1·c1 + m2·c2).
- Benötigte Temperatur der Zugabe: T2 = Tm + (m1·c1)/(m2·c2) · (Tm − T1).
- Benötigte Menge der Zugabe: m2 = (m1·c1)/c2 · (Tm − T1)/(T2 − Tm).
- **Einmaischen:** Wassertemperatur = T2 mit m1 = Malz, c1 = c_Malz, T1 = Malztemperatur, m2 = Wasser, Tm = Einmaischtemperatur. Bei vorhandener Maische wird zuerst die Zugabe (Malz+Wasser) gemischt, dann gegen die Maische gerechnet. Beispiel: 3,871 kg Malz 20 °C, 15,48 L Wasser, Ziel 57 °C ⇒ Wasser **60,8 °C**.
- **Zubrühen:** m1 = Maische bisher (Malz + Wasser, Mischwärmekapazität), T1 = vorige Rasttemperatur. Beispiel: Maische oben (57 °C) mit 5 L auf 63 °C ⇒ Zubrühwasser 83,5 °C.
- **Zuschütten ohne Wasser:** Malztemperatur bzw. Rasttemperatur aus Tm-Formel.
- **Dekoktion:** Anteil Teilmaische = (T_Rast − T_vorher) / (T_Teilmaische − T_vorher), mit gleicher Wärmekapazität beider Teile. Beispiel: 63 → 72 °C mit kochender Teilmaische (95 °C): Anteil 28,1 % ⇒ 5,2 L von 18,4 L Maische.
- Maischevolumen [L] = 0,75 · Malz [kg] + Wasser [L] (Malzverdrängung [U]).

### 4.7 Bittere (IBU) [C], Quellenlage [S]
- Tinseth: U(t, P) = 1,65 · 0,000125^(0,004·P) · (1 − e^(−0,04·t)) / 4,15. P = mittlere Stammwürze während des Kochens.
- Zuschläge [C, Herkunft U]: × 1,1 für Pellets; × 1,1, wenn die Gabe später als 15 min nach Kochbeginn erfolgt (Kochdauer − t > 15).
- Nachisomerisierung (einfaches Modell): t_eff = t + 0,549 · t_Nachiso. Gabe x min nach Kochende: t_eff = 0,549 · t_Nachiso − x (nicht negativ). 0,549 = Isomerisierungsrate r(80 °C) [C/U].
- IBU-Beitrag = 10 · U · α[%] · m[g] / V_Anstellen [L].
- Beispiel (20 L, 12 °P konstant, 30 g, 12 % α, Pellets, Kochdauer 60, t_Nachiso 20): t = 60 ⇒ U = 26,75 % ⇒ 48,1 IBU; t = 30 ⇒ 45,3 IBU; t = 10 ⇒ 31,9 IBU.
- Umkehrung: Menge einer Gabe für einen IBU-Anteil = IBU · 10 · V / (α · U · 100).

### 4.8 Whirlpool-Abkühlmodell (optional) [C], Konstanten [U]
Zweck: realistische Nachisomerisierung und Soll-Endtemperatur vor dem Kühlen.
- Isomerisierungsrate r(T) = 0,046 · e^(0,031·T) für T ≥ 80 °C, sonst 0. Wirksame Zeit = ∫ r(T(t)) dt.
- Wärmebilanz mit Zeitschritt 6 s, Startwert T = 100 °C. Zylinder Ø d, Füllhöhe aus Volumen, Wärmekapazität V · 4190 J/K. Verluste je Schritt:
  - Oberfläche offen: (h_konv + 0,95 · h_str) · ΔT + 89 · max(0, p_s(T) − 0,5 · p_s(T_a)) [W/m², p in kPa]
  - Oberfläche mit Deckel: (h_konv + 0,3 · h_str) · ΔT
  - Wand und Boden: (h_konv + 0,3 · h_str) · ΔT · (π·d·h + Fläche)
  - mit h_konv = 1,31 · ΔT^(1/3), h_str = σ·(T_K⁴ − T_aK⁴)/ΔT, σ = 5,670e−8, Dampfdruck Antoine p_s = 0,133322 · 10^(8,07131 − 1730,63/(233,426 + T)) kPa
  - Temperaturänderung: ΔT_Schritt = −Faktor · Verlust · 6 s / Wärmekapazität
- Beispiel [C]: 20 L, Ø 36 cm, 20 °C, offen: 92,2 °C nach 10 min, 80,9 °C nach 30 min (mit Deckel 94,3 °C).
- Kalibrierung: Der Faktor wird per Bisektion so gesetzt, dass die gemessene Endtemperatur getroffen wird.

### 4.8a Wärmemodelle für Aufheizen, Abkühlen und Kochen [C], Konstanten [U]
Gemeinsamer Wärmeverlust eines Gefäßes (wie 4.8): Gefäß = (Volumen V, Durchmesser d, Deckel ja/nein, Emissionsgrad ε der Wand). Edelstahl/Aluminium ε = 0,3, alle anderen Materialien (HDPE, PP, Emaille, Glas, Holz) ε = 0,9. Wand und Boden mit ε statt fest 0,3; Deckel ebenfalls mit ε.
- **Durchmesser:** Topf aus der Anlage (Sudpfanne Ø); fehlt er, aus dem Volumen mit Höhe = Durchmesser bei 80 % Füllung: d = ∛(4 · 1,25 · V / π). Behälter aus dem Mittel von oben/unten; fehlt er, aus dem Nennvolumen mit H = D.
- **Aufheizen mit Verlust:** Zeitschritt 6 s, T += (P − Verlust(T)) · Δt / C mit C = V · 4190 J/K (+ Zusatz, z. B. Malz 1,7 kJ/(kg·K) beim Maischen). Topf offen, Ziel 99,5 °C zum Kochen. Wird P ≤ Verlust oder sind 600 min erreicht: „nicht erreichbar“ ⇒ Hinweis „Heizquellen reichen nicht, weitere einschalten oder Topf abdecken“.
- **Effektive Leistung:** P = K · Σ (eingeschaltete Anzahl · Nennleistung · Wirkungsgrad). Wirkungsgrad ohne Angabe: Standard je Art wie in 3.1 (Gasbrenner 40 %, Kochplatte/Induktion 75 %, Tauchsieder 95 %, All-in-One 90 %). K = Kalibrierfaktor der Anlage (9.2, Standard 1). Mit einer kalibrierten **Gesamt-Heizleistung** der Anlage (9.1) gilt weiter die einfache Formel aus 8 ohne Verlustterm.
- **Kochleistung:** P_Kochen = Verdampfung [L/h] · 2257 / 3600 + Verlust(100 °C, offen, ohne Verdunstungsterm) [kW]. Umkehrung: Verdampfung bei Leistung P = (P − Verlust) · 3600 / 2257.
- **Abkühlen:** wie 4.8, Zeitschritt 6 s; Abkühldauer bis T_Ziel per Interpolation im Schritt, „nicht erreichbar“ bei T_Ziel ≤ T_außen oder nach 72 h. Ohne Kühler wird als Ziel max(Anstelltemperatur, T_außen + 2 K) verwendet und kaufmännisch auf volle 10 min gerundet (…5 aufwärts); liegt das Ziel über der Anstelltemperatur, Hinweis „an diesem Tag nicht ganz auf Anstelltemperatur, kühler stellen“.
- **Läuterwürze im Zwischenbehälter (Ein-Topf):** Start = Nachgusstemperatur − 3 K, Behälter mit Deckel, Wartezeit = halbe Läuterdauer + 5 · Handgriff ⇒ Starttemperatur für das Aufheizen zum Kochen.
- **Hitzefestigkeit:** liegt die Ausschlagtemperatur über „hitzefest bis“ des Behälters, Dauer bis dahin im offenen Topf (Whirlpool-Faktor) als Vorschlag „noch ≈ z min offen im Topf stehen lassen“.
- Prüfwerte [C], T_außen 20 °C:
  - Kunststoff-Eimer (ε 0,9) Ø 34 cm, 22,5 L ab 76 °C, 60 min: offen 58,9 °C, mit Deckel 66,0 °C.
  - Derselbe Eimer mit Deckel ab 90 °C: 66,7 °C nach 2 h, 36,9 °C nach 8 h, 22,1 °C nach 24 h.
  - Topf (ε 0,3) Ø 45 cm, 45 L ab 100 °C offen: 85,3 °C nach 30 min, 80,0 °C nach 45 min; mit Deckel 91,6 °C nach 60 min. Die Umkehrung (Abkühldauer bis 80,0 °C) ergibt 45 min.
  - Hauptguss 32 L im Topf (ε 0,3) Ø 45 cm, offen, 20 → 60 °C, 3 kW: ohne Verluste 29,9 min, mit Verlusten 31,9 min. (Mit dem aus dem Volumen geschätzten Ø 37,1 cm wären es 31,4 min.)
  - Pfannevollwürze 51 L, Topf (ε 0,3) Ø 46 cm, offen, 75 → 99 °C: 3 kW ⇒ 55,5 min, 5,65 kW ⇒ 20,2 min. (Bis 99,5 °C wie im Ablauf: 57,3 bzw. 20,7 min.)
  - Kochen halten bei 4 L/h Verdampfung, derselbe Topf (51 L, Ø 46 cm): 3,09 kW. Die Umkehrung ergibt wieder 4 L/h; bei 0,1 kW keine Verdampfung.
  - Aufheizen mit 0,3 kW (derselbe Topf, 75 → 99 °C): „nicht erreichbar“.

### 4.8b DMS-Schätzung [A], Konstanten [U]
DMS (Dimethylsulfid) entsteht aus dem Vorläufer SMM des Malzes, wenn die Würze heiß ist, und wird beim offenen Kochen ausgetrieben. Die Schätzung gibt die **Größenordnung** an, nicht einen Messwert.
- **SMM-Potential** [µg/L als DMS] = Σ Malz kg · SMM(Farbe) [mg/kg] · 1000 · 0,8 / Pfannevollwürze [L]. SMM(Farbe): ≤ 4 EBC ⇒ 4, 7 EBC ⇒ 1,5, ≥ 15 EBC ⇒ 0,5 mg/kg, linear dazwischen. 80 % Übergang in die Würze.
- **Umsatz SMM → DMS:** Halbwertszeit 38 min bei 100 °C, Arrhenius mit E_a = 124 kJ/mol, unter 70 °C kein Umsatz.
- **Austreiben** (Halbwertszeit des freien DMS): sprudelnd kochend 5 min, offen ohne Kochen 60 min, Deckel zu: keines. Zeitschritt 0,1 min.
- **Ablauf:** Kochdauer bei 100 °C (sprudelnd) → Whirlpoolruhe im Topf (Abkühlmodell, offen bzw. mit Deckel) → mit Kühler: linear in der Kühlzeit (Standard 10 min) auf 60 °C, offen → ohne Kühler: 3 K Umfüllverlust, dann im Gärbehälter (größter eingeplanter, Füllung nach Aufteilung) bis 70 °C, **offen bis „Deckel ab“-Temperatur**, danach geschlossen.
- **Bier:** 40–70 % des Würzewerts (die Gärung treibt 30–60 % aus). **Ampel** nach dem Mittel: < 25 µg/L grün, 25–45 gelb, > 45 rot (Wahrnehmung ab ≈ 30–60 µg/L).
- **Vorschläge bei gelb/rot** mit neu gerechnetem Wert: länger kochen (90 min, bzw. Kochdauer + 15 min; Hopfengaben bleiben relativ zum Kochende); ohne Kühler „Behälter bis 80 °C offen lassen (Infektionsrisiko!)“; „sprudelnd kochen, Topf nicht abdecken“.
- **Bottich offen bis °C** (nur ohne Kühler): Standard „sofort zu“; Eingabe auf der Startseite (60–99 °C), gespeichert im Protokoll (Schritt 14, Größe 11), im Schritt „Abkühlen lassen“ mit Anweisung „offen lassen (abgedeckt mit Tuch), bis die Würze x °C hat, dann Deckel schließen“.
- Prüfwerte [C]: Potential 580 µg/L, Topf 48 L Ø 46 cm offen, Behälter 24 L Ø 34 cm Kunststoff mit Deckel, T_außen 20 °C (Würze in µg/L; in Klammern der Richtwert des Konzepts, Toleranz ±20 %):

  | Kochen | Whirlpool | Kühlung | Würze | Bier |
  |---|---|---|---|---|
  | 60 min | – | ohne Kühler | 101,9 (96) | 40,8–71,3 |
  | 60 min | – | Kühler | 32,9 (36) | 13,1–23,0 |
  | 90 min | – | ohne Kühler | 59,0 (55) | 23,6–41,3 |
  | 90 min | – | Kühler | 19,0 (21) | 7,6–13,3 |
  | 90 min | 15 min | ohne Kühler | 47,7 (48) | 19,1–33,4 |
  | 90 min | 30 min | ohne Kühler | 39,9 (41) | 15,9–27,9 |
  | 75 min | 15 min | ohne Kühler | 62,7 (64) | 25,1–43,9 |

### 4.9 Verdünnen auf Ziel-Stammwürze [C]
Wasser [L] = V_Ist · (SW_Ist − SW_Soll) / (SW_Soll − SW_Wasser), SW_Wasser = 0. Nur wenn SW_Ist > SW_Soll. Beispiel: 21 L mit 12,8 °P auf 12,0 °P ⇒ **1,4 L** Wasser.

### 4.10 Hopfen-Stückelung mit Resthopfen [A]
Zweck: Hopfen ist oft auf mehrere Chargen mit unterschiedlichem Alpha verteilt (Resthopfen). Je Gabe trägt man die vorhandenen Chargen ein (Menge m_i, Alpha α_i) und das Alpha α_R der Charge, aus der aufgefüllt wird. Berechnet wird die Menge m_R aus dieser Charge. Voreinstellung: Rezeptmengen; α_R = Alpha laut Lager, sonst laut Rezept.

Grundlage: Bei gleicher Kochzeit (gleiche Ausnutzung) ist der IBU-Anteil einer Gabe proportional zur Alpha-Menge A = m · α (g·%). Pellet-Zuschläge werden für alle Chargen einer Gabe als gleich angenommen.

- **Modus je Gabe** (umschaltbar):
  - „Gleiche Bitterkeit (Dreisatz über Alpha)“ – Standard für Bittergaben (Vorderwürze oder Kochzeit ≥ 30 min).
  - „Gleiche Menge (Aroma)“ – Standard für späte Gaben.
  - „Gleiches Aroma (Dreisatz über Öl)“ – wenn der Gesamtölgehalt bekannt ist.
- **Gleiches Aroma (Öl):** Zusätzliche Eingaben sind das Gesamtöl der Rezept-Charge o_Rezept, das Öl je Charge o_i und das der Charge zum Auffüllen o_R (ml/100 g, oft auf Packung oder Datenblatt). Ein unbekanntes o_i bzw. o_R gilt als gleich o_Rezept.
  - m_R = max(0, (m_Rezept·o_Rezept − Σ m_i·o_i)/o_R).
  - Ohne o_Rezept wird wie „Gleiche Menge“ gerechnet.
  - Die IBU werden wie bei „Gleiche Menge“ aus dem Alpha berechnet und gehen in den Ausgleich ein.
- **Hintergrund:** Das Aroma kommt aus den Hopfenölen; Alpha und Öl schwanken je Sorte, Erntejahr und Anbau weitgehend unabhängig. Ausnahme ist die Alterung: Alter Hopfen verliert Alpha und Öle, die Öle eher schneller. Riecht ein alter Rest schwach, ist der Dreisatz die bessere Wahl. Diese Erläuterung zeigt die App als Hinweis-Box beim Darüberfahren (ⓘ).
- **Gleiche Menge:** Das Aroma hängt an Hopfenmenge und Ölgehalt, nicht am Alpha. Deshalb m_R = max(0, m_Rezept − Σ m_i). IBU_Ist = IBU_Rezept · (Σ m_i·α_i + m_R·α_R) / (m_Rezept·α_Rezept).
- **Gleiche Bitterkeit (Dreisatz):** A_Ziel = m_Rezept·α_Rezept · IBU_Ziel/IBU_Rezept; m_R = max(0, (A_Ziel − Σ m_i·α_i)/α_R). Ohne Ausgleich ist IBU_Ziel = IBU_Rezept. Ohne Resthopfen ist das der klassische Dreisatz: m = m_Rezept · α_Rezept/α_R.
- **Ausgleich** (Standard an): Die Summe der IBU-Abweichungen aller Gaben mit gleicher Menge (ΔIBU) wird den Bittergaben im Dreisatz-Modus anteilig nach ihrem IBU-Anteil abgezogen: IBU_Ziel = IBU_Rezept − ΔIBU · IBU_Rezept/Σ IBU_Rezept. Gibt es keine solche Bittergabe nach Zeitpunkt, tragen alle Gaben im Dreisatz-Modus den Ausgleich. So bleibt die Gesamtbittere wie im Rezept.
- **Beispiel zum Ausgleich:** Aromahopfen 40 g mit 2 % statt 4 %. Bei gleicher Menge sinkt dessen Bitterkeit um ca. 2 IBU, das Aroma bleibt. Die Bittergabe wird um diese 2 IBU größer.
  Wählt man für die Aromagabe stattdessen den Dreisatz, wären es 80 g, also doppelte Ölmenge und deutlich mehr Aroma. Das ist sinnvoll, wenn der Hopfen gealtert ist und Alpha und Öle gleichermaßen verloren hat; dann ist das Umschalten pro Gabe der richtige Weg.
- Liefern die vorhandenen Chargen allein schon mehr als das Ziel (Dreisatz: Alpha-Menge; gleiche Menge: Menge), ist m_R = 0 und die App weist darauf hin („weniger davon nehmen“).
- Anzeige: je Gabe „→ x g abwiegen (gesamt y g) · IBU Ist (Rezept)“; unten „Bitterkeit der Hopfengaben: Rezept … → mit Stückelung …“. Das ist die Summe der IBU-Anteile der Gaben, dieselbe Rechnung wie je Gabe; sie kann vom Bittere-Sollwert des Rezepts abweichen. Die Stückelung erscheint auch bei den Erinnerungen der Gaben („[2,0 g à 3,9 % + 4,6 g à 5,1 %]“) und beim Abhaken als Bemerkung im Protokoll.
- Bedienung: „+ weitere Charge (Resthopfen)“ fügt eine Zeile hinzu, ✕ entfernt sie. Sind alle entfernt, sieht die Gabe wieder aus wie am Anfang.

Prüfwerte (P-S1..3):
| Fall | Eingabe | Ergebnis |
|---|---|---|
| S1 Dreisatz ohne Ausgleich | Rezept 30 g · 5 % = 20 IBU; Charge 20 g · 3,9 %; Auffüllen 8 % | m_R = (150 − 78)/8 = **9,0 g**, 20 IBU |
| S2 gleiche Menge | Rezept 40 g · 4 % = 4 IBU; Charge 10 g · 2 %; Auffüllen 6 % | m_R = **30 g**; IBU = 4 · (20 + 180)/160 = **5,0** (+1,0) |
| S3 S1+S2 mit Ausgleich | Bitter-Ziel 20 − 1 = 19 IBU ⇒ A_Ziel = 142,5 | m_R = (142,5 − 78)/8 = **8,06 g**; Gesamtabweichung 0 |
| S4 gleiches Aroma (Öl) | Rezept 40 g · 4 % (4 IBU), Öl 1,5; Charge 10 g · 4 %, Öl 1,0; Auffüllen 4 %, Öl 1,0 | m_R = (60 − 10)/1,0 = **50 g**; IBU = 4 · 240/160 = **6,0** |
| S5 wie S4 ohne Öl der Rezept-Charge | – | wie gleiche Menge: **30 g** |

## 5 Brauplan-Erzeugung
Der Brauplan wird beim Start des Braumodus **aus Rezept, Anlage und Einstellungen erzeugt** und bei Rezeptänderungen neu erzeugt. Bereits protokollierte Werte bleiben dabei erhalten (siehe 6.6).

### 5.1 Schritt-Arten
| Kürzel | Art | Verhalten |
|---|---|---|
| M | Messung | Eingabe eines oder mehrerer Messwerte, dann „Weiter“ |
| H | Handlung/Hinweis | Anweisung lesen, ausführen, quittieren |
| A | Aufheizen | Stoppuhr mit Soll-Aufheizzeit; endet mit „Temperatur erreicht“ und Messwert |
| C | Countdown | Rast/Wartezeit mit Solldauer; nach Ablauf Alarm, dann quittieren |
| S | Stoppuhr | Tätigkeit ohne feste Dauer (Läutern, Kühlen); mit Richtzeit für die Planung |

Jeder Schritt hat: Phase, Titel, Anweisung, Sollwerte (Temperatur ± Toleranz, Dauer, Menge mit Füllhöhe, Extrakt), Eingaben (Größe, Einheit, Soll, Pflicht ja/nein), Solldauer bzw. Richtzeit, Flag „Wartefenster“, Protokoll-Codes.

### 5.2 Schrittkatalog
Schritte entfallen, wenn das Rezept sie nicht enthält. Die Codes beziehen sich auf Abschnitt 7.

| Nr | Phase | Schritt | Art | Anweisung / Soll | Protokoll | Fenster |
|---|---|---|---|---|---|---|
| 0 | Start | Brauanlage und Einstellungen | H | Kennwerte der gewählten Anlage auf einen Blick: Anlage, Verfahren/Kühlung, Sudhausausbeute, Verdampfung, Korrekturen Wasser/Menge, Heizleistung (oder „nicht kalibriert“), Faktor K, Aufheizrate, Leitungswassertemperatur, Läuterruhe, Nachguss-/Anstelltemperatur, Toleranzen. Anlage hier wählbar (Wechsel rechnet das Rezept und den Ablauf neu) und bearbeitbar. Quittieren ⇒ einmalig Startseite 5.7 | 16/Beginn (Quittung) | |
| 1 | Start | Außentemperatur | M | – | 1/T | |
| 2 | Hauptguss | Wasser abmessen und Temperatur messen | M | HG L, Füllhöhe cm. Mit der Eingabe der Wassertemperatur erscheinen sofort Soll-Aufheizzeit und „Einmaischen ≈ hh:mm“. **Tipp:** Warmes Trinkwasser aus der Warmwasserbereitung (Boiler, Durchlauferhitzer, Heizungs-Warmwasser) verkürzt das Aufheizen deutlich, z. B. 15,5 L auf 60,8 °C: ab 12 °C ≈ 49 min, ab 45 °C ≈ 16 min (1 K/min). Nie Wasser aus dem Heizkreislauf verwenden; Leitung vorher kurz laufen lassen. | 3/V, 3/T | |
| 3 | Hauptguss | Aufheizen auf Einmaischtemperatur | A | Ziel = Wassertemperatur der Einmaisch-Zeile | 3/BeginnAufheizen, 3/DauerAufheizen | ja |
| 4 | Maischen | Maischplan-Zeilen, siehe 5.3 | | | 100+n/… | |
| 5 | Maischen | Jodprobe (nach der letzten Verzuckerungsrast, abschaltbar) | H | Farbskala: dunkelviolett/schwarz = viel Stärke; orange/braunrot = kaum; gelb/hellorange = jodnormal. „Nicht jodnormal“ ⇒ Rast verlängern (+10 min, Countdown) | – | |
| 6 | Läutern | Abmaischen/Umfüllen | H | Maische in den Läuterbottich | 15/Beginn | |
| 7 | Läutern | Läuterruhe | C | Einstellung (30 min); entfällt, wenn sie als Maischplan-Zeile existiert. Mit Farbmalz-Zugabe (5.3): Titel „Läuterruhe mit <Malze>“, Dauer = max(Einstellung, Kontaktzeit), Erinnerung „aufstreuen, nicht einrühren“ nach (Dauer − Kontaktzeit) | 15/Dauer, 100+n/Beginn und Dauer der Farbmalz-Zeile | ja |
| 8 | Läutern | Vorderwürzehopfen | H | nur wenn vorhanden: Gaben „Vorderwürze“ in die Sudpfanne | Quittung | |
| 9 | Läutern | Trübwürze zurückgeben, Vorderwürze messen | M | so lange zurückgeben, bis die Würze klar läuft; Messung optional | 5/V, 5/E | |
| 10 | Läutern | Läutern mit Nachguss | S | Soll NG L (Füllhöhe), **Nachgusstemperatur 78 °C**. Messwerte: Menge, Temperatur (beim Start abgefragt). „Treber nicht trockenlaufen lassen.“ **Ohne zweites Heizgefäß:** warmes Trinkwasser aus der Warmwasserbereitung (Heizung/Boiler) direkt als Nachguss nutzen. Es erreicht meist nur 55–65 °C, also unter 78 °C. Dann eher langsam läutern; die Abweichung steht im Protokoll. | 11/Beginn, 11/Dauer, 4/V, 4/T | |
| 11 | Kochen | Pfannevollwürze messen | M | Soll V_Kochbeginn (20 °C und heiß, Füllhöhe), SW_Kochbeginn | 6/V, 6/E | |
| 12 | Kochen | Aufheizen zum Kochen | A | zuerst Temperatur messen, Start mit der Quittung; Ziel „kocht sprudelnd“; Sollzeit nach Heizleistung bzw. Rate | 6/T, 12/BeginnAufheizen, 12/DauerAufheizen | ja |
| 13 | Kochen | Kochen | C | Kochdauer; Ereignisse: Hopfen-/Zutatengaben, „Kühler einhängen“ | 12/Beginn, 12/Dauer | ja |
| 14 | Kochen | Kochende messen | M | Würzemenge vor dem Hopfenseihen (Soll V_Kochende), SW_Kochende | 7/V, 8/E | |
| 15 | Whirlpool | Whirlpool/Absetzen | C | Whirlpoolzeit; Ereignisse: Ausschlaggaben; Soll-Endtemperatur (Abkühlmodell) | 13/Beginn, 13/Dauer, 13/T | ja |
| 16 | Kühlen | Ausschlagen und Kühlen | S | Ziel Anstelltemperatur; Temperatur alle 5 min abgefragt | 14/Beginn, 14/Dauer, 14/T, 8/V | ja |
| 17 | Anstellen | Verdünnen | H | nur wenn SW_Ist > SW_Soll: Wassermenge (4.9); Speise zurückhalten (falls geplant). Knopf „Hefe später zugeben…“ (5.9) | – | |
| 18 | Anstellen | Anstellwürze messen | M | Soll V_Anstellen, SW_Anstellen | 9/V, 9/E | |
| 19 | Anstellen | Hefe zugeben | H | Anstell-Hefen (3.7) mit Anzahl. Knöpfe „Andere Hefe…“ (3.7; Ablauf wird neu erzeugt, der Schritt bleibt aktiv) und „Hefe später zugeben…“ | 9/Beginn (Quittung = Anstellzeitpunkt) | |
| 20 | Abschluss | Zusammenfassung | H | Soll/Ist, Ausbeuten, Verdampfung, Gesamtzeit; „Sud gebraut“. Bei späterem Anstellen zusätzlich „Hefe am <Datum> zugeben: Jetzt anstellen“ | – | |

Die Schritte 17–19 entfallen, wenn der Anstelltag > 0 ist und noch kein Anstellzeitpunkt (9/Beginn) vorliegt (5.9).

### 5.3 Maischplan-Zeilen (n = Zeilenindex ab 0, Code 100+n)
| Typ | Teilschritte |
|---|---|
| Einmaischen | H „Malz einrühren: m kg (T_Malz °C) in V L Wasser (T_Wasser °C)“ → **M/C** „Temperatur erreicht?“ (Messwert 100+n/T, Soll Rasttemperatur) → C Rast |
| Aufheizen | A auf Rasttemperatur (Start = Quittung der vorigen Rast) → „Temperatur erreicht“ (100+n/T) → C Rast. **Liegt die Rasttemperatur mehr als 0,5 °C unter der vorigen** (z. B. Abmaischen 76 °C → Läuterruhe 50 °C), heißt der Schritt „Abkühlen auf x °C“: nicht heizen, unter Rühren abkühlen lassen, keine Aufheizzeit als Sollwert, Heizquellen aus (ab 0.11) |
| Zubrühen | H „V L Wasser mit T °C zubrühen“ (das Wasser wurde als Nebenaufgabe vorgeheizt) → Temperatur (100+n/T) → C Rast |
| Zuschütten | H „m kg Malz (Namen) mit V L Wasser (T °C) zuschütten“ → Temperatur → C Rast |
| Dekoktion | H „V L Teilmaische ziehen“ → [Zwischenrast: A auf T_Extra2 + C Dauer_Extra2] → A auf T_Extra1 + C Dauer_Extra1 (Kochen der Teilmaische) → H „Teilmaische zurückgeben, umrühren“ → Temperatur (100+n/T) → C Rast |

Rasten (C) sind Wartefenster, ebenso das Aufheizen (A). Die Einmaischrast ist meist zu kurz für Nebenaufgaben; die Kapazitätsrechnung erledigt das automatisch.

**Farbmalz zur Läuterruhe:** Ist die *letzte* Maischplan-Zeile ein Zuschütten mit zugeordneten Malzen und ohne Wasser (z. B. Röst-/Farbmalz zur Farbkorrektur), wird sie nicht als Rast geführt. Rühren und Temperaturkontrolle wären dort falsch, weil die Zugabe in der Ruhe passiert. Stattdessen:
- Die Malze werden in der Läuterruhe gleichmäßig auf die Maische gestreut und **nicht eingerührt**.
- Kontaktzeit = Rastdauer dieser Zeile laut Rezept. Die Farbausbeute rechnet mit dieser Zeit (4.x des Referenzprogramms: f(t) = 1 − e^(−t/τ), τ = 10 min [U]).
- Läuterruhe = max(Einstellung, Kontaktzeit). Die Zugabe ist eine Erinnerung nach (Läuterruhe − Kontaktzeit) min. Ist die Kontaktzeit länger als die Einstellung, steht die Zugabe am Anfang.
- Quittung = Beginn der Maischplan-Zeile (100+n/Beginn). Beim Ende der Läuterruhe wird die tatsächliche Kontaktzeit als Rastdauer der Zeile protokolliert.
- Abschaltbar (Einstellung „Farbmalz in der Läuterruhe“); dann wird die Zeile wie jedes Zuschütten geführt.

### 5.4 Gaben-Ereignisse
| Gabe | Bezug | Zeitpunkt |
|---|---|---|
| Hopfen, Zeitpunkt Vorderwürze | Schritt 8 | als eigener Schritt |
| Hopfen, Zeit > 0 | Kochbeginn (Quittung „Kocht“) | + (Kochdauer − Zeit) |
| Hopfen, Zeit ≤ 0 | Kochende | + (−Zeit) |
| Weitere Zutat, Zeitpunkt Kochen | wie Hopfen mit Zugabedauer | |
| Weitere Zutat, Zeitpunkt Maischen | Einmaischen | im Einmaisch-Schritt aufgelistet |
| Hefe (Zugabe nach 0 Tagen) | Schritt 19 | |

Wird das Kochen früher beendet (protokollierte Kochdauer kürzer als geplant), sind alle noch offenen Kochgaben spätestens zum tatsächlichen Kochende fällig, nicht mehr zur ursprünglich berechneten Uhrzeit.

Fallen mehrere Gaben auf denselben Zeitpunkt, werden sie zu einer Erinnerung zusammengefasst. Gaben mit Zeit = Kochdauer (Kochbeginn) erscheinen direkt bei „Kocht“.

### 5.5 Nebenaufgaben (Vorbereitungen in den Wartezeiten)
Arbeiten, die nicht am Ablauf hängen, laufen **nicht als eigene Schritte**. Sie werden in Wartefenster gelegt. „ab“ ist das früheste Fenster, „bis“ der Schritt, vor dem die Aufgabe erledigt sein muss.

| k | Nebenaufgabe | Dauer | ab | bis | Art |
|---|---|---|---|---|---|
| 1 | Schüttung abwiegen (je Zugabe getrennt: Einmaischen / Zuschütten-Zeile); Eingabe Gesamtmasse | 10 | Aufheizen Hauptguss | Einmaischen bzw. Zuschütten-Zeile | frei |
| 2 | Hopfen und Zutaten abwiegen, je Zeitpunkt beschriften | 10 | Aufheizen Hauptguss | Vorderwürzehopfen, sonst Kochbeginn | frei |
| 3 | Läuterbottich vorbereiten (Senkboden/Läuterhexe, Hahn, Schlauch) | 10 | Einmaischrast | Abmaischen | frei |
| 4 | Nachguss abmessen und auf 78 °C aufheizen | Aufheizzeit | Einmaischrast | Läutern | zeitgebunden: spätester Beginn = geplanter Läuterbeginn − Aufheizzeit. Nur wenn „Nachguss separat beheizt“; sonst Aufgabe „Nachguss-Warmwasser bereitstellen“ (5 min, frei) **erst ab der Läuterruhe** (vorher kühlt das Wasser nur aus) und Warmwasser-Hinweis in Schritt 10 |
| 5 | Wasser zum Zubrühen aufheizen | Aufheizzeit | vorige Rast | Zubrühen-/Zuschütten-Zeile | zeitgebunden |
| 6 | Messgeräte bereitlegen (Spindel/Refraktometer, Messzylinder, Kühlung der Probe) | 5 | Einmaischrast | Vorderwürze | frei |
| 7 | Treber entsorgen, Maisch- und Läutergeräte reinigen | 15 | Kochen | Ausschlagen | frei |
| 8 | Gärbehälter reinigen und desinfizieren | 15 | Kochen | Ausschlagen | frei |
| 9 | Kühler anschließen; Kühlspirale zum Desinfizieren einhängen | 5 | Kochen | Kochende − 10 min | zeitgebunden (Kochende − 10 min) |
| 10 | Hefe vorbereiten: Trockenhefe rehydrieren bzw. Flüssighefe/Starter temperieren (Art aus den Anstell-Hefen) | 30 | Whirlpool | Hefe zugeben | zeitgebunden: Anstellen − Rehydrierzeit; entfällt bei späterem Anstellen (5.9) |

| 11 | Sudpfanne reinigen (nach dem Ausschlagen) | Reinigungsdauer des Topfs (Standard 15) | Kühlen | Ende | frei |
| 12 | Behälter für die Gärung ausspülen und desinfizieren (nur Ein-Topf: sie enthielten die Läuterwürze) | 5 | Würze zurückfüllen | Ausschlagen | frei |

Ab S18c richten sich die Aufgaben nach den eingesetzten Geräten (7.1): k = 7 nennt die Geräte für Maischen und Läutern (ohne Kochtopf, Gärbehälter, Heizquellen, Messgeräte) und summiert deren Reinigungsdauern; k = 8 nennt die Gärbehälter mit Anzahl und liegt beim Verfahren Ein-Topf **vor dem Läutern** (die Behälter nehmen dann die Läuterwürze auf, danach folgt k = 12); k = 3 lautet je Verfahren „Läuterbottich vorbereiten“ / „Läutereinsatz bzw. Senkboden einsetzen“ / „Beutel einhängen“ / „Malzrohr einsetzen“; k = 9 entfällt ohne Kühler.

Alle Aufgaben lassen sich einzeln abschalten, die Dauer ist einstellbar. Eigene Aufgaben sind möglich (Ausblick).

**Abwiegelisten:** Aufgaben mit Material haben einen Knopf „Liste…“, der zeigt, was genau abzuwiegen bzw. bereitzustellen ist, und dort abgehakt werden kann:
- k = 1 Schüttung: Malze mit Menge und Anteil; Malze späterer Zugaben (Zuschütten, Farbmalz) getrennt mit Ziel-Zeile; Gesamtmenge.
- k = 2 Hopfen und Zutaten: Hopfen je Zeitpunkt (Vorderwürze, Kochen x min absteigend, Whirlpool), mit Menge, Alpha und IBU-Anteil; dazu die **Stückelung** (4.10). Weitere Zutaten je Zeitpunkt (Maischen, Kochen; Gärung nur als Hinweis).
- k = 10 Hefe: Hefegaben zum Anstellen (Anzahl, Name, Trocken/Flüssig).

### 5.6 Einplanungs-Algorithmus (deterministisch)
1. **Zeitstrahl:** Jeder Schritt bekommt eine geplante Beginnzeit. Erledigte Schritte haben ihre tatsächliche Zeit, der laufende Schritt seinen Beginn, alle weiteren die Summe der Soll- bzw. Richtzeiten.
2. **Kapazität** jedes Wartefensters = Solldauer − Puffer (nicht negativ).
3. **Zeitgebundene Aufgaben:** Der späteste Beginn wird berechnet. Die Aufgabe wird dem Fenster zugeordnet, in das diese Uhrzeit fällt, und erzeugt zu dieser Uhrzeit eine Erinnerung (mit Vorwarnung). Liegt die Uhrzeit vor dem ersten erlaubten Fenster, erscheint sie im ersten erlaubten Fenster mit dem Hinweis „sofort beginnen“.
4. **Freie Aufgaben** in Katalogreihenfolge (first fit): Die Aufgabe kommt ins früheste Fenster zwischen „ab“ und „bis“, dessen Restkapazität ≥ Dauer ist; die Kapazität sinkt entsprechend.
5. Passt keine: Die Aufgabe kommt ins letzte Fenster vor „bis“ mit dem Hinweis „knapp“. Gibt es gar kein Fenster, wird sie ein eigener H-Schritt direkt vor „bis“. Der Plan wird dadurch länger, das zeigt die Ende-Uhrzeit.
6. **Stabilität:** Die Zuordnung wird beim Start festgelegt und nur neu berechnet, wenn das Rezept geändert oder ein Fenster übersprungen wird. Uhrzeiten werden laufend aus dem Zeitstrahl aktualisiert.
7. **Fälligkeit:** Wird der „bis“-Schritt erreicht und ist eine Aufgabe noch offen, erscheint die Abfrage „Noch offen: … – trotzdem weiter?“.

Beispiel: siehe 11.3.

### 5.7 Startseite „Brautag vorbereiten“
Erscheint einmalig nach der Quittung von Schritt 0 „Brauanlage und Einstellungen“ (auch beim Überspringen von Schritt 0), nicht beim Zurückgehen und nicht beim Fortsetzen. Die Anlage ist hier nicht wählbar (Auswahl in Schritt 0). Drei Reiter:

1. **Übersicht:** Anlage (Anzeige), Kurzbeschreibung, Verfahren, Kühlung, Knopf „Stückliste“. Rezeptkennzahlen: Anstellmenge, Stammwürze, IBU, Farbe, Schüttung, Hauptguss (mit „x L bei y °C einmaischen“), Nachguss (L, °C), Pfannevollwürze, Kochdauer, Hopfengaben (Name, g, Zeitpunkt), Hefe. Zeitplan bei Beginn jetzt: Läutern ab, Kochen ab, Kühlen ab, Ende (ggf. „morgen hh:mm“); ohne Kühler der Hinweis, dass meist am Folgetag angestellt wird. Behälterbedarf (siehe unten).
2. **Geräte je Brauschritt:** Tabelle aller Geräte der Anlage mit „vorhanden“, „einsetzen“ (0 = nicht) und einem Haken je Brauschritt. Vorschlag aus dem Standard-Einsatz; Zwischenbehälter nur beim Verfahren Ein-Topf mit Läutereinsatz. Knöpfe „Vorschlag wiederherstellen“ und „Behälterzahl nach Bedarf“.
3. **Checkliste vor Schritt 1:** aus der Zuordnung erzeugt; Haken werden sofort protokolliert.

**Behälterbedarf** je Rolle (Gärung: Soll-Anstellmenge mit Füllgrad Gärung; Zwischenbehälter: Pfannevollwürze mit Füllgrad Umfüllen):
- nutzbares Volumen je Behälter V_n = Nennvolumen · Füllgrad (Nennvolumen leer ⇒ aus den Maßen)
- Behälter der Rolle nach V_n absteigend: n_i = min(vorhanden_i, ⌈Rest / V_n,i⌉), Rest −= n_i · V_n,i
- bleibt ein Rest, zählen weitere Behälter in der Größe des größten als „benötigt“ (Warnung)
- vorbereitet wird je Gerät das Maximum der Rollen (derselbe Eimer dient erst als Zwischenbehälter, dann zur Gärung)
- Beispiel: 20 L Anstellwürze, 25,6 L Pfannevollwürze, 4 × Eimer 30 L (80 % / 90 %) ⇒ Gärung 1 (≤ 24 L), Zwischenbehälter 1 (≤ 27 L), vorbereiten 1.

**Warnungen:** Anlage ohne Geräte; zu wenig Gär- oder Zwischenbehälter; Hitzefestigkeit (Zwischenbehälter: Läuterwürze ≈ Nachgusstemperatur − 3 K; Gärbehälter ohne Kühler: Temperatur am Ende der Whirlpoolruhe aus dem Abkühlmodell 4.8, ohne Whirlpool 98 °C) gegen „hitzefest bis“; Pfannevollwürze größer als die maximale Füllmenge der Sudpfanne; kein Topf bzw. keine Heizquelle zum Kochen eingeplant.

**Checkliste** (Reihenfolge; in Klammern die Nebenaufgabe k, die damit erledigt ist):
Schüttung abwiegen (1) · Hopfen und weitere Zutaten abwiegen (2) · Brauwasser Hauptguss/Nachguss bereitstellen · je eingesetztem Gerät: Topf „sauber bereitstellen“ bzw. „reinigen (≈ x min) und desinfizieren“, Läutereinsatz „einsetzen/vorbereiten“ (3), Behälter „n × … reinigen und desinfizieren (Läuterwürze, Gärung)“ (8, wenn Gärung), Gasbrenner „aufstellen, anschließen, Gasvorrat prüfen“, Tauchsieder/Platte „bereitlegen, Steckdosen/Absicherung prüfen (x kW gesamt)“, Kühler „Wasseranschluss prüfen“, Messgerät „bereitlegen, ggf. kalibrieren“ (6) · ohne erfasstes Messgerät: „Messgeräte bereitlegen“ (6).
Ein Haken auf einem Punkt mit Nebenaufgabe quittiert diese (Code 400 + k); sie erscheint im Ablauf nicht mehr. Eigene Punkte: Code 500 + n mit dem Text als Bemerkung.

### 5.8 Ablauf je Verfahren und Kühlart
Verfahren der Anlage: 0 Maischbottich + getrennter Läuterbottich (bisheriger Ablauf), 1 Ein Topf mit Läutereinsatz (Läuterhexe/Senkboden), 2 Brau-im-Beutel (BIAB), 3 All-in-One (Malzrohr). Kühlart: 0 Tauchkühler, 1 Durchlaufkühler, 2 Wasserbad, 3 ohne Kühler (No-Chill).

| Abschnitt | 0 Läuterbottich | 1 Ein-Topf | 2 BIAB | 3 All-in-One |
|---|---|---|---|---|
| Abmaischen | Maische umfüllen | „Läutern vorbereiten“ (Einsatz liegt schon) | „Beutel ziehen“ (abtropfen lassen) | „Malzrohr ziehen“ |
| Vorderwürze | Bottich unter dem Hahn | in den ersten Zwischenbehälter | – | – |
| Läutern | in die Sudpfanne | „Läutern in die Behälter“ (Knopf „Läutern beendet“, Soll: Behälter mit Anzahl) | „Nachguss über den Beutel“ | „Nachguss über das Malzrohr“ |
| danach | – | „Umbau“ (Treber raus, Topf ausspülen, 3 · Handgriff) und „Würze zurückfüllen“ (Knopf „Pfanne voll“, 2 · Handgriff) | – | – |
| Aufheizen zum Kochen | ab Läutertemperatur | Start = abgekühlte Läuterwürze (4.8a) | wie 0 | wie 0 |

Kühlen:
- **Tauchkühler** (bisher): „Ausschlagen und Kühlen“.
- **Durchlaufkühler:** Würze über den Kühler in den Gärbehälter, Wasserdurchfluss einstellen.
- **Wasserbad:** Topf ins kalte Wasser stellen, Wasser wechseln/nachfüllen.
- **ohne Kühler:** Schritt „Ausschlagen (ohne Kühler)“ (heiß in den Gärbehälter, Würzetemperatur messen, Hinweis Hitzefestigkeit, Ausschlagmenge), danach „Abkühlen lassen“ (Richtzeit aus 4.8a, Knopf „Abgekühlt“, Braumodus darf geschlossen werden; Anweisung zum offenen Behälter bei „Bottich offen bis“ aus 4.8b).

Kochen: Soll „DMS (Schätzung)“ mit Ampelfarbe und Wertebereich (4.8b), bei gelb/rot der Hinweis „DMS senken: …“ mit den Vorschlägen.

### 5.9 Anstellen an einem späteren Tag
Beispiel: Würze ohne Kühler über Nacht abkühlen lassen und am Folgetag anstellen.
- **Festlegen:** in den Braudaten („Anstellen: am Brautag / später, n Tage nach dem Brautag“) oder am Brautag mit „Hefe später zugeben…“ (Schritte 17 und 19, Abfrage der Tage, Standard 1). Gesetzt wird der Anstelltag aller Anstell-Hefen (3.7); der Ablauf wird neu erzeugt und springt zur Zusammenfassung.
- **Brautag:** Ohne Anstellen-Schritte (17–19) und ohne Nebenaufgabe 10. Die Anstellwürze wird am Anstelltag gemessen, nicht am Brautag. „Sud gebraut“ setzt den Status, legt aber **keine** Gärverlauf-Einträge an; die Anstell-Hefe wird nicht als zugegeben markiert und nicht vom Lager abgezogen.
- **„Jetzt anstellen…“** (Gärverlauf, solange angestellt werden muss): Zeitpunkt (Standard jetzt, nicht vor dem Braudatum), Würzemenge im Gärbehälter und Stammwürze (vorbelegt mit den Braudaten bzw. Sollwerten, Plausibilität 7.2), Hinweis zum Verdünnen auf SW_Soll (4.9), Anzeige der Hefen. Bestätigen schreibt 9/V, 9/E und 9/Beginn = Anstellzeitpunkt, markiert die Anstell-Hefen als zugegeben (Datum = Anstellzeitpunkt) und legt den ersten Eintrag der Schnellgärprobe und der Hauptgärung an (Zeitstempel = Anstellzeitpunkt, Restextrakt = Stammwürze). Danach optional Lagerabzug der Hefe.
- **Gärbeginn** = Anstellzeitpunkt (9/Beginn), sonst Braudatum + Anstelltag. Ab dem Gärbeginn zählen die erste Gärverlauf-Zeile und die Dauer der Hauptgärung (14.5). Das Braudatum bleibt der Brautag (MHD, Reifezeit). Spätere Gaben (Stopfhopfen, Zutaten, Nachgabe-Hefe) bleiben relativ zum Braudatum.
- „Anstellen offen“ heißt: Anstelltag > 0, kein Anstellzeitpunkt und mindestens eine Anstell-Hefe nicht zugegeben.

## 6 Ablaufmodell

### 6.1 Zustände eines Schritts
```
 offen ──(wird aktuell)──► läuft ──(Countdown/Sollzeit abgelaufen)──► überfällig
   │                          │                                           │
   │                          └──────────(Quittung)──────────────────────┴──► erledigt
   └──(Überspringen)──► übersprungen                       (Zurück) erledigt ──► läuft
```
- Es läuft genau **ein** Hauptschritt. Ereignisse (Gaben, Messungen, Nebenaufgaben-Erinnerungen) laufen parallel.
- **Timerstart durch Quittung:** Die Quittung eines Schritts beendet ihn (Dauer = Quittung − Beginn) und **startet sofort den Folgeschritt** (Beginn = Quittungszeit). Es gibt keinen eigenen Startknopf.
  - „Aufheizen starten“ quittiert „Wasser abmessen“.
  - „Temperatur erreicht“ startet die Rast.
  - „Rast beendet“ startet das Aufheizen auf die nächste Rast.
  - „Kocht!“ startet die Kochzeit, die Gaben beziehen sich darauf.
- **Überfällig:** Countdown ist abgelaufen ⇒ Alarm (wiederholt, bis quittiert) und Anzeige „+mm:ss“ rot. Die tatsächliche Dauer wird protokolliert.
- **Zurück:** Der vorige Schritt wird wieder „läuft“. Seine Messwerte bleiben und können überschrieben werden; das Ende wird bei der nächsten Quittung neu gesetzt. Der Beginn des eben verlassenen Schritts wird verworfen.
- **Überspringen:** Es wird nichts protokolliert. Fehlende Werte bleiben fehlend, sie werden nie als 0 gespeichert.
- **Springen** zu einem späteren Schritt ist nur über das Menü mit Abfrage möglich (wirkt wie mehrfaches Überspringen).

### 6.2 Timer-Semantik
- Alle Zeiten werden aus **Zeitstempeln** berechnet (Beginn, jetzt), nie durch Mitzählen von Ticks. Die Anzeige wird jede Sekunde aktualisiert.
- Countdown: Rest = Beginn + Solldauer − jetzt. Stoppuhr: Laufzeit = jetzt − Beginn; Rest zur Sollzeit klein daneben.
- Liegt das Aufheizen 50 % über der Sollzeit, erscheint der Hinweis „Heizleistung prüfen?“.
- Rast verlängern: „+5 min“ erhöht die Solldauer dieses Laufs (Protokoll: Ist-Dauer, Soll unverändert).

### 6.3 Getriggerte Messungen
Messungen, die *während* eines Schritts fällig werden, erscheinen als hervorgehobene **Messkarte** im Hauptbereich (Eingabefeld mit Fokus, Ton, „Später (2 min)“):

| Auslöser | Zeitpunkt | Protokoll |
|---|---|---|
| Temperaturkontrolle Rast | nach dem eingestellten Abstand (Standard 15 min), höchstens 5 min nach Rastbeginn; dann im eingestellten Abstand, letzte 2 min vor Rastende | Zwischenwert (Schritt der Rast) |
| Aufheiz-Prognose | bei 80 % der Soll-Aufheizzeit | Zwischenwert; Prognose der Restzeit aus der tatsächlichen Rate |
| Nachguss-Temperatur | beim Start von „Läutern“ | 4/T |
| Kühlen | alle 5 min | Zwischenwert |

- **Jederzeit messen:** In jedem Schritt mit Temperaturverlauf (Rast, Aufheizen, Teilmaische, Kühlen) gibt es einen Knopf „Temperatur eintragen“. Er öffnet dieselbe Messkarte ohne Alarm; die nächste Kontrolle zählt ab dieser Messung.
- **Nächste Kontrolle sichtbar:** Unter dem Timer steht „Nächste Temperaturkontrolle hh:mm (in mm:ss)“.
- Eine Änderung des Kontrollabstands in den Einstellungen gilt **sofort** für die laufende Rast (nächste Kontrolle = letzte Messung + neuer Abstand). Vorher galt sie erst ab dem nächsten Schritt (Fehler aus dem Anwendertest).
- Abweichung > Toleranz in einer Rast: zu kalt ⇒ „nachheizen (kurz, unter Rühren)“; zu warm ⇒ „Deckel ab, rühren, ggf. etwas kaltes Wasser“.
- Aufheiz-Prognose: Rate_Ist = (T_jetzt − T_Start)/Laufzeit. Restzeit = (T_Ziel − T_jetzt)/Rate_Ist. Die erwartete Uhrzeit wird angepasst.
- Messwerte, die einen Schritt abschließen (z. B. „Temperatur erreicht“), gehören zum Hauptknopf. Ist das Feld leer, fragt die App: „ohne Messwert weiter?“.
- Eingabefelder zeigen den Sollwert grau vorbelegt. Gespeichert wird **nur ein bestätigter oder geänderter Wert**, nie unbemerkt der Sollwert.

### 6.4 Ereignisse (Erinnerungen)
Ereignis = (Uhrzeit oder Offset zu einem Bezugsschritt, Text, Mengen, Quittungs-Code). Restzeiten werden in Minuten angezeigt („in 27 min“, „fällig seit 10 min“), nicht als mm:ss, damit man sie nicht mit einer Uhrzeit verwechselt. Ablauf: Vorwarnung (Standard 1 min vorher, dezent) → fällig (Alarm wie Countdown-Ende) → „Erledigt“ (Zeitstempel ins Protokoll). Offene Ereignisse bleiben oben in der Liste „Als Nächstes“ rot stehen. **Im Endschritt** (Brautag abgeschlossen) werden noch offene Ereignisse nicht mehr alarmiert, sondern grau als „nicht bestätigt: …“ mit Knopf „Erledigt“ gelistet (z. B. nach einem Sprung ans Ende); so bleiben sie nachtragbar, ohne Daueralarm (ab 0.11).

### 6.5 Alarm
Ton/Vibration wiederholt sich (z. B. alle 10 s), bis quittiert wird. Dazu Anzeige im Vollbild bzw. Benachrichtigung bei gesperrtem Gerät. Stummschalten ist pro Alarm möglich, der visuelle Alarm bleibt.

### 6.6 Fortsetzen nach Neustart
Der Laufzustand wird **nicht separat** gespeichert, sondern aus dem Protokoll rekonstruiert:
1. Brauplan neu erzeugen.
2. Letzten Schritt mit Protokolleintrag suchen.
3. Hat er einen Beginn ohne Ende, läuft er weiter. Sein Timer ergibt sich aus Beginn und jetzt; ein abgelaufener Countdown steht direkt auf „überfällig“.
4. Sonst wird der Folgeschritt aktuell; sein Beginn ist die letzte Quittung.
5. Erledigte Nebenaufgaben und Gaben stehen ebenfalls im Protokoll.

Die App fragt „Fortsetzen ab <Schritt> (läuft seit hh:mm)?“ und bietet drei Antworten:
- **Fortsetzen.**
- **Von vorn, Werte behalten:** Start bei Schritt 1. Die vorhandenen Werte stehen in den Feldern und werden überschrieben, wenn neu gemessen wird.
- **Neu beginnen, Protokoll löschen:** Nach einer Sicherheitsabfrage mit der Anzahl der Einträge werden alle Protokolleinträge des Suds entfernt, außer denen zum Abfüllen. Das umfasst Messwerte, Zeiten, Zwischenwerte, erledigte Nebenaufgaben und Gaben. Die Ist-Werte des Suds gehen auf die Vorbelegung zurück. Gespeichert wird erst mit der nächsten Quittung, bis dahin ist das rückgängig machbar. Ohne Löschen würden alte Einträge den neuen Durchlauf stören: Fortsetzen springt nach hinten, Erinnerungen gelten als erledigt.

Dieselbe Aktion steht auf der Menüseite („Protokoll löschen und neu beginnen…“).

Hinweis Referenzumsetzung: Speichern leert dort die Rückgängig-Liste. Darum wird nach dem Löschen nicht sofort gespeichert, sondern erst mit der nächsten Quittung.

### 6.7 Speichern
Jede Quittung, jede Messung und jede Ereignis-Quittung wird sofort dauerhaft gespeichert (Transaktion). Ein Prozessende verliert höchstens die gerade getippte Eingabe.

## 7 Protokoll-Datenmodell
Ein Messwert ist eine Zeile:

| Feld | Bedeutung |
|---|---|
| Sud | Bezug |
| Schritt | Code (siehe unten) |
| Größe | Code (siehe unten) |
| Wert | Zahl; bei Beginn-Größen = Uhrzeit als Unix-Sekunden |
| Sollwert | Snapshot des Sollwerts zum Erfassungszeitpunkt |
| Methode | Eingabe, Spindel, Refraktometer, Messstab, Waage, Thermometer, Uhr, geschätzt |
| Zeitstempel | Erfassungszeit (ISO 8601) |
| Bemerkung | Freitext (z. B. Teilschritt einer Dekoktion) |

**Regeln:**
- Ein fehlender Messwert bedeutet: Es gibt keine Zeile. Es wird nie 0 gespeichert.
- Je Sud/Schritt/Größe gibt es höchstens eine Zeile. Ausnahme: Größe *Zwischenwert*, davon sind beliebig viele möglich (Unterscheidung über den Zeitstempel).

**Schritt-Codes:**
| Code | Schritt |
|---|---|
| 1 | Außentemperatur |
| 2 | Schüttung |
| 3 | Hauptguss |
| 4 | Nachguss |
| 5 | Vorderwürze |
| 6 | Kochbeginn (Pfannevollwürze) |
| 7 | Kochende vor dem Hopfenseihen |
| 8 | Kochende/Ausschlagwürze |
| 9 | Anstellen (9/Beginn = Anstellzeitpunkt = Gärbeginn, 5.9) |
| 10 | Abfüllen (außerhalb des Brautags) |
| 11 | Läutern |
| 12 | Kochen |
| 13 | Whirlpool |
| 14 | Kühlen |
| 15 | Läuterruhe |
| 16 | Brauanlage und Einstellungen geprüft (Quittung von Schritt 0, Größe Beginn) |
| 100 + n | Maischplan-Zeile n |
| 200 + n | Hopfengabe n |
| 300 + n | weitere Zutat n |
| 400 + k | Nebenaufgabe k (Zubrühwasser je Maischzeile n: k = 50 + n) |
| 500 + n | abgehakter Punkt der Checkliste auf der Startseite (Bemerkung = Text des Punkts, n = erster freier Code) |
| 1000 + 10·n + t | Dekoktion in Maischzeile n, Teilschritt t (1 Zwischenrast aufheizen, 2 Zwischenrast, 3 Teilmaische aufheizen, 4 Teilmaische kochen) |
| 10000 + Gerät-ID | Heizquellen-Schalter (Größe 10 Zwischenwert; Wert = Anzahl eingeschaltet, 0 = aus; Zeitstempel = Schaltzeit; Bemerkung = Gerätename) |

**Größen-Codes:**
| Code | Größe | Einheit |
|---|---|---|
| 1 | Volumen | L (20 °C) |
| 2 | Extrakt | °P |
| 3 | Temperatur | °C |
| 4 | Masse | kg |
| 5 | Dauer Aufheizen | min |
| 6 | Dauer Rast | min |
| 7 | Dauer | min |
| 8 | Beginn Aufheizen | Unix-s |
| 9 | Beginn (Rast/Tätigkeit/Quittung) | Unix-s |
| 10 | Zwischenwert | Einheit des Kontexts, meist °C |
| 11 | Deckel ab (nur Schritt 14 Kühlen, ohne Kühler) | °C; fehlt = Behälter sofort zu |

Gaben und Nebenaufgaben werden mit Größe 9 quittiert, der Wert ist dann die Uhrzeit der Erledigung.

Bei Beginn-Zeilen (Größe 8/9) hält der **Sollwert** die Verlängerung des Schritts in Minuten (Rast +5 min, Jodprobe +10 min). Die Verlängerung ist damit dauerhaft gespeichert, übersteht einen Neustart und lässt den Beginn unverändert.

### 7.1 Eingesetzte Geräte je Sud
Beim Bestätigen der Startseite (5.7) wird je Gerät der Anlage gespeichert: Gerät, Brauschritte (Menge), Anzahl. Ohne Einträge gilt der Vorschlag aus dem Standard-Einsatz. Beim Teilen eines Suds wird die Zuordnung übernommen, beim Kopieren nicht.

### 7.2 Plausibilitätsprüfung von Eingaben
Jede Eingabe (Messwert, Rezept-/Braudatenfeld, Gerät) wird gegen einen üblichen Bereich geprüft. Außerhalb erscheint eine Rückfrage „Ungewöhnlicher Wert – vielleicht ein Tippfehler? … Ist der Wert wirklich richtig?“ mit **Übernehmen** und **Korrigieren** (Vorgabe Korrigieren, damit Enter den Tippfehler nicht übernimmt). Es wird nie gesperrt.

| Größe | Bereich | Zusatz |
|---|---|---|
| Außentemperatur | −30 … 45 °C | |
| Wasser-/Maische-/Würzetemperatur (Hauptguss, Nachguss, Rasten, Kochen, Whirlpool, Kontrollmessungen) | 0 … 100 °C | |
| Anstell-, Gär-, Lager-, Jungbier-, Karbonisierungstemperatur | −5 … 40 °C | |
| Volumen | 0,1 L … größtes Gefäß der Anlage + 10 % (ohne Angabe 500 L) | Abweichung > 30 % vom Sollwert |
| Extrakt/Stammwürze | 0 … 35 °P | Abweichung > 4 °P vom Sollwert |
| Restextrakt (Abfüllen, Gärverlauf) | −2 … 25 °P | |
| Masse (Schüttung) | 0,01 … 100 kg | Abweichung > 20 % vom Sollwert |
| Aufheizdauer | 0 … 240 min | |
| Rast, Läuterruhe, Dekoktions-Teilschritte | 0 … 180 min | |
| Whirlpool | 0 … 120 min | |
| Kühlen (inkl. Abkühlen ohne Kühler) | 0 … 2880 min | |
| Läutern, Kochen, sonstige Dauer | 0 … 300 min | |
| pH | 4,0 … 7,0 | |
| Sudhausausbeute | 30 … 95 % | |
| Verdampfungsrate | 0 … 15 L/h | |
| Vergärungsgrad | 40 … 100 % | |
| Kochdauer (Rezept) | 0 … 240 min | |
| CO₂-Gehalt / Druck | 0 … 10 g/L / 0 … 6 bar | |
| Gerät: Volumen / Durchmesser / Höhe | 0,5 … 500 L / 5 … 150 cm / 5 … 200 cm | |
| Heizquelle: Leistung / Wirkungsgrad | 0,1 … 20 kW / 10 … 100 % | |
| effektive Heizleistung der Anlage | 0,5 … 20 kW | |

Mehrere auffällige Werte eines Schritts werden in einer Rückfrage gesammelt; „Korrigieren“ setzt den Cursor in das erste auffällige Feld.

## 8 Schätzungen am Brautag
- **Aufheizzeit nach Rate:** t = (T_Ziel − T_Start) / Rate, kaufmännisch auf ganze Minuten gerundet (x,5 aufwärts), 0 bei Abkühlen. Beispiel: 12 → 60,8 °C bei 1 K/min = 49 min.
- **Aufheizzeit nach Heizleistung:** t [min] = V · 4,2 · ΔT / (P · 60), V in L ≈ kg, P effektive Leistung in kW mit Verlusten [A]. Beispiel: 23,5 L von 75 auf 100 °C bei 3 kW = 13,7 min.
- **Uhrzeiten:** Jeder kommende Schritt bekommt Beginn = Ende des vorigen (Zeitstrahl 5.6). Brauende = Ende des letzten Schritts. Wichtige Zwischenpunkte (Einmaischen, Läuterbeginn, Kochbeginn, Kochende, Anstellen) stehen im Kopf bzw. im Menü.
- **Whirlpool-Endtemperatur:** Abkühlmodell 4.8 mit Ist-Volumen am Kochende.
- **Aufheizzeit nach Heizquellen** (ohne kalibrierte Gesamt-Heizleistung): Modell 4.8a mit den im Schritt eingeplanten Heizquellen.

### 8.1 Heizquellen-Schalter
- In der Kopfzeile des Braumodus steht je **Stück** einer Heizquelle der Anlage ein Knopf (Name, Nennleistung; an = orange, aus = grau) und daneben die effektive Leistung „x kW effektiv“. Beim Kochen zusätzlich „Verdampfung ≈ y L/h (Rezept x)“ bzw. eine Warnung, wenn die Leistung nicht zum Kochen reicht.
- Jeder Schaltvorgang wird protokolliert (Code 10000 + Gerät-ID, Wert = Anzahl eingeschaltet). Der Stand zu einem Zeitpunkt ergibt sich aus dem letzten Eintrag davor, ohne Eintrag gilt der Vorschlag.
- **Vorschlag:** Beim Start eines Aufheizschritts (Hauptguss, Maische, Nachguss, Kochen) werden die für diesen Brauschritt eingeplanten Quellen eingeschaltet; in Whirlpool und Kühlen alle aus. Beim Kochen erscheint die Empfehlung „Zum Halten des Kochens (x L/h Verdampfung) reichen ≈ y kW, z. B. Gasbrenner (2,8 kW)“ (kleinste Kombination der eingeplanten Quellen, die die Kochleistung 4.8a erreicht).
- Nach jedem Schalten wird die Restzeit des laufenden Aufheizens mit 4.8a neu geschätzt (beim Maischen mit Wärmekapazität des Malzes).

## 9 Auswertung und Kalibrierung
### 9.1 Kennzahlen eines Suds [C]
- Sudhausausbeute (klassisch): SHA = P_Kochende · ρ(P) · V_Kochende,heiß · 0,96 / Schüttung [Q1]. Das Referenzprogramm rechnet mit dem auf 20 °C umgerechneten Volumen ohne 0,96 (gleichwertig bis auf Rundung, Faktor 0,96007 nach 4.2). Beispiel: 12 °P, 23 L heiß, 4 kg ⇒ 69,44 % (mit Umrechnung nach 4.2: 69,45 %).
- Effektive Ausbeute = (SW_Anstellen − Zutatenextrakt) · ρ(SW_Anstellen) · V_Anstellen / Schüttung.
- Verdampfungsrate [L/h] = (V_Kochbeginn − V_Kochende) · 60 / Kochdauer_Ist. Beispiel: 24,0 → 20,8 L in 70 min ⇒ 2,74 L/h.
- Treberaufnahme [L/kg] = (HG + NG − Korrektur Wasser − V_Kochbeginn) / Schüttung.
- Heizleistung [kW] = V_Kochbeginn · 4,2 · (100 − T_Start) / (Dauer_Aufheizen · 60). Beispiel: 23,5 L, 75 °C, 15 min ⇒ 2,74 kW.
- Abkühlfaktor Whirlpool: per Bisektion aus der gemessenen Endtemperatur.
- Scheinbarer Vergärungsgrad je Hefe (nach der Gärung, Ausblick).

### 9.2 Kalibrierung der Anlage
- Datenbasis sind die letzten N gebrauten Sude der Anlage (Standard 5), nur mit vollständigen Pflichtmessungen.
- Plausibilitätsbereiche [U]: Ausbeute 30–95 %, Verdampfung 0,1–50 L/h, Treberaufnahme 0,4–1,6 L/kg, Heizleistung 0,5–30 kW, Vergärungsgrad 40–100 %.
- Ausreißer: |x − Median| > 3 · 1,4826 · MAD (ab 3 Werten), sie zählen nicht mit. Ergebnis ist der Median der übrigen (wahlweise der Mittelwert).
- Übernahme in die Anlage nur auf Bestätigung, mit Verlauf (alter Wert, neuer Wert, Anzahl Sude, Datum).
- Auch Richtzeiten (Läutern, Kühlen) und die Aufheizrate der Maische lassen sich so aus Protokollen ableiten [A].
- **Faktor K der Heizquellen** (Plausibilität 0,3–2,0): je Sud aus den Aufheizabschnitten „Hauptguss“ (Wasser der Einmaischzeile auf deren Wassertemperatur) und „Kochen“ (Pfannevollwürze auf 99,5 °C) mit gemessener Starttemperatur und Aufheizdauer. Je Abschnitt wird per Bisektion die effektive Leistung P_mess gesucht, mit der das Modell 4.8a (Topf offen) genau die gemessene Dauer liefert; K = P_mess / P_nominell der zu Beginn eingeschalteten Quellen (Schalterprotokoll, sonst Plan). Ergebnis je Sud = Median der Abschnitte. Über die Sude wie oben (Median, Ausreißer). K ist kein Feld der Anlage: Es gilt der neueste übernommene Wert aus dem Verlauf, ohne Verlauf 1. Beispiel [C]: 50 L von 60 auf 99,5 °C in 41,4 min bei nominell 5,65 kW ⇒ K = 0,80.

## 10 Bedienkonzept (mobil)
### 10.1 Grundsätze
- **Auf einen Blick:** Phase, Schrittname und Sollwerte stehen groß in einem festen Bereich mit gleicher Anordnung bei jedem Schritt. Darunter der Timer, unten der Hauptknopf.
- **Bedienung mit nassen Händen:** große Knöpfe, Hauptknopf immer an derselben Stelle. Lautstärketasten bzw. Hardware-Taste optional als Hauptknopf. Ausnahme: Schritte mit Countdown (Rast, Kochen, Läuterruhe, Whirlpool) enden nur durch bewusstes Tippen auf den Hauptknopf, nie durch eine Tastatur-/Hardware-Bestätigung; die Bestätigung einer Zwischenmessung trägt nur den Messwert ein.
- **Wenig Text:** Die Anweisung hat einen Satz; Details liegen hinter „mehr“.

### 10.2 Hauptansicht
```
┌───────────────────────────────────────────┐
│ ☰  Sudname          2:29 h · Ende ≈ 14:45 │
│ MAISCHEN · Schritt 7/31                   │
│ ███ MALTOSERAST ███                       │
│ ┌─────────── SOLL ───────────┐            │
│ │ 63 °C ±1 K   ·   40 min     │            │
│ └─────────────────────────────┘            │
│            23:41                           │
│      Restzeit · Ende 09:57                 │
│ ┌─ Messung fällig ──────────────────────┐ │
│ │ Temperatur: [ 62,5 ] °C  [OK] [später]│ │
│ └────────────────────────────────────────┘ │
│ Nebenher (25 von 35 min):                  │
│  ☐ Läuterbottich vorbereiten   10'         │
│  ☐ Nachguss aufheizen ab 10:03 ⏰          │
│ Danach: Aufheizen auf 72 °C (≈ 9 min)      │
│ [◀]  [Überspringen]   [ RAST BEENDET ▶ ]  │
└───────────────────────────────────────────┘
```

### 10.3 Menüseite (Navigation Drawer)
Klappt über ☰ oder per Wischen von links auf und überdeckt die Hauptansicht. Reiter:
- **Verlauf:** erledigte Schritte mit Ist-Werten, Dauer Ist/Soll, Zwischenmessungen mit Uhrzeit, quittierte Gaben und Nebenaufgaben. Antippen öffnet die Korrektur.
- **Weitere Schritte:** kommende Schritte mit Sollwerten und geplanter Uhrzeit, darunter die Nebenaufgaben je Fenster. Antippen zeigt eine Vorschau; „Hierhin springen“ nur nach Abfrage.
- **Alle:** Gesamtliste nach Phasen gruppiert, Phasen einklappbar.

### 10.4 Weitere Bildschirme
Rezeptliste und Rezepteditor (Abschnitt 3), Anlagen, Einstellungen (3.8), Protokollansicht mit Soll/Ist/Abweichung, Kalibrierung (9.2), Export/Teilen des Protokolls (CSV/PDF).

### 10.5 Android-Hinweise (Umsetzung)
- **Laufender Brautag = Vordergrunddienst** mit dauerhafter Benachrichtigung (Schritt, Restzeit, Hauptaktion als Benachrichtigungs-Knopf).
- Alarme über **exakte Alarme** (Countdown-Ende, Ereignisse, Messkarten), damit sie auch im Doze-Modus und bei geschlossener App kommen. Nötige Berechtigung frühzeitig anfragen.
- Ton über einen eigenen Alarm-Kanal (Lautstärke unabhängig von Medien), dazu Vibration. Vollbild-Intent bei gesperrtem Gerät für fällige Alarme.
- **Bildschirm anlassen**, solange der Braumodus im Vordergrund ist (abschaltbar).
- Speicherung lokal in einer Datenbank, jede Quittung in einer eigenen Transaktion. Prozessende ist unkritisch (6.6).
- Uhrzeitänderungen (Zeitzone/Sommerzeit) beachten: intern UTC/Unix-Sekunden, Anzeige lokal.
- Dunkles Design mit hohem Kontrast. Ziffern des Timers in Tabellenziffern.

## 11 Prüfszenarien und Beispiel-Brautag
### 11.1 Formel-Prüfwerte
| Nr | Eingabe | Erwartung |
|---|---|---|
| F1 | ρ(12 °P) | 1,04838 |
| F2 | Schüttung 20 L, 12 °P, 65 % | 3,871 kg |
| F3 | Kochbeginn bei 70 min, 3 L/h | 23,50 L; 10,21 °P |
| F4 | HG Faktor 4 / NG (Treber 0,96) | 15,48 L / 11,73 L |
| F5 | Einmaischwasser für 57 °C (Malz 20 °C) | 60,8 °C |
| F6 | Zubrühen 5 L, 57 → 63 °C | 83,5 °C |
| F7 | Dekoktion 63 → 72 °C, Teilmaische 95 °C | 28,1 %, 5,2 L |
| F8 | Aufheizen 23,5 L, 75 → 100 °C, 3 kW | 13,7 min |
| F9 | Heizleistung aus 15 min (wie F8) | 2,74 kW |
| F10 | Verdünnen 21 L, 12,8 → 12,0 °P | 1,4 L |
| F11 | 24,5 L kochend → 20 °C | 23,52 L |
| F12 | Tinseth 30 g/12 %/Pellets/20 L/60 min/Nachiso 20 | 48,1 IBU |
| F13 | SHA 12 °P, 23 L heiß, 4 kg | 69,44 % (Faktor 0,96; mit Umrechnung nach 4.2: 69,45 %) |
| F14 | Whirlpool 20 L, Ø 36 cm, 20 °C, offen, 30 min | ≈ 80,9 °C |

### 11.2 Beispiel-Brautag – Schrittliste
Rezept wie 4.3–4.5. Maischplan:
- Einmaischen 57 °C 10 min
- Aufheizen 63 °C 40 min
- Aufheizen 72 °C 20 min
- Aufheizen 78 °C 5 min (Abmaischen)

Weitere Annahmen:
- Rate 1 K/min, Heizleistung 3 kW, Kochdauer 70 min, Whirlpool 20 min
- Richtzeit Handgriff: Außentemperatur 2 min, sonst 5 min (Abmaischen 10 min); Läutern 60 min, Kühlen 30 min
- Läuterruhe hier 15 min eingestellt (Standard ab v0.4: 30 min; dann verschieben sich alle Uhrzeiten ab 11:04 um 15 min)
- Ohne Schritt 0 „Brauanlage und Einstellungen“ (ab v0.8, Richtzeit 2 min; mit ihm verschieben sich alle Uhrzeiten um 2 min)
- Start 08:00

| Beginn | Phase | Schritt | Art | Dauer |
|---|---|---|---|---|
| 08:00 | Start | Außentemperatur | M | 2 |
| 08:02 | Hauptguss | Wasser abmessen + Temperatur (12 °C) | M | 5 |
| 08:07 | Hauptguss | Aufheizen auf 60,8 °C | A | 49 |
| 08:56 | Maischen | Einmaischen | H | 5 |
| 09:01 | Maischen | Einmaischrast 57 °C | C | 10 |
| 09:11 | Maischen | Aufheizen auf 63 °C | A | 6 |
| 09:17 | Maischen | Maltoserast 63 °C | C | 40 |
| 09:57 | Maischen | Aufheizen auf 72 °C | A | 9 |
| 10:06 | Maischen | Verzuckerungsrast 72 °C | C | 20 |
| 10:26 | Maischen | Jodprobe | H | 2 |
| 10:28 | Maischen | Aufheizen auf 78 °C | A | 6 |
| 10:34 | Maischen | Abmaischrast 78 °C | C | 5 |
| 10:39 | Läutern | Abmaischen/Umfüllen | H | 10 |
| 10:49 | Läutern | Läuterruhe | C | 15 |
| 11:04 | Läutern | Vorderwürze | M | 5 |
| 11:09 | Läutern | Läutern mit Nachguss | S | 60 |
| 12:09 | Kochen | Pfannevollwürze messen | M | 5 |
| 12:14 | Kochen | Aufheizen zum Kochen | A | 14 |
| 12:28 | Kochen | Kochen | C | 70 |
| 13:38 | Kochen | Kochende messen | M | 5 |
| 13:43 | Whirlpool | Whirlpool | C | 20 |
| 14:03 | Kühlen | Kühlen auf 20 °C | S | 30 |
| 14:33 | Anstellen | Verdünnen (falls nötig) | H | 5 |
| 14:38 | Anstellen | Anstellwürze messen | M | 5 |
| 14:43 | Anstellen | Hefe zugeben | H | 2 |
| 14:45 | Abschluss | Zusammenfassung | H | – |

### 11.3 Beispiel – Einplanung der Nebenaufgaben (Puffer 5 min)
| Aufgabe | Ergebnis |
|---|---|
| 1 Schüttung abwiegen (10) | Fenster „Aufheizen Hauptguss“ 08:07 (Kapazität 44 → 34) |
| 2 Hopfen/Zutaten abwiegen (10) | „Aufheizen Hauptguss“ (34 → 24) |
| 3 Läuterbottich vorbereiten (10) | Einmaischrast hat 5 und Aufheizen 63 °C hat 1 Kapazität, beide zu klein ⇒ Maltoserast 09:17 (35 → 25) |
| 4 Nachguss 11,7 L von 12 auf 78 °C aufheizen (66 min bei 1 K/min) | spätester Beginn 11:09 − 66 min = **10:03** ⇒ Fenster „Aufheizen auf 72 °C“, Erinnerung 10:02 (Vorwarnung) / 10:03 |
| 6 Messgeräte bereitlegen (5) | Einmaischrast 09:01 (5 → 0) |
| 7 Treber entsorgen (15) | Kochen 12:28 (65 → 50) |
| 8 Gärbehälter desinfizieren (15) | Kochen (50 → 35) |
| 9 Kühler einhängen | Kochende − 10 = **13:28** (im Kochen) |
| 10 Trockenhefe rehydrieren | Anstellen 14:43 − 30 = **14:13** (beim Kühlen) |

### 11.4 Fortsetzen-Fälle
| Fall | Protokoll vorher | Erwartung |
|---|---|---|
| R1 | nichts | Start bei Schritt 1 |
| R2 | Rast 63 °C Beginn 09:17, kein Ende; jetzt 09:40 | „Maltoserast läuft seit 09:17“, Rest 17:00 |
| R3 | wie R2, jetzt 10:05 | Rast überfällig +8:00, Alarm |
| R4 | Rast 63 °C mit Ende 09:57 | Aufheizen auf 72 °C läuft seit 09:57 |
| R5 | Nebenaufgabe 3 quittiert 09:30 | in der Checkliste abgehakt |
| R6 | Kochen Beginn 12:28; Hopfengabe 2 quittiert | nur die noch offenen Gaben erscheinen als Erinnerung |

## 12 Offene fachliche Punkte
Ungeprüfte Annahmen, vor einer Veröffentlichung mit Fachliteratur abzugleichen:
- Aufheizrate 1 K/min (P7) und Heizleistungsmodell ohne Verlustterm (P26)
- Tinseth-Konstanten und Zuschläge ×1,1 (P1, P2)
- Isomerisierungsrate 0,046·e^(0,031·T) und Grenze 80 °C (P3)
- Konstanten des Abkühlmodells (P4)
- Treberaufnahme 0,96 L/kg (P9) und Malzverdrängung 0,75 L/kg (P10)
- Wasser-Faktoren je Bierart (P8)
- Plausibilitätsbereiche und Ausreißerregel der Kalibrierung (P23, P24)
- Richtzeiten Handgriff/Läutern/Kühlen und Standarddauern der Nebenaufgaben (eigene Festlegung)
- Nachgusstemperatur 78 °C als Standard (üblicher Hobbybrauer-Richtwert [S])
- Rehydrierzeit Trockenhefe 30 min (Herstellerangaben variieren 15–30 min [S])
- Wärmemodelle 4.8a: Emissionsgrade, Wirkungsgrade je Heizart, Umfüllverlust 3 K, Durchmesserschätzung (P28)
- DMS 4.8b: SMM je Malzfarbe, 80 % Übergang, Halbwertszeiten (38 min Umsatz, 5/60 min Austreiben), E_a, Anteil im Bier 40–70 %, Ampelgrenzen (P29); Faktor K (P30)
- Tinseth 4.7: Bildung der „mittleren Stammwürze während des Kochens“ ist noch nicht beschrieben; wird mit dem Kapitel Rezeptberechnung (v1.0) festgelegt.

## 13 Änderungsverlauf
| Datum | Version | Änderung |
|---|---|---|
| 2026-11-29 | 0.1 | Erstfassung vor der Desktop-Umsetzung (S16a/S16b): Formeln, Schrittkatalog, Nebenaufgaben mit Einplanung, Ablaufmodell, Protokoll, Bedienkonzept, Prüfszenarien |
| 2026-11-29 | 0.2 | Erkenntnisse aus der Referenzumsetzung S16a (siehe 13.1) |
| 2026-11-29 | 0.3 | Erinnerungen, Verlängerung, Jodprobe, Vollbild/Standby aus S16b (siehe 13.2) |
| 2026-12-04 | 0.5 | Abschließender Anwendertest: erste Rastkontrolle nach eingestelltem Abstand, Werte nach „Zurück“ (auch übernommene Sollwerte) wieder im Feld, lauter Weckton bis zur Quittung, Countdown-Schritte enden nur per bewusstem Tippen, Liste der eingetragenen Werte, eigener Messton |
| 2026-12-05 | 0.6 | Startseite „Brautag vorbereiten“ (5.7), eingesetzte Geräte je Sud (7.1), Plausibilitätsprüfung aller Eingaben (7.2), Code 500 + n |
| 2026-12-05 | 0.7 | Wärmemodelle (4.8a), DMS-Schätzung (4.8b), Ablauf je Verfahren und Kühlart (5.8), Nebenaufgaben 11/12 und gerätebezogene Reinigung, Heizquellen-Schalter (8.1, Code 10000 + Gerät-ID), Größe 11 „Deckel ab“, Faktor K (9.2) |
| 2026-12-05 | 0.9 | Teil B: Gärung und Messung (14: Restextrakt per Spindel/Refraktometer, Schnellgärprobe, Endvergärung, Gärverlauf), Abfüllen und Karbonisierung (15: CO₂-Grundlagen, Abfüllarten 1–6, Alkohol fertig, Flaschen, Richtwerte), Prüfwerte G1–G6 und A1–A8 |
| 2026-12-05 | 0.8 | Schritt 0 „Brauanlage und Einstellungen“ (5.2, Code 16), Startseite 5.7 einmalig danach, Anlage nur noch in Schritt 0 wählbar |
| 2026-11-29 | 0.4 | Anwendertest: Läuterruhe 30 min, Farbmalz in der Läuterruhe, Nachguss-Warmwasser erst in der Läuterruhe, Abwiegelisten und Hopfen-Stückelung (4.10), Messknopf und Anzeige der nächsten Kontrolle, frühes Kochende (siehe 13.3) |
| 2026-12-11 | 0.10 | Hefe: Anstell-Hefen, Anstelltag, Art aus der Hefe, Hefe wählen am Brautag (3.7, Schritt 19 „Andere Hefe…“); Anstellen an einem späteren Tag mit „Jetzt anstellen“, Gärbeginn = Anstellzeitpunkt, Schritte 17–19 und Nebenaufgabe 10 entfallen (5.9, 5.2, 5.5, Code 9/Beginn); Endvergärung beim Abfüllen ohne Schnellgärprobe geschätzt (14.4, 15.2, 15.4) |
| 2026-12-11 | 0.11 | Fallende Rasttemperatur = Schritt „Abkühlen auf x °C“ ohne Heizen (5.3); im Endschritt erscheinen nicht quittierte Erinnerungen grau als „nicht bestätigt: …“ ohne Alarm (6.4); Anstelltag-Text mit Einzahl/Mehrzahl „1 Tag / n Tage nach dem Brautag“ |
| 2026-12-06 | 0.9.1 | Vorbereitung Android S01 (Prüfwerte mit dem Referenzprogramm nachgerechnet): vollständige Eingaben der Prüfwerte 4.8a (Topf Ø 45 bzw. 46 cm, ε 0,3, offen; Ziel 99 statt 99,5 °C), Wirkungsgrade in 4.8a an 3.1 angeglichen (Platte/Induktion 75 %), Emissionsgrad 0,9 für alle Materialien außer Edelstahl/Aluminium (auch Emaille), Rundungsregeln (Aufheizminuten kaufmännisch, Abkühlen ohne Kühler auf 10 min), F13 mit beiden Rechenwegen, Verweis 4.1 → 14.3 und Prüfwert G7 Spindel-Temperaturkorrektur, offener Punkt mittlere Stammwürze für Tinseth |

### 13.1 Erkenntnisse aus der Referenzumsetzung (S16a)
- **Schritte zusammenfassen, wo der Ablauf es nahelegt:**
  - Einmaischen, Zubrühen, Zuschütten und die Rückgabe der Teilmaische sind *ein* Handlungsschritt. Sein Abschluss-Messwert ist die erreichte Temperatur (100+n/T), der Hauptknopf heißt „Rast starten“.
  - „Temperatur erreicht“ beendet ein Aufheizen mit Messwert.
  - Die Messung der Vorderwürze (optional) ist Teil des Läuterschritts, kein eigener Schritt; die Läuterdauer beginnt direkt nach der Läuterruhe.
  - Die Wassertemperatur vor dem Aufheizen wird im Schritt davor erfasst, dessen Quittung („Aufheizen starten“) den Aufheiz-Timer startet (Hauptguss, Pfannevollwürze).
- **Beginn-Codes:** Jeder Schritt mit Timer hat einen Beginn-Eintrag. Die Quittung eines Schritts schreibt in einem Vorgang: die Eingaben, die Dauer des Schritts und den Beginn des Folgeschritts. Damit genügt für das Fortsetzen die Regel aus 6.6 ohne zusätzlichen Laufzustand.
- **Ende eines Schritts** = Beginn + protokollierte Dauer. Der Zeitstempel der Dauer-Zeile wird dafür nicht verwendet, damit ein Zeitraffer im Test (beschleunigte Uhr) konsistent bleibt.
- **Fortsetzen:** Ein Schritt ohne Timer gilt als erledigt, sobald einer seiner Messwerte im Protokoll steht. Hinweis-Schritte ohne Eingaben hinterlassen keine Spur; nach einem Neustart steht man auf dem ersten solchen Schritt hinter dem letzten Protokolleintrag, was dem tatsächlichen Stand entspricht.
- **Jodprobe** nach der letzten Rast mit 65–75 °C. Eine spätere Rast bei 76 °C (z. B. Zuschütten von Farbmalz beim Abmaischen) zählt nicht als Verzuckerung.
- **Eingabefelder:** Der Sollwert steht als grauer Platzhalter im leeren Feld. Bei leeren Pflichtfeldern fragt die App „Ohne Wert weiter“ oder „Sollwerte übernehmen“ (Felder ohne Sollwert werden dabei genannt und bleiben leer; der Knopf entfällt, wenn keines einen Sollwert hat). Nach „Zurück“ stehen alle eingetragenen bzw. übernommenen Werte wieder im Feld, eine erneute Quittung ersetzt sie; optionale Felder (Vorderwürze) werden nicht abgefragt.
- **Nebenaufgaben im aktiven Fenster:** Angezeigt werden die Aufgaben des Fensters und noch offene Aufgaben früherer Fenster, deren „bis“-Schritt noch nicht erreicht ist. Die Abfrage „Noch offen“ kommt beim Quittieren des Schritts vor „bis“.
- **Zeitplan:** Er wird regelmäßig (z. B. alle 30 s) neu berechnet. Überzieht der laufende Schritt seine Solldauer, verschieben sich alle folgenden Uhrzeiten mit, ebenso die zeitgebundenen Nebenaufgaben.
- **Esc** schließt nur die Menüseite, nie versehentlich den Braumodus.

### 13.2 Erkenntnisse aus der Referenzumsetzung (S16b)
- **Erinnerungen** = (Quittungs-Code, Text, Bezugsschritt, Fälligkeit):
  - Gabe mit Zeit > 0: Fälligkeit = Beginn des Kochens + (Kochdauer − Zeit).
  - Gabe mit Zeit ≤ 0: Beginn des Whirlpools (bzw. des Kühlens, wenn es keinen Whirlpool gibt) + (−Zeit).
  - Zeitgebundene Nebenaufgaben: ihr spätester Beginn.

  Alle werden nach Fälligkeit sortiert. Die Fälligkeit hängt am Zeitplan, also nach Beginn des Bezugsschritts an dessen *tatsächlicher* Startzeit.
- **Alarm nur für aktive Erinnerungen:** Eine Erinnerung wird erst aktiv (mit „Erledigt“-Knopf und Alarm), wenn ihr Bezugsschritt begonnen hat. Vorher ist ihre Uhrzeit nur geschätzt und erscheint grau als Vorschau (die nächsten zwei).
- **Ablauf einer Erinnerung:** Vorwarnung (Standard 1 min, einstellbar) einmal mit Ton und orange; fällig rot „JETZT … fällig seit x min“ mit lautem Weckton ohne Pause (Folge von 4 kurzen Pieptönen um 2,7 kHz, dann 0,45 s Pause) bis „Erledigt“ oder „Stumm“; ebenso ein abgelaufener Countdown. Vorwarnung: kurzer Weckton (zwei Folgen). „Messung fällig“: eigener, klar unterscheidbarer Ton (weicher Zweiklang-Gong C6 → G5 mit Ausklingen, zweimal), damit man ohne Blick aufs Gerät weiß, ob ein Schritt endet oder nur gemessen werden soll. Abschaltbar (dann leiser Systemton).
- **Messungen im aktiven Schritt:** Über dem Hauptknopf stehen die Zwischenmessungen des laufenden Schritts mit Uhrzeit (Rast: außerhalb der Toleranz rot = zu warm, blau = zu kalt).
- **Eingetragene Werte:** Ausklappbare Liste (Knopf „Werte“) aller Messwerte des Brautags mit Uhrzeit, Schritt und Wert, neueste oben – auch die Zwischenmessungen. Die Hauptansicht bleibt dabei unverändert. Nur Anzeige; korrigiert wird über das Protokoll. Eine neu fällige Erinnerung hebt eine vorherige Stummschaltung auf.
- **Verlängern:** „+5 min“ gilt für jeden laufenden Countdown. „Nicht jodnormal“ kehrt in die letzte Rast zurück, entfernt deren Dauer und verlängert sie um 10 min. Der Timer läuft vom ursprünglichen Rastbeginn weiter. Zeitplan und Temperaturkontrollen berücksichtigen die Verlängerung.
- **Dekoktion:** Jeder Teilschritt (Aufheizen/Zwischenrast/Aufheizen/Kochen der Teilmaische) hat eigene Beginn- und Dauer-Codes (1000 + 10·n + t) und erscheint als eigene Zeile im Protokoll.
- **Gerät wach halten:** Solange der Braumodus offen und bedienbar ist, gehen Bildschirm und System nicht in den Standby; das wird beim Schließen aufgehoben. Mit F11 schaltet die Ansicht auf Vollbild.

### 13.3 Erkenntnisse aus dem ersten Anwendertest (S16c)
- **Läuterruhe 30 min** als Standard (Anwender).
- **Keine Rast für Farbmalz am Ende des Maischplans:** Rühren und Temperaturkontrolle sind dort falsch. Die Zugabe gehört in die Läuterruhe (Aufstreuen, nicht einrühren), mit der Kontaktzeit aus dem Rezept (5.3).
- **Warmwasser-Nachguss erst in der Läuterruhe bereitstellen**, vorher kühlt er nur aus. Die Aufgabe ist deshalb frühestens der Läuterruhe zugeordnet.
- **Was genau?** Nebenaufgaben mit Material brauchen eine Liste. Für Hopfen ist eine Stückelung nötig, weil Hausbrauer Reste mit anderem Alpha aufbrauchen (4.10).
- **Messen muss jederzeit möglich sein**, nicht nur, wenn die Kontrolle fällig ist. Die nächste fällige Kontrolle muss sichtbar sein.
- **Einstellungen während des Brautags** müssen sofort auf den laufenden Schritt wirken (Kontrollabstand).
- **mm:ss-Angaben nur für Timer.** Bei Erinnerungen wurde „fällig seit 10:02“ als Uhrzeit gelesen. Deshalb dort Minuten anzeigen.
- **Frühes Kochende:** Kochgaben, deren berechnete Zeit nach dem tatsächlichen Kochende läge, sind mit dem Kochende fällig.

---

# Teil B – Nach dem Brautag

## 14 Gärung und Messung
Begleitet den Sud vom Anstellen bis zum Abfüllen: Restextrakt messen, Gärverlauf führen, Endvergärung bestimmen, Alkohol berechnen.

### 14.1 Begriffe und Größen
| Größe | Zeichen | Einheit | Bedeutung |
|---|---|---|---|
| Stammwürze (Ist) | SW | °P | gemessene Anstellwürze. Grundlage aller Rechnungen in 14 und 15 |
| scheinbarer Restextrakt | SRE | °P | Anzeige von Spindel/Refraktometer im gärenden Bier (Alkohol verfälscht die Messung) |
| tatsächlicher Restextrakt | TRE | °P | wirklich gelöster Extrakt |
| scheinbarer Vergärungsgrad | sEVG | % | (1 − SRE/SW) · 100 |
| tatsächlicher Vergärungsgrad | tEVG | % | (1 − TRE/SW) · 100 |
| Endvergärung | SRE_Ende | °P | Restextrakt, bei dem die Gärung endet: aus der Schnellgärprobe, sonst geschätzt (14.4) |
| Jungbier | – | – | Bier am Ende der Hauptgärung, vor dem Abfüllen |

### 14.2 Formeln [C]
- **TRE aus SRE (Balling):** TRE = 0,1808 · SW + 0,8192 · SRE; Umkehrung SRE = (TRE − 0,1808 · SW) / 0,8192.
- **Vergärungsgrad:** V = (1 − R / SW) · 100 mit R = SRE (scheinbar) bzw. TRE (tatsächlich); SW = 0 ⇒ 0.
- **SRE aus Vergärungsgrad:** SRE = SW · (100 − V) / 100.
- **Alkohol:**
  - Gewichtsprozent A_w = (SW − TRE) / (2,0665 − 0,010665 · SW) (Balling: 2,0665 g Extrakt ⇒ 1 g Alkohol + 0,9565 g CO₂ + 0,11 g Hefe).
  - Volumenprozent A_v = (A_w + A_Zusatz) · ρ(TRE) / 0,794; negativ ⇒ 0. ρ nach 4.1, A_Zusatz aus Zucker (15.4).
- **Alkohol des Jungbiers:** A_v(SW, SRE_Jungbier) ohne Zusatz. Der Alkohol des fertigen Biers folgt aus 15.4.

### 14.3 Restextrakt messen
- **Spindel (Aräometer):** Anzeige in °P (bzw. SG ⇒ °P nach 4.1) bei der Probentemperatur T. Ist die Spindel auf T_kal (Standard 20 °C) geeicht und T ≠ T_kal, wird über die Dichtetabelle von Saccharoselösungen korrigiert [C, Quelle: Zuckertechniker-Taschenbuch, Bartens, 7. Aufl. 1966]:
  1. Dichte ρ_kal der Anzeige bei T_kal aus der Tabelle (Lagrange-Interpolation 3. Grades über je 4 Stützstellen, erst in der Temperatur, dann im Extrakt).
  2. Extrakt, der bei T die Dichte ρ_kal hat (gleiche Interpolation, umgekehrt) = korrigierter Wert.

  Dichte [g/cm³] von Saccharoselösungen (Zeilen T in °C, Spalten g/100 g):

  | T | 0 | 5 | 10 | 15 | 20 | 25 | 30 | 35 | 40 |
  |---|---|---|---|---|---|---|---|---|---|
  | 0 | 1,0002 | 1,0204 | 1,0418 | 1,0632 | 1,0851 | 1,1088 | 1,1323 | 1,1574 | 1,1840 |
  | 10 | 0,9997 | 1,0196 | 1,0402 | 1,0614 | 1,0835 | 1,1064 | 1,1301 | 1,1547 | 1,1802 |
  | 20 | 0,9982 | 1,0178 | 1,0381 | 1,0591 | 1,0810 | 1,1035 | 1,1270 | 1,1513 | 1,1764 |
  | 30 | 0,9957 | 1,0151 | 1,0353 | 1,0561 | 1,0777 | 1,1000 | 1,1232 | 1,1473 | 1,1723 |
  | 40 | 0,9922 | 1,0116 | 1,0316 | 1,0522 | 1,0737 | 1,0958 | 1,1189 | 1,1428 | 1,1676 |
  | 50 | 0,9881 | 1,0072 | 1,0271 | 1,0477 | 1,0690 | 1,0910 | 1,1140 | 1,1377 | 1,1624 |
  | 60 | 0,9832 | 1,0023 | 1,0221 | 1,0424 | 1,0636 | 1,0856 | 1,1085 | 1,1321 | 1,1568 |
  | 70 | 0,9778 | 0,9968 | 1,0165 | 1,0368 | 1,0579 | 1,0798 | 1,1026 | 1,1262 | 1,1507 |
  | 80 | 0,9718 | 0,9908 | 1,0104 | 1,0306 | 1,0517 | 1,0735 | 1,0963 | 1,1198 | 1,1443 |
  | 90 | 0,9653 | 0,9842 | 1,0038 | 1,0240 | 1,0450 | 1,0669 | 1,0896 | 1,1130 | 1,1375 |
  | 100 | 0,9584 | 0,9773 | 0,9968 | 1,0169 | 1,0379 | 1,0599 | 1,0825 | 1,1058 | 1,1301 |

  Stützstellen: vier aufeinanderfolgende Zeilen ab ⌊T/10⌋ − 1 (begrenzt auf 0 … 7), vier Spalten ab ⌊P/5⌋ − 1 (begrenzt auf 0 … 5). Empfehlung an den Anwender: Probe auf 20 °C bringen, dann entfällt die Korrektur.
- **Refraktometer, unvergorene Würze:** P = Brix / f, f = Würzekorrekturfaktor (Standard 1,03, einstellbar 1,02–1,06 [S]). Wahlweise zeigt das Gerät direkt °P (dann f nicht anwenden).
- **Refraktometer im gärenden Bier:** Der Alkohol verfälscht die Anzeige. Aus SW (°P, gemessen vor der Gärung) und der aktuellen Anzeige B (°Brix) wird die Dichte geschätzt, daraus SRE = P(SG) nach 4.1. Mit b = B / f [C]:

  | Formel | SG | Quelle |
  |---|---|---|
  | Terrill (kubisch, Standard) | 1 − 0,0044993·SW + 0,0117741·b + 0,000275806·SW² − 0,00127169·b² − 0,00000727999·SW³ + 0,0000632929·b³ | S. Terrill 2011 [S] |
  | Terrill linear | 1 − 0,00085683·SW + 0,0034941·b | S. Terrill 2011 [S] |
  | Standard | 1,001843 − 0,002318474·SW − 0,000007775·SW² − 0,000000034·SW³ + 0,00574·B + 0,00003344·B² + 0,000000086·B³ (mit B, nicht b) | [U] |
  | Novotny (linear) | 1 − 0,002349·SW + 0,006276·b | Novotny 2017 [S] |

  Zeigt das Gerät °P statt °Brix, wird B = P · f eingesetzt. Formel, Einheit und Faktor sind globale Einstellungen.
- Alle Eingabedialoge für Extrakt bieten drei Wege an: direkt (°P), Spindel (mit Temperatur und Eichtemperatur), Refraktometer (mit Formel). Ergebnis ist immer °P.

### 14.4 Schnellgärprobe und Endvergärung
- **Schnellgärprobe:** Beim Anstellen eine kleine Probe abfüllen und warm (ca. 25 °C) mit viel Hefe durchgären lassen. Ihr Endwert ist die Endvergärung des Suds.
- Mit aktiver Schnellgärprobe gilt SRE_Ende = letzter Wert der Schnellgärprobe. Ohne sie wird geschätzt [C]:
  SRE_Ende ≈ SRE aus Vergärungsgrad (14.2) mit SW' = SW − SW_unvergärbar und V = Vergärungsgrad der Hefe; danach + SW_unvergärbar. SW_unvergärbar ist der Extraktanteil unvergärbarer Zutaten (z. B. Laktose).
- **Vergärungsgrad der Hefe:** Herstellerangabe; nach jedem Sud mit Schnellgärprobe und nur einer Hefe wird der gemessene sEVG als Kalibrierwert der Hefe gesammelt (Median, Ausreißer nach 9.2, Plausibilität 40–100 %). Ohne Schnellgärprobe zählt der Sud nicht („Endvergärung unsicher“).
- **Ist-Restextrakt des Suds** (für Vergärungsgrad und Statistik): SRE_Ist = Schnellgärprobe, wenn aktiv, sonst Restextrakt des Jungbiers.
- **Endvergärung für Abfüllen und Alkohol** (ab 0.10): SRE_Ende = Schnellgärprobe, wenn aktiv, sonst min(SRE aus Vergärungsgrad, SRE_Jungbier). Ein Jungbier, das weiter vergoren ist als erwartet, liefert damit keine negative Restvergärung. Die App zeigt dann „Endvergärung aus dem Vergärungsgrad geschätzt (x °P) – Schnellgärprobe empfohlen“.

### 14.5 Gärverlauf (Messreihen)
Drei Messreihen je Sud. Jede Zeile: Zeitstempel, Werte, Bemerkung. „Tage“ = ganze Tage seit der ersten Zeile der Reihe.

| Reihe | Eingaben | berechnet | Wirkung auf den Sud |
|---|---|---|---|
| Schnellgärprobe | Restextrakt (°P), Temperatur | Alkohol A_v(SW, SRE), sEVG, tEVG | letzte Zeile ⇒ SRE der Schnellgärprobe |
| Hauptgärung | Restextrakt (°P), Temperatur | Alkohol, sEVG, tEVG | letzte Zeile ⇒ Restextrakt und Temperatur Jungbier; höchste Temperatur aller Zeilen ⇒ Temperatur Karbonisierung (15.2) |
| Nachgärung/Reifung | Druck (bar Überdruck), Temperatur | CO₂ = c(p, T) nach 15.2 | letzte Zeile ⇒ CO₂-Ist des fertigen Biers |

- Diagramme: Restextrakt und Temperatur über der Zeit (Haupt-/Schnellgärung), erwartete Endvergärung (14.4) als Grenzlinie; CO₂ und Druck über der Zeit (Nachgärung).
- **Kennzahlen der Hauptgärung** [C]: Dauer = Tage vom Gärbeginn (5.9; am Brautag angestellt = Braudatum) bis zum Abfülldatum; Temperatur = Mittelwert aller Temperaturen der Reihe.
- **Erste Zeilen** von Schnellgärprobe und Hauptgärung: beim Anstellen am Brautag mit „Sud gebraut“ (Zeitstempel = Anstellzeitpunkt, sonst Braudatum), beim späteren Anstellen mit „Jetzt anstellen“ (5.9); Restextrakt = Stammwürze.
- **Gärzutaten:** Hefegaben und Zutaten mit Zeitpunkt „Gärung“ (z. B. Stopfhopfen) werden mit Datum zugegeben bzw. entnommen. Sind nicht alle zugegeben/entnommen, fragt die App beim Abfüllen nach.
- Plausibilität (7.2) [C]: Restextrakt −2 … 25 °P (Refraktometerwerte können leicht negativ sein), Temperatur −5 … 40 °C, Druck 0 … 6 bar.

### 14.6 Prüfwerte
| Nr | Eingabe | Erwartung |
|---|---|---|
| G1 | Alkohol SW 12 °P, SRE 2,5 °P | 5,14 %vol |
| G2 | dasselbe: TRE / sEVG / tEVG | 4,218 °P / 79,2 % / 64,9 % |
| G3 | SRE aus Vergärungsgrad 78 %, SW 12 | 2,64 °P |
| G4 | Refraktometer SW 12 °P, 6,5 °Brix, f 1,03: Terrill / linear / Standard / Novotny | SG 1,01271 / 1,01177 / 1,01159 / 1,01142 ⇒ 3,25 / 3,01 / 2,96 / 2,92 °P |
| G5 | Rest-CO₂ ohne Überdruck bei 20 / 12 / 8 °C | 1,66 / 2,13 / 2,43 g/L |
| G6 | CO₂ bei 1,5 bar und 8 °C (Nachgärung) | 6,02 g/L |
| G7 | Spindel-Temperaturkorrektur (14.3), T_kal 20 °C: Anzeige 12,0 °P bei 20 / 30 / 60 °C; 10,0 °P bei 25 °C; 2,0 °P bei 15 °C | 12,00 / 12,69 / 15,96 °P; 10,32 °P; 1,76 °P |

## 15 Abfüllen und Karbonisierung
Ziel: das Jungbier mit dem gewünschten CO₂-Gehalt abfüllen und die Mengen dafür (Zucker, Speise, Druck, Schlauchzeitpunkt) angeben.

### 15.1 Eingaben
| Feld | Einheit | Standard | Bemerkung |
|---|---|---|---|
| Ziel-CO₂ | g/L | 5,0 [C] | im fertigen Bier; Richtwerte 15.6 |
| Jungbiermenge | L | Anstellmenge | gemessen beim Abfüllen |
| Restextrakt Jungbier | °P | letzte Messung der Hauptgärung | 14.5 |
| Temperatur Jungbier | °C | letzte Messung, sonst 12 [C] | für Spunden/Grünschlauchen |
| Temperatur Karbonisierung | °C | höchste Gärtemperatur, sonst 12 [C] | bestimmt das schon gelöste CO₂ (15.2) |
| Abfüllart | – | 1 | 15.3 |
| Speisemenge | L | 0 | zurückbehaltene Würze (beim Anstellen abgezogen) |
| Wasser der Zuckerlösung | L | 0 | verdünnt das Bier (Art 1, 3) |
| Zucker je Liter (fest) | g/L | leer = Rechner | nur Art 2 |
| Süßkraft des Zuckers | – | 1,0 | Haushaltszucker 1,0; Traubenzucker 0,69; Fruchtzucker 1,14 [U] |
| Standard-Flaschengröße | L | 0,5 | Vorschlag der Flaschenliste |
| Flaschen | Liste (Größe, Anzahl) | leer | 15.5 |
| Abfülldatum, Beginn der Reifung | Datum | jetzt | Status „abgefüllt“ |

### 15.2 CO₂-Grundlagen [C]
- **Löslichkeit (Henry):** c(p, T) [g/L] = (1,013 + p) · e^(−10,73797 + 2617,25 / (T + 273,15)) · 10, p = Überdruck in bar. Umkehrung p(c, T) = c / (e^(…) · 10) − 1,013.
- **Rest-CO₂ nach der Gärung:** c(0, T_Karbonisierung). Maßgeblich ist die *höchste* Temperatur seit Gärende, weil das Bier bei Wärme CO₂ abgibt [Q6 S].
- **CO₂ aus Extrakt:** 0,468 g CO₂ je g vergorenem Extrakt [U]: CO₂_Vergärung(SW, TRE) = 0,468 · 10 · (SW − TRE) in g/L.
- **Noch nötiges CO₂:** N = c_Ziel − c(0, T_Karb) − CO₂_Vergärung(TRE(SW, SRE_Jungbier), TRE(SW, SRE_Ende)). Der letzte Term ist das CO₂, das der Restextrakt des Jungbiers bis zur Endvergärung noch liefert. SRE_Ende nach 14.4: ohne Schnellgärprobe geschätzt, damit ein höherer Restextrakt im Jungbier weniger Zucker bzw. Speise ergibt.
- **Zucker** [g/L Jungbier] = max(N / 0,468, 0).
- **Speise** [L je L Jungbier] = max(N / CO₂_Vergärung(SW, TRE(SW, SRE_Ende)), 0). Ist das Potenzial ≤ 0, gibt es keine Lösung (unendlich).
- **Spundungsdruck** [bar] = max(p(c_Ziel, T_Jungbier), 0).
- **Grünschlauchzeitpunkt** (Restextrakt, bei dem geschlaucht/verschlossen werden muss) = SRE aus TRE: TRE_Ende + max((c_Ziel − c(0, T_Jungbier)) / (0,468 · 10), 0), mit TRE_Ende = max(TRE(SW, SRE_Ende), 0).

### 15.3 Abfüllarten [C]
| Art | Name | Zucker/Speise | Alkohol fertig (15.4) | Verdünnung | Anzeige |
|---|---|---|---|---|---|
| 1 | Zucker in den ganzen Sud | Zucker = Zucker[g/L] · Jungbiermenge, als Lösung | A_v(SW, SRE_Ende, Zucker) | ja | Zucker gesamt, je Flasche, Konzentration der Lösung |
| 2 | Zucker je Flasche | g/L = fester Wert, sonst Rechner; Zucker = g/L · Jungbiermenge | wie 1 | nein | g je Flasche je Größe, Richtwert 0,5/0,33 L |
| 3 | Speise | Speise = min(nötig, vorhanden); reicht sie nicht: Rest-Zucker = Zucker_ges − Speise_vorh · CO₂_Vergärung(SW, TRE_Ende) / 0,468 | wie 1 | ja | Speise gesamt, je Flasche, Rest-Zucker |
| 4 | Spunden (rechtzeitig schlauchen) | keins | A_v(SW, SRE_Ende): ohne Schnellgärprobe aus dem Vergärungsgrad | – | Grünschlauchzeitpunkt, Spundungsdruck |
| 5 | Zwangskarbonisierung (Fass, CO₂-Flasche) | keins | A_v(SW, SRE_Ist) ohne Zuwachs | – | Druck der CO₂-Flasche = p(c_Ziel, T) |
| 6 | Spunden mit Zuckerausgleich | Liegt SRE_Jungbier (auf 0,1 °P gerundet) unter dem Grünschlauchzeitpunkt: Zucker = Zucker(c_Ziel, SW, SRE_Ende, SRE_Jungbier, T_Jungbier) · Jungbiermenge, sonst 0 | wie 4, mit Zucker | nein | Hinweis „zu spät geschlaucht – x g Zucker ausgleichen“ |

- **Ohne Auswahl** (Altbestand) wird abgeleitet: „spunden“ markiert ⇒ 4, Speisemenge > 0 ⇒ 3, sonst 1. Gerechnet wird dann wie bisher: Zucker = Zucker_ges abzüglich Speise, kein Zucker bei Spunden.
- **Süßkraft:** Die angezeigte Zuckermenge (Art 1, 3) ist Zucker / Süßkraft [C, fachlich U: Glukose-Monohydrat bräuchte eher × 1,1, siehe 15.8].
- **Hinweise der App:**
  - Art 4 ohne Schnellgärprobe: „Nur aus dem Vergärungsgrad geschätzt – Schnellgärprobe empfohlen“.
  - Arten 1, 2, 3 (und ohne Auswahl) ohne Schnellgärprobe: „Endvergärung aus dem Vergärungsgrad geschätzt (x °P). Für eine genaue Zuckermenge eine Schnellgärprobe messen.“
  - Liegt der Restextrakt des Jungbiers unter dem Grünschlauchzeitpunkt, wird das Ziel-CO₂ nicht erreicht: Hinweis und Angebot von Art 6.
- **Prüfungen beim Abfüllen:**
  - Nicht alle Gärzutaten zugegeben/entnommen ⇒ Rückfrage.
  - Mit Schnellgärprobe: Jungbier über dem Grünschlauchzeitpunkt ⇒ Rückfrage „Grünschlauchzeitpunkt nicht erreicht“; Jungbier unter der Schnellgärprobe ⇒ Rückfrage.
  - Danach Status „abgefüllt“ mit Abfülldatum und Beginn der Reifung.

### 15.4 Mengen und Alkohol des fertigen Biers [C]
- **Abgefüllte Menge** = Jungbiermenge + Wasser der Zuckerlösung (nicht bei Spunden).
- **Alkohol fertig:** A = A_v(SW, SRE, A_Zucker) / (1 + V_Wasser / V_Jungbier) mit:
  - A_Zucker = 0,488 · Zucker[g] / V_Jungbier / 10 (Alkohol aus Zucker, wird zu A_w addiert; Einheitenmischung w/v zu w/w, Fehler ≈ 1 % relativ [A]).
  - Verdünnung V_Wasser nur bei Zucker > 0 und Art 1 oder 3.
  - SRE = SRE_Ende (14.4: Schnellgärprobe, sonst geschätzt) für die Arten 1, 2, 3, 4, 6 und ohne Auswahl; Art 5 (Zwangskarbonisierung) SRE_Ist ohne Zuwachs.
- **Reifezeit:** Wochen seit Beginn der Reifung (sonst Abfülldatum): ⌊Tage / 7⌋ + 1.

### 15.5 Flaschen
- Liste je Sud aus Größe [L] und Anzahl, z. B. 40 × 0,5 L, 12 × 0,33 L. Leer = Anzahl aus abgefüllter Menge / Standard-Flaschengröße.
- **Vorschlag:** eine Zeile mit der Standardgröße, Anzahl = ⌊abgefüllte Menge / Größe⌋.
- **Weitere Größe:** erste noch nicht verwendete aus (Standard, 0,5, 0,33, 0,75, 1,0, 0,25, 2,0), Anzahl = ⌊nicht verteilte Menge / Größe⌋.
- Anzeige je Zeile: Menge = Größe · Anzahl; Zucker je Flasche = Zucker[g/L] · Größe; Speise je Flasche [mL] = Speise_gesamt[mL] / V_Jungbier · Größe.
- Summe: Anzahl, Liter; Rest = abgefüllte Menge − Liter („noch nicht verteilt“ bzw. „mehr als abgefüllt“).
- Speicherformat (für Austausch): „Größe:Anzahl;…“ mit Punkt als Dezimaltrennzeichen, z. B. „0.5:40;0.33:12“; ungültige Teile werden übergangen.
- Kopieren eines Suds übernimmt die Flaschen nicht, Teilen auch nicht.

### 15.6 Richtwerte Ziel-CO₂ [S]
1 Vol. CO₂ ≈ 1,96 g/L.

| Bierart | g/L | Vol. |
|---|---|---|
| Britische Ales (Bitter, Mild) | 2,9 – 3,9 | 1,5 – 2,0 |
| Porter, Stout | 3,3 – 4,5 | 1,7 – 2,3 |
| Belgische Ales | 3,7 – 4,7 | 1,9 – 2,4 |
| Amerikanische Ales, Lager, Pils | 4,3 – 5,3 | 2,2 – 2,7 |
| Frucht-Lambic | 5,9 – 8,8 | 3,0 – 4,5 |
| Deutsches Weizenbier | 6,5 – 8,8 | 3,3 – 4,5 |

### 15.7 Prüfwerte
Gemeinsame Eingabe, wenn nicht anders genannt: SW 12 °P, SRE_Ende = SRE_Jungbier = 2,5 °P, Ziel-CO₂ 5 g/L, T = 20 °C, Jungbier 20 L.

| Nr | Fall | Erwartung |
|---|---|---|
| A1 | Zucker je Liter | 7,14 g/L (142,8 g gesamt) |
| A1b | Jungbier noch 3,0 °P (vergärt bis 2,5) | nötiges CO₂ 1,43 g/L ⇒ 3,05 g/L Zucker |
| A2 | Speise je Liter | 91,8 mL/L (1,84 L gesamt) |
| A3 | Grünschlauchzeitpunkt bei 20 / 12 °C | 3,37 / 3,25 °P |
| A4 | Spundungsdruck 5 g/L bei 20 / 12 °C; 7 g/L bei 20 °C | 2,04 / 1,37 / 3,26 bar |
| A5 | Alkohol fertig mit 7,14 g/L Zucker, ohne Verdünnung | 5,59 %vol (Jungbier 5,14) |
| A6 | wie A5, 0,5 L Wasser in der Zuckerlösung | 5,45 %vol |
| A7 | Art 3, nur 1,0 L Speise vorhanden | Rest-Zucker 65,0 g |
| A8 | Art 6, Jungbier 2,6 °P (unter 3,37) | 126,4 g Zucker |

### 15.8 Offene Punkte
- **Speise einheitlich mit TRE:** Das Referenzprogramm rechnete den Rest-Zucker bei zu wenig Speise (Art 3) bis 2026-12-06 mit SRE statt TRE und überschätzte so die vorhandene Speise (A7: 47,8 statt 65,0 g). Behoben; Speisebedarf und Rest-Zucker nutzen beide TRE.
- Konstanten 0,468 g CO₂/g und 0,488 g Alkohol/g: Herkunft [U]. Stöchiometrisch: Saccharose 0,515/0,538, Glukose 0,489/0,511, Glukose-Monohydrat 0,444/0,465 [A].
- Süßkraft als Divisor der Zuckermenge ist fachlich fragwürdig. Für die Karbonisierung zählt der vergärbare Zucker je Gramm, nicht die Süße. Besser wäre ein Faktor „vergärbarer Anteil“ je Zuckerart, z. B. Traubenzucker-Monohydrat ≈ 0,91 [A, U].
- Standard-Ziel-CO₂ 5 g/L stammt aus dem Referenzprogramm, ohne Quelle [U]. Herkunft der Refraktometerformel „Standard“ [U].
