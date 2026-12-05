#ifndef KALIBRIERUNG_H
#define KALIBRIERUNG_H

#include "kleiner-brauhelfer-core_global.h"
#include <QString>
#include <QDate>
#include <QVariant>
#include <QVector>

class Brauhelfer;

// Kalibrierung der Brauanlage aus gebrauten Suden (ext-s14).
// Je Sud ein Wert der Kenngroesse; gueltig, wenn > 0, im Plausibilitaetsbereich und Sud nicht
// "Ausbeute ignorieren". "Gemessen" = Pflichtmessungen im Brauprotokoll vorhanden, sonst
// Altbestand (ungeprueft, wie bisher einbezogen, abschaltbar). Verwendet werden die letzten N
// verwendbaren Sude (nach Braudatum); Ausreisser = |x - Median| > k * 1,4826 * MAD (ab 3 Werten),
// sie zaehlen nicht mit. Ergebnis = Median bzw. Mittelwert der uebrigen.
class LIB_EXPORT Kalibrierung
{
public:
    // Kodierung wie Spalte AusruestungHistorie.Parameter
    enum Parameter
    {
        Ausbeute = 1,       // effektive Ausbeute (Anstellwuerze) in %
        Verdampfung = 2,    // Verdampfungsrate in L/h
        Treberaufnahme = 3, // L/kg Schuettung
        Heizleistung = 4,   // effektive Heizleistung beim Aufheizen zum Kochen in kW (ext-s14b)
        HefeVergaerungsgrad = 5, // scheinbarer Vergaerungsgrad je Hefe in % (ext-s14b; "Anlage" = Hefename)
        Heizfaktor = 6          // Faktor K der Heizquellen (ext-s18c): gemessene / nominelle effektive Leistung;
                                // keine Spalte der Anlage, der neueste Historien-Eintrag gilt
    };

    // Kodierung wie Spalte AusruestungHistorie.Methode
    enum Methode
    {
        Manuell = 0,
        Median = 1,
        Mittelwert = 2,
        Wiederhergestellt = 3
    };

    enum Status
    {
        Verwendet,
        Ausreisser,
        Ungueltig,
        Ignoriert,
        OhneMesswerte,  // Altbestand, aber "nur Sude mit Messwerten"
        Aelter          // jenseits der letzten N
    };

    struct Eintrag
    {
        int sudRow = -1;
        QVariant sudId;
        QString sudname;
        QDate braudatum;
        double wert = 0.0;
        bool gemessen = false;
        bool schuettungGemessen = false;
        Status status = Ungueltig;
        QString grund;
    };

    struct Ergebnis
    {
        double wert = 0.0;      // Kalibrierwert (0 = keine Daten)
        int anzahl = 0;         // verwendete Sude
        int ausreisser = 0;
        int altbestand = 0;     // davon ohne Messwerte
        double median = 0.0;
        double mittelwert = 0.0;
        double mad = 0.0;       // normierte MAD (1,4826 * MAD)
        int verfuegbar = 0;     // verwendbare Sude insgesamt (Obergrenze fuer N)
        QVector<Eintrag> eintraege;
    };

    static constexpr double AusreisserK = 3.0;

    // anlage = Name der Anlage, bei HefeVergaerungsgrad Name der Hefe (Sude mit genau dieser einen Hefe)
    static Ergebnis berechne(const Brauhelfer* bh, const QString &anlage, Parameter parameter, Methode methode,
                             int anzahlSude, bool nurGemessen);
    // Wert eines Suds; gemessen = Pflichtmessungen vorhanden; false wenn nicht bestimmbar
    static bool wertSud(const Brauhelfer* bh, int sudRow, Parameter parameter, double &wert, bool &gemessen, bool &schuettungGemessen);
    static void plausibel(Parameter parameter, double &min, double &max);
    static QString name(Parameter parameter);
    static QString einheit(Parameter parameter);
    static int dezimalstellen(Parameter parameter);
    static double median(QVector<double> werte);
    // Gueltiger Faktor K der Heizquellen einer Anlage (neuester Historien-Eintrag, sonst 1)
    static double heizfaktor(const Brauhelfer* bh, const QString &anlage);
    // Name der einzigen Hefe eines Suds (leer bei keiner oder mehreren verschiedenen Hefen)
    static QString einzigeHefe(const Brauhelfer* bh, const QVariant &sudId);
};

#endif // KALIBRIERUNG_H
