// clazy:excludeall=skipped-base-method
#include "modelausruestunghistorie.h"
#include "brauhelfer.h"
#include <QDateTime>

ModelAusruestungHistorie::ModelAusruestungHistorie(Brauhelfer* bh, const QSqlDatabase &db) :
    SqlTableModel(bh, db),
    bh(bh)
{
}

QVariant ModelAusruestungHistorie::dataExt(const QModelIndex &idx) const
{
    switch(idx.column())
    {
    case ColDatum:
        return QDateTime::fromString(QSqlTableModel::data(idx).toString(), Qt::ISODate);
    default:
        return QVariant();
    }
}

bool ModelAusruestungHistorie::setDataExt(const QModelIndex &idx, const QVariant &value)
{
    switch(idx.column())
    {
    case ColDatum:
        return QSqlTableModel::setData(idx, value.toDateTime().toString(Qt::ISODate));
    default:
        return false;
    }
}

int ModelAusruestungHistorie::eintragen(const QString &anlage, int parameter, const QVariant &wertAlt, const QVariant &wertNeu,
                                        int anzahlSude, int methode, const QString &bemerkung)
{
    QMap<int, QVariant> values({{ColAnlage, anlage},
                                {ColDatum, QDateTime::currentDateTime()},
                                {ColParameter, parameter},
                                {ColWertAlt, wertAlt},
                                {ColWertNeu, wertNeu},
                                {ColAnzahlSude, anzahlSude},
                                {ColMethode, methode},
                                {ColBemerkung, bemerkung}});
    return append(values);
}

bool ModelAusruestungHistorie::istHefeParameter(int parameter)
{
    return parameter == 5;
}

void ModelAusruestungHistorie::umbenennen(const QVariant &alt, const QVariant &neu, bool hefe)
{
    for (int row = 0; row < rowCount(); ++row)
        if (data(row, ColAnlage) == alt && istHefeParameter(data(row, ColParameter).toInt()) == hefe)
            setData(row, ColAnlage, neu);
}

void ModelAusruestungHistorie::anlageEntfernen(const QVariant &anlage)
{
    for (int row = rowCount() - 1; row >= 0; --row)
        if (data(row, ColAnlage) == anlage && !data(row, ColDeleted).toBool() && !istHefeParameter(data(row, ColParameter).toInt()))
            removeRows(row);
}
