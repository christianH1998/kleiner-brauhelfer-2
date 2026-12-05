#ifndef ETIKETTENBOGEN_H
#define ETIKETTENBOGEN_H

#include "kleiner-brauhelfer-core_global.h"
#include <QList>
#include <QPointF>
#include <QSizeF>
#include <QString>
#include <QStringList>

// Etikettenbogen (ext-s19a): Raster vorgestanzter Etiketten auf einem Blatt. Alle Masse in mm,
// Positionen ab der linken oberen Papierkante (unabhaengig von den Druckerrändern).
// Zellen werden zeilenweise gezaehlt: Index 0 = Zeile 1, Spalte 1; Index spalten = Zeile 2, Spalte 1.
class LIB_EXPORT Etikettenbogen
{
public:
    QString name;
    double papierBreite = 210.0;
    double papierHoehe = 297.0;
    double breite = 70.0;       // Etikett
    double hoehe = 36.0;
    int spalten = 3;
    int zeilen = 8;
    double randOben = 4.5;
    double randLinks = 0.0;
    double abstandHor = 0.0;    // Abstand zwischen zwei Etiketten (Rasterabstand - Breite)
    double abstandVert = 0.0;
    bool eigen = false;         // vom Anwender angelegt (sonst mitgeliefert, nicht aenderbar)

    int proBogen() const { return qMax(0, spalten) * qMax(0, zeilen); }
    // linke obere Ecke der Zelle index (0 .. proBogen-1) in mm
    QPointF position(int index) const;
    QSizeF groesse() const { return QSizeF(breite, hoehe); }
    // Zeile/Spalte (1-basiert) <-> Index (0-basiert)
    int index(int zeile, int spalte) const;
    int zeile(int index) const;
    int spalte(int index) const;
    // rechter/unterer Rand, der sich aus dem Raster ergibt (negativ = Raster passt nicht aufs Papier)
    double randRechts() const;
    double randUnten() const;
    bool gueltig() const;
    // Hinweise: Raster passt nicht, Rand unter druckbarem Bereich (mindestRand mm)
    QStringList warnungen(double mindestRand = 4.0) const;
    // Seiten fuer anzahl Etiketten ab Startindex
    int seiten(int anzahl, int start) const;

    QString beschreibung() const;   // "A4 · 70 × 36 mm · 3 × 8 = 24"

    static QList<Etikettenbogen> mitgeliefert();
    // eigene Boegen als JSON-Text (Ablage in den Einstellungen)
    static QList<Etikettenbogen> ausJson(const QString &json);
    static QString zuJson(const QList<Etikettenbogen> &liste);
};

#endif // ETIKETTENBOGEN_H
