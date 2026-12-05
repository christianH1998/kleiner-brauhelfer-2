// clazy:excludeall=skipped-base-method
#include "modelsudgeraete.h"
#include "brauhelfer.h"

ModelSudGeraete::ModelSudGeraete(Brauhelfer* bh, const QSqlDatabase &db) :
    SqlTableModel(bh, db)
{
}

void ModelSudGeraete::defaultValues(QMap<int, QVariant> &values) const
{
    if (!values.contains(ColID))
        values[ColID] = getNextId();
    if (!values.contains(ColEinsatz))
        values[ColEinsatz] = 0;
    if (!values.contains(ColAnzahl))
        values[ColAnzahl] = 1;
}
