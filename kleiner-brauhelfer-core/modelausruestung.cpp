// clazy:excludeall=skipped-base-method
#include "modelausruestung.h"
#include "brauhelfer.h"
#include <qmath.h>
#include "proxymodelsud.h"

ModelAusruestung::ModelAusruestung(Brauhelfer* bh, const QSqlDatabase &db) :
    SqlTableModel(bh, db),
    bh(bh)
{
    mVirtualField.append(QStringLiteral("Maischebottich_Volumen"));
    mVirtualField.append(QStringLiteral("Maischebottich_MaxFuellvolumen"));
    mVirtualField.append(QStringLiteral("Sudpfanne_Volumen"));
    mVirtualField.append(QStringLiteral("Sudpfanne_MaxFuellvolumen"));
    mVirtualField.append(QStringLiteral("Vermoegen"));
    mVirtualField.append(QStringLiteral("AnzahlSude"));
    mVirtualField.append(QStringLiteral("AnzahlGebrauteSude"));
}

QVariant ModelAusruestung::dataExt(const QModelIndex &idx) const
{
    switch(idx.column())
    {
    case ColMaischebottich_Volumen:
    {
        double r = data(idx.row(), ColMaischebottich_Durchmesser).toDouble() / 2;
        double h = data(idx.row(), ColMaischebottich_Hoehe).toDouble();
        return pow(r, 2) * M_PI * h / 1000;
    }
    case ColMaischebottich_MaxFuellvolumen:
    {
        double r = data(idx.row(), ColMaischebottich_Durchmesser).toDouble() / 2;
        double h = data(idx.row(), ColMaischebottich_MaxFuellhoehe).toDouble();
        return pow(r, 2) * M_PI * h / 1000;
    }
    case ColSudpfanne_Volumen:
    {
        double r = data(idx.row(), ColSudpfanne_Durchmesser).toDouble() / 2;
        double h = data(idx.row(), ColSudpfanne_Hoehe).toDouble();
        return pow(r, 2) * M_PI * h / 1000;
    }
    case ColSudpfanne_MaxFuellvolumen:
    {
        double r = data(idx.row(), ColSudpfanne_Durchmesser).toDouble() / 2;
        double h = data(idx.row(), ColSudpfanne_MaxFuellhoehe).toDouble();
        return pow(r, 2) * M_PI * h / 1000;
    }
    case ColVermoegen:
    {
        double V1 = data(idx.row(), ColMaischebottich_MaxFuellvolumen).toDouble();
        double V2 = data(idx.row(), ColSudpfanne_MaxFuellvolumen).toDouble();
        return (V1 > V2) ? V2 : V1;
    }
    case ColAnzahlSude:
    {
        ProxyModel modelSud;
        QString anlage = data(idx.row(), ColName).toString();
        QRegularExpression regExp(QStringLiteral("^%1$").arg(QRegularExpression::escape(anlage)));
        modelSud.setSourceModel(bh->modelSud());
        modelSud.setFilterKeyColumn(ModelSud::ColAnlage);
        modelSud.setFilterRegularExpression(regExp);
        return modelSud.rowCount();
    }
    case ColAnzahlGebrauteSude:
    {
        ProxyModelSud modelSud;
        QString anlage = data(idx.row(), ColName).toString();
        QRegularExpression regExp(QStringLiteral("^%1$").arg(QRegularExpression::escape(anlage)));
        modelSud.setSourceModel(bh->modelSud());
        modelSud.setFilterKeyColumn(ModelSud::ColAnlage);
        modelSud.setFilterRegularExpression(regExp);
        modelSud.setFilterStatus(ProxyModelSud::Gebraut | ProxyModelSud::Abgefuellt | ProxyModelSud::Verbraucht);
        return modelSud.rowCount();
    }
    default:
        return QVariant();
    }
}

bool ModelAusruestung::setDataExt(const QModelIndex &idx, const QVariant &value)
{
    switch(idx.column())
    {
    case ColName:
    {
        QString name = getUniqueName(idx, value);
        QVariant prevName = data(idx);
        if (QSqlTableModel::setData(idx, name))
        {
            for (int row = 0; row < bh->modelSud()->rowCount(); ++row)
            {
                QModelIndex idx2 = bh->modelSud()->index(row, ModelSud::ColAnlage);
                if (bh->modelSud()->data(idx2) == prevName)
                    bh->modelSud()->setData(idx2, name);
            }
            bh->modelAusruestungHistorie()->anlageUmbenennen(prevName, name); // ext-s14
            return true;
        }
        return false;
    }
    case ColTyp:
    {
        if (QSqlTableModel::setData(idx, value))
        {
            Brauhelfer::AnlageTyp typ = static_cast<Brauhelfer::AnlageTyp>(value.toInt());
            switch (typ)
            {
            case Brauhelfer::AnlageTyp::Standard:
                break;
            case Brauhelfer::AnlageTyp::GrainfatherG30:
                QSqlTableModel::setData(index(idx.row(), ColMaischebottich_Durchmesser), 29.5);
                QSqlTableModel::setData(index(idx.row(), ColMaischebottich_Hoehe), 52.5);
                QSqlTableModel::setData(index(idx.row(), ColMaischebottich_MaxFuellhoehe), 43.9);
                QSqlTableModel::setData(index(idx.row(), ColSudpfanne_Durchmesser), 29.5);
                QSqlTableModel::setData(index(idx.row(), ColSudpfanne_Hoehe), 52.5);
                QSqlTableModel::setData(index(idx.row(), ColSudpfanne_MaxFuellhoehe), 43.9);
                break;
            case Brauhelfer::AnlageTyp::GrainfatherG70:
                QSqlTableModel::setData(index(idx.row(), ColMaischebottich_Durchmesser), 44.0);
                QSqlTableModel::setData(index(idx.row(), ColMaischebottich_Hoehe), 56.0);
                QSqlTableModel::setData(index(idx.row(), ColMaischebottich_MaxFuellhoehe), 50.0);
                QSqlTableModel::setData(index(idx.row(), ColSudpfanne_Durchmesser), 44.0);
                QSqlTableModel::setData(index(idx.row(), ColSudpfanne_Hoehe), 56.0);
                QSqlTableModel::setData(index(idx.row(), ColSudpfanne_MaxFuellhoehe), 50.0);
                break;
            case Brauhelfer::AnlageTyp::Braumeister10:
                QSqlTableModel::setData(index(idx.row(), ColMaischebottich_Durchmesser), 28.0);
                QSqlTableModel::setData(index(idx.row(), ColMaischebottich_Hoehe), 28.0);
                QSqlTableModel::setData(index(idx.row(), ColMaischebottich_MaxFuellhoehe), 23.5);
                QSqlTableModel::setData(index(idx.row(), ColSudpfanne_Durchmesser), 28.0);
                QSqlTableModel::setData(index(idx.row(), ColSudpfanne_Hoehe), 28.0);
                QSqlTableModel::setData(index(idx.row(), ColSudpfanne_MaxFuellhoehe), 23.5);
                break;
            case Brauhelfer::AnlageTyp::Braumeister20:
                QSqlTableModel::setData(index(idx.row(), ColMaischebottich_Durchmesser), 34.0);
                QSqlTableModel::setData(index(idx.row(), ColMaischebottich_Hoehe), 45.0);
                QSqlTableModel::setData(index(idx.row(), ColMaischebottich_MaxFuellhoehe), 25.3);
                QSqlTableModel::setData(index(idx.row(), ColSudpfanne_Durchmesser), 34.0);
                QSqlTableModel::setData(index(idx.row(), ColSudpfanne_Hoehe), 45.0);
                QSqlTableModel::setData(index(idx.row(), ColSudpfanne_MaxFuellhoehe), 25.3);
                break;
            case Brauhelfer::AnlageTyp::Braumeister50:
                QSqlTableModel::setData(index(idx.row(), ColMaischebottich_Durchmesser), 44.0);
                QSqlTableModel::setData(index(idx.row(), ColMaischebottich_Hoehe), 55.0);
                QSqlTableModel::setData(index(idx.row(), ColMaischebottich_MaxFuellhoehe), 36.2);
                QSqlTableModel::setData(index(idx.row(), ColSudpfanne_Durchmesser), 44.0);
                QSqlTableModel::setData(index(idx.row(), ColSudpfanne_Hoehe), 55.0);
                QSqlTableModel::setData(index(idx.row(), ColSudpfanne_MaxFuellhoehe), 36.2);
                break;
            case Brauhelfer::AnlageTyp::Braumeister200:
                QSqlTableModel::setData(index(idx.row(), ColMaischebottich_Durchmesser), 0.0);
                QSqlTableModel::setData(index(idx.row(), ColMaischebottich_Hoehe), 0.0);
                QSqlTableModel::setData(index(idx.row(), ColMaischebottich_MaxFuellhoehe), 0.0);
                QSqlTableModel::setData(index(idx.row(), ColSudpfanne_Durchmesser), 0.0);
                QSqlTableModel::setData(index(idx.row(), ColSudpfanne_Hoehe), 0.0);
                QSqlTableModel::setData(index(idx.row(), ColSudpfanne_MaxFuellhoehe), 0.0);
                break;
            case Brauhelfer::AnlageTyp::Braumeister500:
                QSqlTableModel::setData(index(idx.row(), ColMaischebottich_Durchmesser), 0.0);
                QSqlTableModel::setData(index(idx.row(), ColMaischebottich_Hoehe), 0.0);
                QSqlTableModel::setData(index(idx.row(), ColMaischebottich_MaxFuellhoehe), 0.0);
                QSqlTableModel::setData(index(idx.row(), ColSudpfanne_Durchmesser), 0.0);
                QSqlTableModel::setData(index(idx.row(), ColSudpfanne_Hoehe), 0.0);
                QSqlTableModel::setData(index(idx.row(), ColSudpfanne_MaxFuellhoehe), 0.0);
                break;
            case Brauhelfer::AnlageTyp::Braumeister1000:
                QSqlTableModel::setData(index(idx.row(), ColMaischebottich_Durchmesser), 0.0);
                QSqlTableModel::setData(index(idx.row(), ColMaischebottich_Hoehe), 0.0);
                QSqlTableModel::setData(index(idx.row(), ColMaischebottich_MaxFuellhoehe), 0.0);
                QSqlTableModel::setData(index(idx.row(), ColSudpfanne_Durchmesser), 0.0);
                QSqlTableModel::setData(index(idx.row(), ColSudpfanne_Hoehe), 0.0);
                QSqlTableModel::setData(index(idx.row(), ColSudpfanne_MaxFuellhoehe), 0.0);
                break;
            case Brauhelfer::AnlageTyp::BrauheldPro30:
                QSqlTableModel::setData(index(idx.row(), ColMaischebottich_Durchmesser), 29.8);
                QSqlTableModel::setData(index(idx.row(), ColMaischebottich_Hoehe), 47.0);
                QSqlTableModel::setData(index(idx.row(), ColMaischebottich_MaxFuellhoehe), 43.0);
                QSqlTableModel::setData(index(idx.row(), ColSudpfanne_Durchmesser), 29.8);
                QSqlTableModel::setData(index(idx.row(), ColSudpfanne_Hoehe), 47.0);
                QSqlTableModel::setData(index(idx.row(), ColSudpfanne_MaxFuellhoehe), 43.0);
                break;
            }
            return true;
        }
        return false;
    }
    case ColMaischebottich_Hoehe:
    {
        if (QSqlTableModel::setData(idx, value))
        {
            QModelIndex idx2 = index(idx.row(), ColMaischebottich_MaxFuellhoehe);
            if (idx2.data().toDouble() > value.toDouble())
                QSqlTableModel::setData(idx2, value);
            return true;
        }
        return false;
    }
    case ColSudpfanne_Hoehe:
    {
        if (QSqlTableModel::setData(idx, value))
        {
            QModelIndex idx2 = index(idx.row(), ColSudpfanne_MaxFuellhoehe);
            if (idx2.data().toDouble() > value.toDouble())
                QSqlTableModel::setData(idx2, value);
            return true;
        }
        return false;
    }
    default:
        return false;
    }
}

bool ModelAusruestung::removeRows(int row, int count, const QModelIndex &parent)
{
    QList<int> ids;
    QVariantList namen;
    ids.reserve(count);
    for (int i = 0; i < count; ++i)
    {
        ids.append(data(row + i, ColID).toInt());
        namen.append(data(row + i, ColName));
    }
    if (SqlTableModel::removeRows(row, count, parent))
    {
        for (const QVariant &name : namen)
            bh->modelAusruestungHistorie()->anlageEntfernen(name); // ext-s14
        for (int r = 0; r < bh->modelGeraete()->rowCount(); ++r)
        {
            if (ids.contains(bh->modelGeraete()->data(r, ModelGeraete::ColAusruestungAnlagenID).toInt()))
            {
                int count = bh->modelGeraete()->rowCount();
                bh->modelGeraete()->removeRows(r);
                if (count != bh->modelGeraete()->rowCount())
                    r--;
            }
        }
        return true;
    }
    return false;
}

void ModelAusruestung::defaultValues(QMap<int, QVariant> &values) const
{
    values[ColName] = getUniqueName(index(0, ColName), values[ColName], true);
    if (!values.contains(ColID))
        values[ColID] = getNextId();
    if (!values.contains(ColTyp))
        values.insert(ColTyp, int(Brauhelfer::AnlageTyp::Standard));
    if (!values.contains(ColSudhausausbeute))
        values.insert(ColSudhausausbeute, 60.0);
    if (!values.contains(ColVerdampfungsrate))
        values.insert(ColVerdampfungsrate, 2.0);
    if (!values.contains(ColTreberaufnahme))
        values.insert(ColTreberaufnahme, 0.96);
    if (!values.contains(ColWhirlpoolFaktor))
        values.insert(ColWhirlpoolFaktor, 1.0);
    if (!values.contains(ColVerfahren))
        values.insert(ColVerfahren, static_cast<int>(Verfahren::MaischtopfLaeuterbottich));
    if (!values.contains(ColKuehlart))
        values.insert(ColKuehlart, static_cast<int>(Kuehlart::Tauchkuehler));
    if (!values.contains(ColFuellgradGaerung))
        values.insert(ColFuellgradGaerung, 80.0);
    if (!values.contains(ColFuellgradUmfuellen))
        values.insert(ColFuellgradUmfuellen, 90.0);
}

QString ModelAusruestung::verfahrenText(int verfahren)
{
    switch (static_cast<Verfahren>(verfahren))
    {
    case Verfahren::MaischtopfLaeuterbottich: return tr("Maischtopf und Läuterbottich");
    case Verfahren::EinTopfLaeutereinsatz: return tr("Ein Topf mit Läutereinsatz (Läuterhexe/Senkboden)");
    case Verfahren::DreiGefaess: return tr("Drei Gefäße (Nachgusskessel, Maischbottich, Sudpfanne)");
    case Verfahren::BIAB: return tr("Maischebeutel (BIAB)");
    case Verfahren::AllInOne: return tr("All-in-One-Anlage (Malzrohr)");
    }
    return QString();
}

QString ModelAusruestung::kuehlartText(int kuehlart)
{
    switch (static_cast<Kuehlart>(kuehlart))
    {
    case Kuehlart::Tauchkuehler: return tr("Tauchkühler");
    case Kuehlart::Durchlaufkuehler: return tr("Gegenstrom-/Plattenkühler");
    case Kuehlart::Wasserbad: return tr("Wasserbad");
    case Kuehlart::OhneKuehler: return tr("Ohne Kühler (im Behälter abkühlen lassen)");
    }
    return QString();
}
