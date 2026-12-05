#ifndef PLAUSIBILITAET_H
#define PLAUSIBILITAET_H

#include "kleiner-brauhelfer-core_global.h"
#include <QCoreApplication>
#include <QString>
#include <QVariant>

// Plausibilitaetspruefung von Eingaben (ext-s18b, Anwender 05.12.): uebliche Wertebereiche gegen
// Tippfehler. Ausserhalb wird nur nachgefragt ("Ist der Wert wirklich richtig?"), nie gesperrt.
// Zentrale Tabelle fuer Braumodus, Brauprotokoll, Eingabefelder und Tabellen (ohne GUI).
class LIB_EXPORT Plausibilitaet
{
    Q_DECLARE_TR_FUNCTIONS(Plausibilitaet)

public:
    struct Bereich
    {
        double min = qQNaN();
        double max = qQNaN();
        QString einheit;
        int dezimalen = 1;
        // Abweichung vom Sollwert, ab der nachgefragt wird (absolut bzw. relativ, NaN = keine Pruefung)
        double abweichungAbs = qQNaN();
        double abweichungRel = qQNaN();
        bool gueltig() const { return !qIsNaN(min) || !qIsNaN(max); }
    };

    // Feste Bereiche
    static Bereich aussentemperatur();      // -30 .. 45 °C
    static Bereich temperaturHeiss();       // Wasser/Maische/Wuerze 0 .. 100 °C
    static Bereich temperaturGaerung();     // Anstellen/Gaerung/Lagerung -5 .. 40 °C
    static Bereich restextrakt();           // -2 .. 25 °P
    static Bereich druck();                 // 0 .. 6 bar
    static Bereich geraetVolumen();         // 0,5 .. 500 L
    static Bereich geraetDurchmesser();     // 5 .. 150 cm
    static Bereich geraetHoehe();           // 5 .. 200 cm
    static Bereich heizLeistung();          // 0,1 .. 20 kW
    static Bereich wirkungsgrad();          // 10 .. 100 %
    static Bereich heizleistungEffektiv();  // 0,5 .. 20 kW

    // Brauprotokoll/Braumodus: Bereich je Schritt und Groesse (ModelMesswerte).
    // maxVolumen = groesstes Gefaess der Anlage in L (0 = unbekannt, dann 500 L)
    static Bereich messwert(int schritt, int groesse, double maxVolumen = 0.0);

    // Eingabefelder des Suds (ModelSud::Col*); ungueltiger Bereich = keine Pruefung
    static Bereich sudSpalte(int col);

    // Leerer Text = plausibel, sonst eine Zeile fuer die Rueckfrage, z. B.
    // "Außentemperatur: 55,0 °C (üblich −30 … 45 °C)"
    static QString pruefe(const Bereich &b, double wert, const QString &name, const QVariant &soll = QVariant());

    // Text fuer die Rueckfrage aus einzelnen Zeilen
    static QString frageText(const QStringList &zeilen);

private:
    static Bereich bereich(double min, double max, const QString &einheit, int dezimalen = 1);
};

#endif // PLAUSIBILITAET_H
