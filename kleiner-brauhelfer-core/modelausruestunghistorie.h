#ifndef MODELAUSRUESTUNGHISTORIE_H
#define MODELAUSRUESTUNGHISTORIE_H

#include "kleiner-brauhelfer-core_global.h"
#include "sqltablemodel.h"

class Brauhelfer;

// Kalibrierverlauf der Brauanlagen (Tabelle ab DB-Version 2010, ext-s07; Modell ab ext-s14).
// Eine Zeile je Uebernahme eines Kalibrierwerts: Anlage (Name), Zeitpunkt, Parameter
// (Kalibrierung::Parameter), alter und neuer Wert, Anzahl verwendeter Sude, Methode.
class LIB_EXPORT ModelAusruestungHistorie : public SqlTableModel
{
    Q_OBJECT

public:

    enum Column
    {
        ColID,
        ColAnlage,
        ColDatum,
        ColParameter,
        ColWertAlt,
        ColWertNeu,
        ColAnzahlSude,
        ColMethode,
        ColBemerkung,
        // virtual
        ColDeleted,
        // number of columns
        NumCols
    };
    Q_ENUM(Column)

public:
    ModelAusruestungHistorie(Brauhelfer* bh, const QSqlDatabase &db = QSqlDatabase());
    QVariant dataExt(const QModelIndex &index) const Q_DECL_OVERRIDE;
    bool setDataExt(const QModelIndex &index, const QVariant &value) Q_DECL_OVERRIDE;

    // Eintrag anlegen (Zeitpunkt = jetzt)
    int eintragen(const QString &anlage, int parameter, const QVariant &wertAlt, const QVariant &wertNeu,
                  int anzahlSude, int methode, const QString &bemerkung = QString());
    // Name der Anlage in allen Eintraegen aendern bzw. Eintraege einer Anlage entfernen
    // Parameter Hefe-Vergaerungsgrad (5) bezieht sich auf eine Hefe, alle anderen auf eine Anlage
    static bool istHefeParameter(int parameter);
    void umbenennen(const QVariant &alt, const QVariant &neu, bool hefe);
    void anlageUmbenennen(const QVariant &alt, const QVariant &neu) { umbenennen(alt, neu, false); }
    void anlageEntfernen(const QVariant &anlage);

private:
    Brauhelfer* bh;
};

#endif // MODELAUSRUESTUNGHISTORIE_H
