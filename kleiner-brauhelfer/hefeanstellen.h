#ifndef HEFEANSTELLEN_H
#define HEFEANSTELLEN_H

#include <QString>
#include <QList>
#include "brauhelfer.h"

class QWidget;
class SudObject;

// ext-s21: Hefe zum Anstellen waehlen (Reiter Braudaten und Braumodus). Es sind dieselben Daten
// wie die Hefegaben im Rezept: Anstell-Hefen = Hefegaben mit dem kleinsten Anstelltag
// (ModelHefegaben::anstellZeilen). Die Art (Trocken/Fluessig) wird nicht gespeichert, sondern
// aus der gewaehlten Hefe abgeleitet.
namespace HefeAnstellen
{
    // Zeilen der Anstell-Hefen in Brauhelfer::modelHefegaben()
    QList<int> zeilen(SudObject *sud);
    // Typ einer Hefe aus den Rohstoffen (Unbekannt, wenn nicht vorhanden)
    Brauhelfer::HefeTyp typ(SudObject *sud, const QString &hefe);
    // Art der (ersten) Anstell-Hefe: Trocken oder Fluessig (unbekannt zaehlt als Fluessig)
    Brauhelfer::HefeTyp art(SudObject *sud);
    // empfohlene Anzahl (Paeckchen/Packungen) fuer die Anstellmenge, 0 = unbekannt
    int empfohleneAnzahl(SudObject *sud, const QString &hefe);
    // Auswahl einer Hefe (Typfilter Trocken/Fluessig, Unbekannt = ohne Filter). Ersetzt die erste
    // Anstell-Hefe bzw. legt eine an (empfohlene Anzahl, mind. 1). Trockenhefe setzt die
    // Startermenge auf 0. Ein Undo-Schritt (ausser dem Anlegen einer neuen Hefegabe, wie im Rezept).
    // Danach die Frage nach dem Vergaerungsgrad. true, wenn etwas gewaehlt wurde.
    bool hefeWaehlen(QWidget *parent, SudObject *sud, Brauhelfer::HefeTyp filter);
    void setAnzahl(SudObject *sud, int anzahl);
    // Anstelltag (Tage nach dem Brautag) aller Anstell-Hefen, ein Undo-Schritt
    void setAnstelltag(SudObject *sud, int tage);
    // ext-s14b (aus TabRezept): Vergaerungsgrad der Hefe uebernehmen (eigene Sude vor Hersteller)
    void vergaerungsgradUebernehmen(QWidget *parent, SudObject *sud, const QString &hefe);
}

#endif // HEFEANSTELLEN_H
