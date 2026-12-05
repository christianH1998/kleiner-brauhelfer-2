#ifndef BRAUVORBEREITUNG_H
#define BRAUVORBEREITUNG_H

#include "kleiner-brauhelfer-core_global.h"
#include <QCoreApplication>
#include <QList>
#include <QString>
#include <QStringList>
#include <QVariant>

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
};

#endif // BRAUVORBEREITUNG_H
