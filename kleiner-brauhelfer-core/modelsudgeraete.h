#ifndef MODELSUDGERAETE_H
#define MODELSUDGERAETE_H

#include "kleiner-brauhelfer-core_global.h"
#include "sqltablemodel.h"

class Brauhelfer;

// Am Brautag eingesetzte Geraete eines Suds (Tabelle ab DB-Version 2014, ext-s18a).
// Eine Zeile je Geraet: Brauschritte (Bitmaske wie ModelGeraete::Einsatz) und eingesetzte Anzahl.
// Keine Zeilen = Standard-Einsatz der Geraete der Anlage. Bezug auf das Geraet per ID (lokal,
// nicht Teil des Sud-Exports).
class LIB_EXPORT ModelSudGeraete : public SqlTableModel
{
    Q_OBJECT

public:

    enum Column
    {
        ColID,
        ColSudID,
        ColGeraetID,
        ColEinsatz,
        ColAnzahl,
        // virtual
        ColDeleted,
        // number of columns
        NumCols
    };
    Q_ENUM(Column)

public:

    ModelSudGeraete(Brauhelfer* bh, const QSqlDatabase &db = QSqlDatabase());
    void defaultValues(QMap<int, QVariant> &values) const Q_DECL_OVERRIDE;
};

#endif // MODELSUDGERAETE_H
