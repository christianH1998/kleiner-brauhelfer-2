#ifndef BRAUVORBEREITUNG_H
#define BRAUVORBEREITUNG_H

#include "kleiner-brauhelfer-core_global.h"
#include <QCoreApplication>
#include <QList>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QDateTime>
#include "biercalc.h"

class Brauhelfer;

// Startseite des Braumodus (ext-s18b): Geraete je Brauschritt, Behaelterzahl, Warnungen, Checkliste.
// Reine Rechen-/Datenlogik ohne GUI (Konzept konzept-vorbereitung-ausruestung.md, Abschnitt 3.2).
class LIB_EXPORT Brauvorbereitung
{
    Q_DECLARE_TR_FUNCTIONS(Brauvorbereitung)

public:
    // Geplanter Einsatz eines Geraets an diesem Brautag
    struct Zuordnung
    {
        QVariant geraetId;
        QString name;
        int art = 0;
        int vorhanden = 1;      // Anzahl in der Stueckliste
        int anzahl = 1;         // Anzahl, die eingesetzt/vorbereitet wird (0 = nicht verwendet)
        int einsatz = 0;        // Bitmaske ModelGeraete::Einsatz*
        double volumen = 0.0;   // L (Behaelter; aus den Massen, wenn leer)
        double maxTemperatur = 0.0; // °C, 0 = unkritisch
        double leistung = 0.0;  // kW je Geraet
        double wirkungsgrad = 0.0; // % (Heizquellen; 0 = Vorschlag der Art)
        int material = 0;
        double durchmesser = 0.0; // cm, mittlerer Innendurchmesser (0 = aus Volumen geschaetzt)
        double reinigung = 0.0; // min
        bool desinfizieren = false;
    };

    // Behaelterbedarf einer Rolle (Gaerung bzw. Zwischenbehaelter beim Laeutern)
    struct Bedarf
    {
        bool relevant = false;
        double menge = 0.0;     // L Wuerze
        double fuellgrad = 0.0; // %
        int benoetigt = 0;      // Behaelter gesamt
        int verfuegbar = 0;     // eingeplante Behaelter dieser Rolle (Anzahl "einsetzen")
        int vorhanden = 0;      // vorhandene Behaelter dieser Rolle (Stueckliste)
        QString text;           // Begruendung, z. B. "22,5 L Anstellwürze ⇒ 1 × Gäreimer 30 L (je ≤ 24,0 L bei 80 %)"
    };

    // Punkt der Checkliste "vor Schritt 1"
    struct Punkt
    {
        QString text;
        int nebenaufgabe = -1;  // Nebenaufgabe k des Braumodus, die damit erledigt ist (-1 = eigener Punkt)
    };

    // Zeile der Brauanlage des Suds in ModelAusruestung (-1 = keine)
    static int anlageZeile(Brauhelfer *bh, int sudRow);

    // Geraete der Anlage mit Einsatz/Anzahl: aus SudGeraete, wenn fuer den Sud gespeichert und
    // gleiche Anlage, sonst Vorschlag aus dem Standard-Einsatz; Behaelterzahl nach Bedarf
    static QList<Zuordnung> zuordnung(Brauhelfer *bh, int sudRow, int anlageRow, bool *ausSud = nullptr);
    static QList<Zuordnung> vorschlag(Brauhelfer *bh, int sudRow, int anlageRow);

    // Anzahl der Behaelter mit Einsatz Gaerung/Zwischenbehaelter nach Bedarf setzen (hoechstens vorhanden)
    static void behaelterAnpassen(QList<Zuordnung> &z, Brauhelfer *bh, int sudRow, int anlageRow);

    static Bedarf bedarfGaerung(const QList<Zuordnung> &z, Brauhelfer *bh, int sudRow, int anlageRow);
    static Bedarf bedarfZwischen(const QList<Zuordnung> &z, Brauhelfer *bh, int sudRow, int anlageRow);

    // Warnungen: zu wenig Behaelter, Hitzefestigkeit, Topf zu voll, fehlende Geraete
    static QStringList warnungen(const QList<Zuordnung> &z, Brauhelfer *bh, int sudRow, int anlageRow,
                                 double nachgussTemperatur);

    static QList<Punkt> checkliste(const QList<Zuordnung> &z, Brauhelfer *bh, int sudRow, int anlageRow);

    // In SudGeraete speichern (ersetzt die Eintraege des Suds)
    static void speichern(const QList<Zuordnung> &z, Brauhelfer *bh, const QVariant &sudId);

    // Abgehakte eigene Checklistenpunkte (Messwerte SchrittVorbereitung + n, Bemerkung = Text)
    static int punktZeile(Brauhelfer *bh, const QVariant &sudId, const QString &text);
    static int freierPunktCode(Brauhelfer *bh, const QVariant &sudId);

    // Temperatur der Wuerze beim Ausschlagen in die Gaerbehaelter (ohne Kuehler: Whirlpool-Ende)
    static double ausschlagTemperatur(Brauhelfer *bh, int sudRow, int anlageRow);

    // ---- Rechnungen ext-s18c (Konzept 4.1-4.4, 8) ----

    // Effektive Heizleistung der eingeplanten Heizquellen eines Brauschritts [kW]:
    // Σ Anzahl · Leistung · Wirkungsgrad · K (K = Kalibrierfaktor der Anlage, Standard 1).
    // anzahlAn: optional eingeschaltete Anzahl je Zuordnungsindex (Heizquellen-Schalter)
    static double leistungEffektiv(const QList<Zuordnung> &z, int einsatzBit, double faktorK = 1.0,
                                   const QList<int> *anzahlAn = nullptr);

    // Heizquellen-Schalter im Braumodus (Konzept 3.3): Protokoll-Code SchrittHeizquelle + GeraetID,
    // Zwischenwert = eingeschaltete Anzahl ab dem Zeitstempel
    static int schalterCode(const Zuordnung &e);
    // Vorschlag je Zuordnungsindex: eingeplante Anzahl der Heizquellen mit diesem Einsatz, sonst 0
    static QList<int> schalterVorschlag(const QList<Zuordnung> &z, int einsatzBit);
    // Stand zum Zeitpunkt bis aus dem Protokoll; Heizquellen ohne Eintrag: standard
    static QList<int> schalterStand(const QList<Zuordnung> &z, Brauhelfer *bh, const QVariant &sudId,
                                    const QDateTime &bis, const QList<int> &standard);
    // "Gasbrenner + 2 × Tauchsieder 1,5 kW" (leer = keine)
    static QString schalterText(const QList<Zuordnung> &z, const QList<int> &anzahlAn);
    // Empfehlung zum Halten des Kochens (Konzept 3.3/4.2): benoetigte Leistung und kleinste Kombination
    static QString kochenEmpfehlung(const QList<Zuordnung> &z, Brauhelfer *bh, int sudRow, int anlageRow, double *kWNoetig = nullptr);

    // Kalibrierfaktor K der Heizquellen der Anlage (Kalibrierung, Standard 1)
    static double faktorK(Brauhelfer *bh, int anlageRow);
    // Faktor K eines gebrauten Suds aus den Aufheizabschnitten Hauptguss und Kochen (Konzept 9):
    // gemessene effektive Leistung (Verlustmodell) / nominelle effektive Leistung der eingeschalteten Quellen.
    // geschaltet = Schalterstellung protokolliert (sonst Plan als Annahme); 0 = nicht bestimmbar
    static double heizfaktorSud(Brauhelfer *bh, int sudRow, bool *geschaltet = nullptr);

    // Gefaess fuer die Waermemodelle
    static BierCalc::Gefaess topf(Brauhelfer *bh, int anlageRow, double volumen, bool deckel);
    static BierCalc::Gefaess behaelter(const Zuordnung &e, double fuellung, bool deckel);

    // Ohne Kuehler: Minuten, die die Wuerze nach der Whirlpoolruhe noch offen im Topf stehen muss,
    // damit sie unter maxTemperatur faellt (0 = nicht noetig, -1 = nicht erreichbar)
    static double ruheBisHitzefest(Brauhelfer *bh, int sudRow, int anlageRow, double maxTemperatur);

    // DMS-Potential der Wuerze aus der Schuettung [µg/L] (SMM aus der Malzfarbe)
    static double dmsPotential(Brauhelfer *bh, int sudRow);

    // DMS-Schaetzung fuer den Sud mit der Zuordnung; kochdauer < 0 = aus dem Rezept,
    // deckelAb NaN = Behaelter sofort zu
    static BierCalc::DmsErgebnis dmsSchaetzung(const QList<Zuordnung> &z, Brauhelfer *bh, int sudRow, int anlageRow,
                                               double deckelAb = std::numeric_limits<double>::quiet_NaN(),
                                               double kochdauer = -1.0);
    // Ampel: 0 gruen (< 25 µg/L im Bier, Mittelwert), 1 gelb (25-45), 2 rot (> 45)
    static int dmsAmpel(const BierCalc::DmsErgebnis &r);
    // "Bottich offen bis °C" aus dem Protokoll (Schritt Kuehlen, GroesseDeckelAb); NaN = sofort zu
    static double deckelAb(Brauhelfer *bh, const QVariant &sudId);
    // Text der DMS-Schaetzung mit Vorschlaegen (gelb/rot): "≈ 20–35 µg/L im Bier …"
    static QString dmsText(const QList<Zuordnung> &z, Brauhelfer *bh, int sudRow, int anlageRow, int *ampel = nullptr,
                           QStringList *vorschlaege = nullptr);
};

#endif // BRAUVORBEREITUNG_H
