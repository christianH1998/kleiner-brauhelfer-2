#ifndef PLAUSIBEL_H
#define PLAUSIBEL_H

#include <QStringList>
#include <QVariant>
#include "plausibilitaet.h"

class QWidget;
class SudObject;

// GUI-Seite der Plausibilitaetspruefung (ext-s18b): Rueckfrage "Übernehmen" / "Korrigieren"
// (Vorgabe Korrigieren, damit ein versehentliches Enter den Tippfehler nicht uebernimmt).
namespace Plausibel
{
    // true = Wert(e) uebernehmen; leere Liste = nichts zu fragen
    bool bestaetigen(QWidget *parent, const QStringList &zeilen);
    bool bestaetigen(QWidget *parent, const Plausibilitaet::Bereich &b, double wert, const QString &name,
                     const QVariant &soll = QVariant());
    // groesstes Gefaess der Anlage des Suds in L (0 = unbekannt)
    double maxVolumen(const SudObject *sud);
    // Beschriftung eines Eingabefelds (Buddy-Label, Label links im Layout, Tooltip)
    QString feldName(const QWidget *feld);
}

#endif // PLAUSIBEL_H
