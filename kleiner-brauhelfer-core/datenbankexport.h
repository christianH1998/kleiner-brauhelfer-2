#ifndef DATENBANKEXPORT_H
#define DATENBANKEXPORT_H

#include "kleiner-brauhelfer-core_global.h"
#include <QCoreApplication>
#include <QString>
#include <QStringList>

// Export ins alte Datenbankformat 2009 (ext-s17): Kopie der gespeicherten Datenbank, aus der alle
// Erweiterungen ab Version 2010 entfernt werden (angehaengte Spalten, Tabellen Messwerte und
// AusruestungHistorie), damit das Original-Programm 2.6.5 sie oeffnen kann. Die Quelle bleibt
// unveraendert. Hopfen-Berechnungsart 2 ("IBU berechnet") wird zu -1 ("Keine").
class LIB_EXPORT DatenbankExport
{
    Q_DECLARE_TR_FUNCTIONS(DatenbankExport)

public:
    // Ab Version 2010 angehaengte Spalten (Tabelle, Spalte) in Migrationsreihenfolge
    static QList<QPair<QString, QString>> neueSpalten();
    static QStringList neueTabellen();

    // Was beim Export verloren geht bzw. geaendert wird (aus der gespeicherten Datei, mit Anzahlen)
    static QStringList verluste(const QString &quelle, QString *fehler = nullptr);

    // Kopie im Format 2009 nach ziel schreiben (ziel wird ueberschrieben). false + fehler bei Problemen;
    // dann wird keine (halbe) Zieldatei hinterlassen.
    static bool version2009(const QString &quelle, const QString &ziel, QString *fehler = nullptr);
};

#endif // DATENBANKEXPORT_H
