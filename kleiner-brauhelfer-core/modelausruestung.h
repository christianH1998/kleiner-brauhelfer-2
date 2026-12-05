#ifndef MODELAUSRUESTUNG_H
#define MODELAUSRUESTUNG_H

#include "kleiner-brauhelfer-core_global.h"
#include "sqltablemodel.h"

class Brauhelfer;

class LIB_EXPORT ModelAusruestung : public SqlTableModel
{
    Q_OBJECT

public:

    enum Column
    {
        ColID,
        ColName,
        ColTyp,
        ColSudhausausbeute,
        ColVerdampfungsrate,
        ColKorrekturWasser,
        ColKorrekturFarbe,
        ColKorrekturMenge,
        ColMaischebottich_Hoehe,
        ColMaischebottich_Durchmesser,
        ColMaischebottich_MaxFuellhoehe,
        ColSudpfanne_Hoehe,
        ColSudpfanne_Durchmesser,
        ColSudpfanne_MaxFuellhoehe,
        ColKosten,
        ColBemerkung,
        // DB-Version 2010 (ext-s07)
        ColTreberaufnahme,
        // DB-Version 2011 (ext-s11)
        ColWhirlpoolFaktor,
        // DB-Version 2013 (ext-s14b)
        ColHeizleistung,
        // DB-Version 2014 (ext-s18a)
        ColVerfahren,
        ColKuehlart,
        ColFuellgradGaerung,
        ColFuellgradUmfuellen,
        ColKurzbeschreibung,
        // virtual
        ColDeleted,
        ColMaischebottich_Volumen,
        ColMaischebottich_MaxFuellvolumen,
        ColSudpfanne_Volumen,
        ColSudpfanne_MaxFuellvolumen,
        ColVermoegen,
        ColAnzahlSude,
        ColAnzahlGebrauteSude,
        // number of columns
        NumCols
    };
    Q_ENUM(Column)

    // Brauverfahren der Anlage (ext-s18a)
    enum class Verfahren
    {
        MaischtopfLaeuterbottich = 0,   // bisheriger Ablauf
        EinTopfLaeutereinsatz = 1,      // Topf mit Laeuterhexe/Senkboden, Laeuterwuerze in Zwischenbehaelter
        DreiGefaess = 2,                // Nachgusskessel, Maischbottich, Sudpfanne
        BIAB = 3,                       // Maischebeutel
        AllInOne = 4                    // Malzrohr-Anlage
    };
    Q_ENUM(Verfahren)

    // Kuehlart der Anlage (ext-s18a)
    enum class Kuehlart
    {
        Tauchkuehler = 0,               // bisheriger Ablauf
        Durchlaufkuehler = 1,           // Gegenstrom/Platte
        Wasserbad = 2,
        OhneKuehler = 3                 // No-Chill im Behaelter
    };
    Q_ENUM(Kuehlart)

    static QString verfahrenText(int verfahren);
    static QString kuehlartText(int kuehlart);

public:

    ModelAusruestung(Brauhelfer* bh, const QSqlDatabase &db = QSqlDatabase());
    QVariant dataExt(const QModelIndex &index) const Q_DECL_OVERRIDE;
    bool setDataExt(const QModelIndex &index, const QVariant &value) Q_DECL_OVERRIDE;
    bool removeRows(int row, int count = 1, const QModelIndex &parent = QModelIndex()) Q_DECL_OVERRIDE;
    void defaultValues(QMap<int, QVariant> &values) const Q_DECL_OVERRIDE;

private:
    Brauhelfer* bh;
};

#endif // MODELAUSRUESTUNG_H
