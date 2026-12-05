// clazy:excludeall=skipped-base-method
#include "modelgeraete.h"
#include "brauhelfer.h"
#include <QLocale>
#include <qmath.h>

ModelGeraete::ModelGeraete(Brauhelfer* bh, const QSqlDatabase &db) :
    SqlTableModel(bh, db)
{
    mVirtualField.append(QStringLiteral("VolumenMasse"));
    mVirtualField.append(QStringLiteral("Info"));
}

namespace
{

QString zahl(double wert, int dezimalen)
{
    return QLocale().toString(wert, 'f', dezimalen);
}

} // namespace

QVariant ModelGeraete::dataExt(const QModelIndex &idx) const
{
    switch (idx.column())
    {
    case ColVolumenMasse:
    {
        const double v = volumenAusMassen(data(idx.row(), ColDurchmesserOben).toDouble(),
                                          data(idx.row(), ColDurchmesserUnten).toDouble(),
                                          data(idx.row(), ColHoehe).toDouble());
        return v > 0.0 ? QVariant(v) : QVariant();
    }
    case ColInfo:
    {
        // Kurzangabe fuer Tabelle und Stueckliste
        const int art = data(idx.row(), ColArt).toInt();
        QStringList teile;
        if (istBehaelter(art))
        {
            const QVariant v = data(idx.row(), ColVolumen);
            const QVariant vm = data(idx.row(), ColVolumenMasse);
            if (v.toDouble() > 0.0)
                teile << tr("%1 L").arg(zahl(v.toDouble(), 0));
            else if (vm.isValid())
                teile << tr("≈ %1 L").arg(zahl(vm.toDouble(), 0));
            const double dOben = data(idx.row(), ColDurchmesserOben).toDouble();
            const double dUnten = data(idx.row(), ColDurchmesserUnten).toDouble();
            const double h = data(idx.row(), ColHoehe).toDouble();
            if (dOben > 0.0 && h > 0.0)
            {
                if (dUnten > 0.0 && qAbs(dUnten - dOben) > 0.05)
                    teile << tr("Ø %1/%2 × %3 cm").arg(zahl(dOben, 0), zahl(dUnten, 0), zahl(h, 0));
                else
                    teile << tr("Ø %1 × %2 cm").arg(zahl(dOben, 0), zahl(h, 0));
            }
            const QVariant m = data(idx.row(), ColMaterial);
            if (!m.isNull())
                teile << materialText(m.toInt());
            const QVariant t = data(idx.row(), ColMaxTemperatur);
            if (!t.isNull())
                teile << tr("bis %1 °C").arg(zahl(t.toDouble(), 0));
        }
        if (istHeizquelle(art))
        {
            const double p = data(idx.row(), ColLeistung).toDouble();
            if (p > 0.0)
                teile << tr("%1 kW").arg(zahl(p, 1));
            const QVariant eta = data(idx.row(), ColWirkungsgrad);
            if (!eta.isNull())
                teile << tr("η %1 %").arg(zahl(eta.toDouble(), 0));
        }
        return teile.join(QStringLiteral(", "));
    }
    default:
        return QVariant();
    }
}

void ModelGeraete::defaultValues(QMap<int, QVariant> &values) const
{
    if (!values.contains(ColID))
        values[ColID] = getNextId();
    if (!values.contains(ColArt))
        values[ColArt] = static_cast<int>(Art::Sonstiges);
    if (!values.contains(ColAnzahl))
        values[ColAnzahl] = 1;
    if (!values.contains(ColEinsatz))
        values[ColEinsatz] = einsatzStandard(values[ColArt].toInt());
}

QString ModelGeraete::artText(int art)
{
    switch (static_cast<Art>(art))
    {
    case Art::Sonstiges: return tr("Sonstiges");
    case Art::Topf: return tr("Topf/Kessel");
    case Art::Laeutereinsatz: return tr("Läutereinsatz (Läuterhexe, Senkboden)");
    case Art::Laeuterbottich: return tr("Läuterbottich");
    case Art::Behaelter: return tr("Gärbottich/Behälter");
    case Art::KuehlerTauch: return tr("Kühler (Tauchkühler)");
    case Art::KuehlerDurchlauf: return tr("Kühler (Gegenstrom/Platte)");
    case Art::HeizungGas: return tr("Heizquelle Gasbrenner");
    case Art::HeizungPlatte: return tr("Heizquelle Kochplatte/Induktion");
    case Art::Tauchsieder: return tr("Heizquelle Tauchsieder");
    case Art::Messgeraet: return tr("Messgerät");
    case Art::AllInOne: return tr("All-in-One-Anlage (Malzrohr)");
    case Art::Beutel: return tr("Maischebeutel (BIAB)");
    }
    return QString();
}

QString ModelGeraete::materialText(int material)
{
    switch (static_cast<Material>(material))
    {
    case Material::Edelstahl: return tr("Edelstahl");
    case Material::HDPE: return tr("Kunststoff HDPE");
    case Material::PP: return tr("Kunststoff PP");
    case Material::Aluminium: return tr("Aluminium");
    case Material::Emaille: return tr("Emaille");
    case Material::Glas: return tr("Glas");
    }
    return QString();
}

QString ModelGeraete::einsatzText(int bit)
{
    switch (bit)
    {
    case EinsatzHauptguss: return tr("Hauptguss");
    case EinsatzMaischen: return tr("Maischen");
    case EinsatzLaeutern: return tr("Läutern");
    case EinsatzZwischenbehaelter: return tr("Zwischenbehälter");
    case EinsatzKochen: return tr("Kochen");
    case EinsatzWhirlpool: return tr("Whirlpool");
    case EinsatzKuehlen: return tr("Kühlen");
    case EinsatzGaerung: return tr("Gärung");
    case EinsatzNachguss: return tr("Nachguss");
    default: return QString();
    }
}

QString ModelGeraete::einsatzListe(int einsatz)
{
    QStringList liste;
    for (int i = 0; i < AnzahlEinsatz; ++i)
        if (einsatz & (1 << i))
            liste << einsatzText(1 << i);
    return liste.join(QStringLiteral(", "));
}

bool ModelGeraete::istBehaelter(int art)
{
    switch (static_cast<Art>(art))
    {
    case Art::Topf:
    case Art::Laeuterbottich:
    case Art::Behaelter:
    case Art::AllInOne:
        return true;
    default:
        return false;
    }
}

bool ModelGeraete::istHeizquelle(int art)
{
    switch (static_cast<Art>(art))
    {
    case Art::HeizungGas:
    case Art::HeizungPlatte:
    case Art::Tauchsieder:
    case Art::AllInOne:
        return true;
    default:
        return false;
    }
}

int ModelGeraete::einsatzStandard(int art)
{
    switch (static_cast<Art>(art))
    {
    case Art::Topf:
        return EinsatzHauptguss | EinsatzMaischen | EinsatzLaeutern | EinsatzKochen | EinsatzWhirlpool;
    case Art::Laeutereinsatz:
    case Art::Beutel:
        return EinsatzMaischen | EinsatzLaeutern;
    case Art::Laeuterbottich:
        return EinsatzLaeutern;
    case Art::Behaelter:
        return EinsatzZwischenbehaelter | EinsatzGaerung;
    case Art::KuehlerTauch:
    case Art::KuehlerDurchlauf:
        return EinsatzKuehlen;
    case Art::HeizungGas:
    case Art::HeizungPlatte:
        return EinsatzHauptguss | EinsatzMaischen | EinsatzKochen;
    case Art::Tauchsieder:
        return EinsatzKochen;
    case Art::AllInOne:
        return EinsatzHauptguss | EinsatzMaischen | EinsatzLaeutern | EinsatzKochen | EinsatzWhirlpool;
    default:
        return 0;
    }
}

QVariant ModelGeraete::wirkungsgradStandard(int art)
{
    switch (static_cast<Art>(art))
    {
    case Art::HeizungGas: return 40.0;
    case Art::HeizungPlatte: return 75.0;
    case Art::Tauchsieder: return 95.0;
    case Art::AllInOne: return 90.0;
    default: return QVariant();
    }
}

QVariant ModelGeraete::maxTemperaturStandard(int material)
{
    switch (static_cast<Material>(material))
    {
    case Material::HDPE: return 80.0;
    case Material::PP: return 100.0;
    default: return QVariant();
    }
}

double ModelGeraete::emissionsgrad(int material)
{
    switch (static_cast<Material>(material))
    {
    case Material::Edelstahl:
    case Material::Aluminium:
        return 0.3;
    default:
        return 0.9;
    }
}

double ModelGeraete::volumenAusMassen(double dOben, double dUnten, double hoehe)
{
    if (dOben <= 0.0 || hoehe <= 0.0)
        return 0.0;
    if (dUnten <= 0.0)
        dUnten = dOben;
    const double R = dOben / 2.0, r = dUnten / 2.0;
    return M_PI * hoehe / 3.0 * (R * R + R * r + r * r) / 1000.0;
}

QString ModelGeraete::stuecklisteHtml(const QVariant &anlageId) const
{
    QString html = QStringLiteral("<table cellspacing=\"0\" cellpadding=\"3\" border=\"1\" style=\"border-collapse:collapse\">");
    html += QStringLiteral("<tr><th>%1</th><th>%2</th><th>%3</th><th>%4</th><th>%5</th></tr>")
                .arg(tr("Anzahl"), tr("Bezeichnung"), tr("Art"), tr("Angaben"), tr("Einsatz"));
    int n = 0;
    for (int r = 0; r < rowCount(); ++r)
    {
        if (data(r, ColDeleted).toBool() || data(r, ColAusruestungAnlagenID).toInt() != anlageId.toInt())
            continue;
        QString text = data(r, ColBezeichnung).toString().toHtmlEscaped();
        const QString beschreibung = data(r, ColBeschreibung).toString();
        if (!beschreibung.isEmpty())
            text += QStringLiteral("<br/><i>%1</i>").arg(beschreibung.toHtmlEscaped());
        html += QStringLiteral("<tr><td align=\"right\">%1</td><td>%2</td><td>%3</td><td>%4</td><td>%5</td></tr>")
                    .arg(qMax(1, data(r, ColAnzahl).toInt()))
                    .arg(text, artText(data(r, ColArt).toInt()).toHtmlEscaped(),
                         data(r, ColInfo).toString().toHtmlEscaped(),
                         einsatzListe(data(r, ColEinsatz).toInt()).toHtmlEscaped());
        ++n;
    }
    html += QStringLiteral("</table>");
    if (n == 0)
        return QStringLiteral("<p>%1</p>").arg(tr("Für diese Brauanlage sind keine Geräte erfasst."));
    return html;
}
