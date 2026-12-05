#include "brauvorbereitung.h"
#include <QLocale>
#include <QtMath>
#include <algorithm>
#include "brauhelfer.h"
#include "kalibrierung.h"

namespace
{
QString zahl(double w, int dez)
{
    return QLocale().toString(w, 'f', dez);
}

bool geloescht(const SqlTableModel *m, int row, int colDeleted)
{
    return m->data(m->index(row, colDeleted)).toBool();
}

double anlageWert(Brauhelfer *bh, int anlageRow, int col, double standard)
{
    if (anlageRow < 0)
        return standard;
    bool ok = false;
    const double w = bh->modelAusruestung()->data(anlageRow, col).toDouble(&ok);
    return ok && w > 0.0 ? w : standard;
}

int verfahren(Brauhelfer *bh, int anlageRow)
{
    return anlageRow < 0 ? 0 : bh->modelAusruestung()->data(anlageRow, ModelAusruestung::ColVerfahren).toInt();
}

// Behaelter einer Rolle nach nutzbarem Volumen absteigend verteilen
struct Verteilung
{
    int benoetigt = 0;
    int verfuegbar = 0;
    double rest = 0.0;
    QList<QPair<int, int>> jeZeile; // Index in der Zuordnung, Anzahl
};

Verteilung verteilen(const QList<Brauvorbereitung::Zuordnung> &z, int bit, double menge, double fuellgrad)
{
    Verteilung v;
    QList<int> idx;
    for (int i = 0; i < z.size(); ++i)
        if ((z[i].einsatz & bit) && ModelGeraete::istBehaelter(z[i].art) && z[i].volumen > 0.0)
            idx.append(i);
    std::sort(idx.begin(), idx.end(), [&z](int a, int b) { return z[a].volumen > z[b].volumen; });
    double rest = menge;
    for (int i : idx)
    {
        v.verfuegbar += z[i].vorhanden;
        const double veff = z[i].volumen * fuellgrad / 100.0;
        int n = 0;
        if (rest > 0.001 && veff > 0.0)
            n = qMin(z[i].vorhanden, static_cast<int>(qCeil(rest / veff - 1e-9)));
        rest -= n * veff;
        v.benoetigt += n;
        v.jeZeile.append({i, n});
    }
    v.rest = qMax(0.0, rest);
    if (v.rest > 0.001 && !idx.isEmpty())
    {
        // fehlende Behaelter in der Groesse des groessten zaehlen
        const double veff = z[idx.first()].volumen * fuellgrad / 100.0;
        v.benoetigt += static_cast<int>(qCeil(v.rest / veff - 1e-9));
    }
    return v;
}
}

int Brauvorbereitung::anlageZeile(Brauhelfer *bh, int sudRow)
{
    const QString name = bh->modelSud()->data(sudRow, ModelSud::ColAnlage).toString();
    ModelAusruestung *ma = bh->modelAusruestung();
    for (int r = 0; r < ma->rowCount(); ++r)
        if (!geloescht(ma, r, ModelAusruestung::ColDeleted) && ma->data(r, ModelAusruestung::ColName).toString() == name)
            return r;
    return -1;
}

QList<Brauvorbereitung::Zuordnung> Brauvorbereitung::vorschlag(Brauhelfer *bh, int sudRow, int anlageRow)
{
    QList<Zuordnung> liste;
    if (anlageRow < 0)
        return liste;
    ModelGeraete *mg = bh->modelGeraete();
    const QVariant anlageId = bh->modelAusruestung()->data(anlageRow, ModelAusruestung::ColID);
    for (int r = 0; r < mg->rowCount(); ++r)
    {
        if (geloescht(mg, r, ModelGeraete::ColDeleted) || mg->data(r, ModelGeraete::ColAusruestungAnlagenID).toInt() != anlageId.toInt())
            continue;
        Zuordnung z;
        z.geraetId = mg->data(r, ModelGeraete::ColID);
        z.name = mg->data(r, ModelGeraete::ColBezeichnung).toString();
        z.art = mg->data(r, ModelGeraete::ColArt).toInt();
        z.vorhanden = qMax(1, mg->data(r, ModelGeraete::ColAnzahl).toInt());
        z.anzahl = z.vorhanden;
        z.einsatz = mg->data(r, ModelGeraete::ColEinsatz).toInt();
        z.volumen = mg->data(r, ModelGeraete::ColVolumen).toDouble();
        if (z.volumen <= 0.0)
            z.volumen = ModelGeraete::volumenAusMassen(mg->data(r, ModelGeraete::ColDurchmesserOben).toDouble(),
                                                       mg->data(r, ModelGeraete::ColDurchmesserUnten).toDouble(),
                                                       mg->data(r, ModelGeraete::ColHoehe).toDouble());
        z.maxTemperatur = mg->data(r, ModelGeraete::ColMaxTemperatur).toDouble();
        z.leistung = mg->data(r, ModelGeraete::ColLeistung).toDouble();
        z.wirkungsgrad = mg->data(r, ModelGeraete::ColWirkungsgrad).toDouble();
        z.material = mg->data(r, ModelGeraete::ColMaterial).toInt();
        {
            const double dO = mg->data(r, ModelGeraete::ColDurchmesserOben).toDouble();
            const double dU = mg->data(r, ModelGeraete::ColDurchmesserUnten).toDouble();
            z.durchmesser = dU > 0.0 && dO > 0.0 ? (dO + dU) / 2.0 : dO;
        }
        z.reinigung = mg->data(r, ModelGeraete::ColReinigung).toDouble();
        z.desinfizieren = mg->data(r, ModelGeraete::ColDesinfizieren).toInt() != 0;
        if (z.einsatz == 0)
            z.anzahl = 0;
        liste.append(z);
    }
    // Zwischenbehaelter nur beim Laeutern in Behaelter (Ein-Topf mit Laeutereinsatz)
    if (verfahren(bh, anlageRow) != static_cast<int>(ModelAusruestung::Verfahren::EinTopfLaeutereinsatz))
        for (Zuordnung &z : liste)
            z.einsatz &= ~ModelGeraete::EinsatzZwischenbehaelter;
    behaelterAnpassen(liste, bh, sudRow, anlageRow);
    return liste;
}

QList<Brauvorbereitung::Zuordnung> Brauvorbereitung::zuordnung(Brauhelfer *bh, int sudRow, int anlageRow, bool *ausSud)
{
    QList<Zuordnung> liste = vorschlag(bh, sudRow, anlageRow);
    if (ausSud)
        *ausSud = false;
    ModelSudGeraete *msg = bh->modelSudGeraete();
    const int sudId = bh->modelSud()->data(sudRow, ModelSud::ColID).toInt();
    QList<int> zeilen;
    for (int r = 0; r < msg->rowCount(); ++r)
        if (!geloescht(msg, r, ModelSudGeraete::ColDeleted) && msg->data(r, ModelSudGeraete::ColSudID).toInt() == sudId)
            zeilen.append(r);
    if (zeilen.isEmpty())
        return liste;
    // gespeicherte Zuordnung gilt nur, wenn sie zu Geraeten dieser Anlage gehoert
    bool passt = false;
    for (int r : std::as_const(zeilen))
        for (const Zuordnung &z : std::as_const(liste))
            if (z.geraetId.toInt() == msg->data(r, ModelSudGeraete::ColGeraetID).toInt())
                passt = true;
    if (!passt)
        return liste;
    for (Zuordnung &z : liste)
    {
        z.einsatz = 0;
        z.anzahl = 0;
        for (int r : std::as_const(zeilen))
        {
            if (msg->data(r, ModelSudGeraete::ColGeraetID).toInt() == z.geraetId.toInt())
            {
                z.einsatz = msg->data(r, ModelSudGeraete::ColEinsatz).toInt();
                z.anzahl = qBound(0, msg->data(r, ModelSudGeraete::ColAnzahl).toInt(), z.vorhanden);
            }
        }
    }
    if (ausSud)
        *ausSud = true;
    return liste;
}

Brauvorbereitung::Bedarf Brauvorbereitung::bedarfGaerung(const QList<Zuordnung> &z, Brauhelfer *bh, int sudRow, int anlageRow)
{
    Bedarf b;
    ModelSud *ms = bh->modelSud();
    b.menge = ms->data(sudRow, ModelSud::ColMengeSollAnstellen).toDouble();
    if (b.menge <= 0.0)
        b.menge = ms->data(sudRow, ModelSud::ColMenge).toDouble();
    b.fuellgrad = anlageWert(bh, anlageRow, ModelAusruestung::ColFuellgradGaerung, 80.0);
    // verfuegbar ist, was eingeplant ist; zusaetzlich die vorhandenen Behaelter der Rolle zaehlen
    QList<Zuordnung> eingesetzt = z;
    for (Zuordnung &e : eingesetzt)
        e.vorhanden = qMax(0, e.anzahl);
    const Verteilung v = verteilen(eingesetzt, ModelGeraete::EinsatzGaerung, b.menge, b.fuellgrad);
    b.vorhanden = verteilen(z, ModelGeraete::EinsatzGaerung, 0.0, b.fuellgrad).verfuegbar;
    b.relevant = true;
    b.benoetigt = v.benoetigt;
    b.verfuegbar = v.verfuegbar;
    QStringList teile;
    for (const auto &p : v.jeZeile)
        if (p.second > 0)
            teile << tr("%1 × %2 (je ≤ %3 L)").arg(p.second).arg(z[p.first].name, zahl(z[p.first].volumen * b.fuellgrad / 100.0, 1));
    if (teile.isEmpty())
        b.text = tr("%1 L Anstellwürze, kein Gärbehälter eingeplant").arg(zahl(b.menge, 1));
    else
        b.text = tr("%1 L Anstellwürze ⇒ %2 bei %3 % Füllgrad").arg(zahl(b.menge, 1), teile.join(QStringLiteral(" + ")), zahl(b.fuellgrad, 0));
    if (b.benoetigt > b.verfuegbar)
        b.text += tr(" – reicht nicht, %1 benötigt").arg(b.benoetigt);
    return b;
}

Brauvorbereitung::Bedarf Brauvorbereitung::bedarfZwischen(const QList<Zuordnung> &z, Brauhelfer *bh, int sudRow, int anlageRow)
{
    Bedarf b;
    if (verfahren(bh, anlageRow) != static_cast<int>(ModelAusruestung::Verfahren::EinTopfLaeutereinsatz))
        return b;
    b.relevant = true;
    b.menge = bh->modelSud()->data(sudRow, ModelSud::ColMengeSollKochbeginn).toDouble();
    b.fuellgrad = anlageWert(bh, anlageRow, ModelAusruestung::ColFuellgradUmfuellen, 90.0);
    // verfuegbar ist, was eingeplant ist; zusaetzlich die vorhandenen Behaelter der Rolle zaehlen
    QList<Zuordnung> eingesetzt = z;
    for (Zuordnung &e : eingesetzt)
        e.vorhanden = qMax(0, e.anzahl);
    const Verteilung v = verteilen(eingesetzt, ModelGeraete::EinsatzZwischenbehaelter, b.menge, b.fuellgrad);
    b.vorhanden = verteilen(z, ModelGeraete::EinsatzZwischenbehaelter, 0.0, b.fuellgrad).verfuegbar;
    b.benoetigt = v.benoetigt;
    b.verfuegbar = v.verfuegbar;
    QStringList teile;
    for (const auto &p : v.jeZeile)
        if (p.second > 0)
            teile << tr("%1 × %2 (je ≤ %3 L)").arg(p.second).arg(z[p.first].name, zahl(z[p.first].volumen * b.fuellgrad / 100.0, 1));
    if (teile.isEmpty())
        b.text = tr("%1 L Läuterwürze, kein Zwischenbehälter eingeplant").arg(zahl(b.menge, 1));
    else
        b.text = tr("%1 L Läuterwürze ⇒ %2 bei %3 % Füllgrad").arg(zahl(b.menge, 1), teile.join(QStringLiteral(" + ")), zahl(b.fuellgrad, 0));
    if (b.benoetigt > b.verfuegbar)
        b.text += tr(" – reicht nicht, %1 benötigt").arg(b.benoetigt);
    return b;
}

void Brauvorbereitung::behaelterAnpassen(QList<Zuordnung> &z, Brauhelfer *bh, int sudRow, int anlageRow)
{
    // Behaelter mit Gaerung/Zwischenbehaelter erst auf "vorhanden" setzen, dann nach Bedarf je Rolle
    QList<Zuordnung> alle = z;
    for (Zuordnung &e : alle)
        if (ModelGeraete::istBehaelter(e.art) && e.einsatz != 0)
            e.anzahl = e.vorhanden;
    QVector<int> bedarf(z.size(), -1);
    auto rolle = [&](int bit, double menge, double fuellgrad) {
        const Verteilung v = verteilen(alle, bit, menge, fuellgrad);
        for (const auto &p : v.jeZeile)
            bedarf[p.first] = qMax(bedarf[p.first], p.second);
    };
    ModelSud *ms = bh->modelSud();
    double anstellen = ms->data(sudRow, ModelSud::ColMengeSollAnstellen).toDouble();
    if (anstellen <= 0.0)
        anstellen = ms->data(sudRow, ModelSud::ColMenge).toDouble();
    rolle(ModelGeraete::EinsatzGaerung, anstellen, anlageWert(bh, anlageRow, ModelAusruestung::ColFuellgradGaerung, 80.0));
    if (verfahren(bh, anlageRow) == static_cast<int>(ModelAusruestung::Verfahren::EinTopfLaeutereinsatz))
        rolle(ModelGeraete::EinsatzZwischenbehaelter, ms->data(sudRow, ModelSud::ColMengeSollKochbeginn).toDouble(),
              anlageWert(bh, anlageRow, ModelAusruestung::ColFuellgradUmfuellen, 90.0));
    for (int i = 0; i < z.size(); ++i)
    {
        const int rollen = z[i].einsatz & (ModelGeraete::EinsatzGaerung | ModelGeraete::EinsatzZwischenbehaelter);
        if (ModelGeraete::istBehaelter(z[i].art) && rollen != 0 && bedarf[i] >= 0)
            z[i].anzahl = qMin(z[i].vorhanden, qMax(bedarf[i], 0));
    }
}

double Brauvorbereitung::ausschlagTemperatur(Brauhelfer *bh, int sudRow, int anlageRow)
{
    const int kuehlart = anlageRow < 0 ? 0 : bh->modelAusruestung()->data(anlageRow, ModelAusruestung::ColKuehlart).toInt();
    if (kuehlart != static_cast<int>(ModelAusruestung::Kuehlart::OhneKuehler))
        return -1.0;
    const QVariant t = bh->modelSud()->data(sudRow, ModelSud::ColWhirlpoolEndtemperatur);
    return t.isValid() && t.toDouble() > 0.0 ? t.toDouble() : 98.0;
}

QStringList Brauvorbereitung::warnungen(const QList<Zuordnung> &z, Brauhelfer *bh, int sudRow, int anlageRow, double nachgussTemperatur)
{
    QStringList w;
    if (anlageRow < 0)
    {
        w << tr("Der Sud hat keine gültige Brauanlage.");
        return w;
    }
    if (z.isEmpty())
    {
        w << tr("Für diese Brauanlage sind keine Geräte erfasst (Ausrüstung → Geräte).");
        return w;
    }
    const Bedarf g = bedarfGaerung(z, bh, sudRow, anlageRow);
    auto zuWenig = [&w](const Bedarf &b, const QString &was) {
        if (b.benoetigt <= b.verfuegbar)
            return;
        if (b.benoetigt <= b.vorhanden)
            w << tr("Zu wenig %1 eingeplant: %2 benötigt, %3 eingeplant (%4 vorhanden).").arg(was).arg(b.benoetigt).arg(b.verfuegbar).arg(b.vorhanden);
        else
            w << tr("Zu wenig %1: %2 benötigt, %3 vorhanden.").arg(was).arg(b.benoetigt).arg(b.vorhanden);
    };
    if (g.vorhanden == 0)
        w << tr("Kein Gärbehälter für die Gärung eingeplant.");
    else
        zuWenig(g, tr("Gärbehälter"));
    const Bedarf zw = bedarfZwischen(z, bh, sudRow, anlageRow);
    if (zw.relevant)
        zuWenig(zw, tr("Zwischenbehälter für die Läuterwürze"));

    // Hitzefestigkeit (Richtwerte; maßgeblich ist die Herstellerangabe)
    const double tLaeutern = nachgussTemperatur - 3.0;
    const double tAusschlag = ausschlagTemperatur(bh, sudRow, anlageRow);
    for (const Zuordnung &e : z)
    {
        if (e.anzahl <= 0 || e.maxTemperatur <= 0.0 || !ModelGeraete::istBehaelter(e.art))
            continue;
        if (zw.relevant && (e.einsatz & ModelGeraete::EinsatzZwischenbehaelter) && tLaeutern > e.maxTemperatur)
            w << tr("%1 ist nur bis %2 °C hitzefest, die Läuterwürze hat ≈ %3 °C.")
                     .arg(e.name, zahl(e.maxTemperatur, 0), zahl(tLaeutern, 0));
        if ((e.einsatz & ModelGeraete::EinsatzGaerung) && tAusschlag > e.maxTemperatur)
        {
            const double extra = ruheBisHitzefest(bh, sudRow, anlageRow, e.maxTemperatur);
            QString vorschlag = extra > 0.0
                    ? tr("noch ≈ %1 min offen im Topf stehen lassen oder anderen Behälter wählen.").arg(zahl(std::ceil(extra), 0))
                    : tr("Whirlpoolruhe verlängern oder anderen Behälter wählen.");
            w << tr("%1 ist nur bis %2 °C hitzefest, beim Ausschlagen ohne Kühler hat die Würze ≈ %3 °C: %4")
                     .arg(e.name, zahl(e.maxTemperatur, 0), zahl(tAusschlag, 0), vorschlag);
        }
    }

    // Topf zu voll zum Kochen
    ModelAusruestung *ma = bh->modelAusruestung();
    const double vKochen = bh->modelSud()->data(sudRow, ModelSud::ColMengeSollKochbeginn).toDouble();
    const double vMax = ma->data(anlageRow, ModelAusruestung::ColSudpfanne_MaxFuellvolumen).toDouble();
    if (vMax > 0.0 && vKochen > vMax)
        w << tr("Pfannevollwürze %1 L ist mehr als die maximale Füllmenge der Sudpfanne (%2 L).").arg(zahl(vKochen, 1), zahl(vMax, 1));

    // Geraete fuer Kochen
    bool topf = false, heizung = false;
    for (const Zuordnung &e : z)
    {
        if (e.anzahl <= 0 || !(e.einsatz & ModelGeraete::EinsatzKochen))
            continue;
        if (e.art == static_cast<int>(ModelGeraete::Art::Topf) || e.art == static_cast<int>(ModelGeraete::Art::AllInOne))
            topf = true;
        if (ModelGeraete::istHeizquelle(e.art))
            heizung = true;
    }
    if (!topf)
        w << tr("Kein Topf/Kessel zum Kochen eingeplant.");
    if (!heizung)
        w << tr("Keine Heizquelle zum Kochen eingeplant.");
    return w;
}

QList<Brauvorbereitung::Punkt> Brauvorbereitung::checkliste(const QList<Zuordnung> &z, Brauhelfer *bh, int sudRow, int anlageRow)
{
    Q_UNUSED(anlageRow)
    QList<Punkt> liste;
    ModelSud *ms = bh->modelSud();
    liste.append({tr("Schüttung abwiegen (%1 kg)").arg(zahl(ms->data(sudRow, ModelSud::Colerg_S_Gesamt).toDouble(), 2)), 1});
    liste.append({tr("Hopfen und weitere Zutaten abwiegen"), 2});
    liste.append({tr("Brauwasser bereitstellen: Hauptguss %1 L, Nachguss %2 L")
                      .arg(zahl(ms->data(sudRow, ModelSud::Colerg_WHauptguss).toDouble(), 1),
                           zahl(ms->data(sudRow, ModelSud::Colerg_WNachguss).toDouble(), 1)), -1});
    bool messgeraet = false;
    bool laeutern = false;
    for (const Zuordnung &e : z)
    {
        if (e.anzahl <= 0)
            continue;
        const QString n = e.anzahl > 1 ? tr("%1 × %2").arg(e.anzahl).arg(e.name) : e.name;
        QString reinigen;
        if (e.reinigung > 0.0 && e.desinfizieren)
            reinigen = tr("reinigen (≈ %1 min) und desinfizieren").arg(zahl(e.reinigung, 0));
        else if (e.reinigung > 0.0)
            reinigen = tr("reinigen (≈ %1 min)").arg(zahl(e.reinigung, 0));
        else if (e.desinfizieren)
            reinigen = tr("desinfizieren");
        switch (static_cast<ModelGeraete::Art>(e.art))
        {
        case ModelGeraete::Art::Topf:
        case ModelGeraete::Art::AllInOne:
            liste.append({reinigen.isEmpty() ? tr("%1 sauber bereitstellen").arg(n) : tr("%1 %2").arg(n, reinigen), -1});
            break;
        case ModelGeraete::Art::Laeutereinsatz:
        case ModelGeraete::Art::Laeuterbottich:
            liste.append({reinigen.isEmpty() ? tr("%1 einsetzen/vorbereiten").arg(n) : tr("%1 %2 und einsetzen").arg(n, reinigen), laeutern ? -1 : 3});
            laeutern = true;
            break;
        case ModelGeraete::Art::Behaelter:
        {
            const bool gaerung = e.einsatz & ModelGeraete::EinsatzGaerung;
            QStringList rollen;
            if (e.einsatz & ModelGeraete::EinsatzZwischenbehaelter)
                rollen << tr("Läuterwürze");
            if (gaerung)
                rollen << tr("Gärung");
            const QString wofuer = rollen.isEmpty() ? QString() : QStringLiteral(" (") + rollen.join(QStringLiteral(", ")) + QStringLiteral(")");
            liste.append({(reinigen.isEmpty() ? tr("%1 sauber bereitstellen").arg(n) : tr("%1 %2").arg(n, reinigen)) + wofuer, gaerung ? 8 : -1});
            break;
        }
        case ModelGeraete::Art::HeizungGas:
            liste.append({tr("%1 aufstellen, anschließen, Gasvorrat prüfen").arg(n), -1});
            break;
        case ModelGeraete::Art::HeizungPlatte:
        case ModelGeraete::Art::Tauchsieder:
            liste.append({tr("%1 bereitlegen, Steckdosen/Absicherung prüfen (%2 kW gesamt)").arg(n, zahl(e.anzahl * e.leistung, 1)), -1});
            break;
        case ModelGeraete::Art::KuehlerTauch:
        case ModelGeraete::Art::KuehlerDurchlauf:
            liste.append({tr("%1 bereitlegen, Wasseranschluss prüfen").arg(n), -1});
            break;
        case ModelGeraete::Art::Messgeraet:
            liste.append({tr("%1 bereitlegen, ggf. kalibrieren").arg(n), messgeraet ? -1 : 6});
            messgeraet = true;
            break;
        default:
            liste.append({reinigen.isEmpty() ? tr("%1 bereitlegen").arg(n) : tr("%1 %2").arg(n, reinigen), -1});
            break;
        }
    }
    if (!messgeraet)
        liste.append({tr("Messgeräte bereitlegen (Thermometer, Spindel/Refraktometer, Messzylinder)"), 6});
    return liste;
}

void Brauvorbereitung::speichern(const QList<Zuordnung> &z, Brauhelfer *bh, const QVariant &sudId)
{
    ModelSudGeraete *msg = bh->modelSudGeraete();
    for (int r = msg->rowCount() - 1; r >= 0; --r)
        if (!geloescht(msg, r, ModelSudGeraete::ColDeleted) && msg->data(r, ModelSudGeraete::ColSudID).toInt() == sudId.toInt())
            msg->removeRow(r);
    for (const Zuordnung &e : z)
    {
        if (e.anzahl <= 0 && e.einsatz == 0)
            continue;
        msg->append(QMap<int, QVariant>{{ModelSudGeraete::ColSudID, sudId},
                     {ModelSudGeraete::ColGeraetID, e.geraetId},
                     {ModelSudGeraete::ColEinsatz, e.einsatz},
                     {ModelSudGeraete::ColAnzahl, e.anzahl}});
    }
}

int Brauvorbereitung::punktZeile(Brauhelfer *bh, const QVariant &sudId, const QString &text)
{
    ModelMesswerte *mw = bh->modelMesswerte();
    for (int r = 0; r < mw->rowCount(); ++r)
    {
        const int s = mw->data(r, ModelMesswerte::ColSchritt).toInt();
        if (s >= ModelMesswerte::SchrittVorbereitung && s < ModelMesswerte::SchrittVorbereitung + 100 &&
            mw->data(r, ModelMesswerte::ColSudID).toInt() == sudId.toInt() && !geloescht(mw, r, ModelMesswerte::ColDeleted) &&
            mw->data(r, ModelMesswerte::ColBemerkung).toString() == text)
            return r;
    }
    return -1;
}

int Brauvorbereitung::freierPunktCode(Brauhelfer *bh, const QVariant &sudId)
{
    ModelMesswerte *mw = bh->modelMesswerte();
    QList<int> belegt;
    for (int r = 0; r < mw->rowCount(); ++r)
    {
        const int s = mw->data(r, ModelMesswerte::ColSchritt).toInt();
        if (s >= ModelMesswerte::SchrittVorbereitung && s < ModelMesswerte::SchrittVorbereitung + 100 &&
            mw->data(r, ModelMesswerte::ColSudID).toInt() == sudId.toInt() && !geloescht(mw, r, ModelMesswerte::ColDeleted))
            belegt.append(s);
    }
    for (int k = 0; k < 100; ++k)
        if (!belegt.contains(ModelMesswerte::SchrittVorbereitung + k))
            return ModelMesswerte::SchrittVorbereitung + k;
    return -1;
}

// ---------------------------------------------------------------------------------------------
// Rechnungen ext-s18c
// ---------------------------------------------------------------------------------------------

double Brauvorbereitung::leistungEffektiv(const QList<Zuordnung> &z, int einsatzBit, double faktorK, const QList<int> *anzahlAn)
{
    double kW = 0.0;
    for (int i = 0; i < z.size(); ++i)
    {
        const Zuordnung &e = z[i];
        if (!ModelGeraete::istHeizquelle(e.art) || !(e.einsatz & einsatzBit))
            continue;
        const int n = anzahlAn && i < anzahlAn->size() ? qBound(0, anzahlAn->at(i), e.anzahl) : e.anzahl;
        double eta = e.wirkungsgrad;
        if (eta <= 0.0)
            eta = ModelGeraete::wirkungsgradStandard(e.art).toDouble();
        if (eta <= 0.0)
            eta = 100.0;
        kW += n * e.leistung * eta / 100.0;
    }
    return kW * (faktorK > 0.0 ? faktorK : 1.0);
}

BierCalc::Gefaess Brauvorbereitung::topf(Brauhelfer *bh, int anlageRow, double volumen, bool deckel)
{
    BierCalc::Gefaess g;
    g.volumen = volumen;
    g.deckel = deckel;
    g.emissionsgrad = 0.3;
    g.durchmesser = anlageWert(bh, anlageRow, ModelAusruestung::ColSudpfanne_Durchmesser, 0.0);
    if (g.durchmesser <= 0.0 && volumen > 0.0)
        g.durchmesser = std::cbrt(4.0 * volumen * 1.25 / 3.14159265358979) * 10.0; // H = D, 80 % voll
    return g;
}

BierCalc::Gefaess Brauvorbereitung::behaelter(const Zuordnung &e, double fuellung, bool deckel)
{
    BierCalc::Gefaess g;
    g.volumen = fuellung;
    g.deckel = deckel;
    g.emissionsgrad = ModelGeraete::emissionsgrad(e.material);
    g.durchmesser = e.durchmesser;
    if (g.durchmesser <= 0.0 && e.volumen > 0.0)
        g.durchmesser = std::cbrt(4.0 * e.volumen / 3.14159265358979) * 10.0;     // H = D
    return g;
}

double Brauvorbereitung::ruheBisHitzefest(Brauhelfer *bh, int sudRow, int anlageRow, double maxTemperatur)
{
    const double tAusschlag = ausschlagTemperatur(bh, sudRow, anlageRow);
    if (tAusschlag <= maxTemperatur || maxTemperatur <= 0.0)
        return 0.0;
    ModelSud *ms = bh->modelSud();
    const double tAussen = ms->data(sudRow, ModelSud::ColAussentemperatur).toDouble();
    const BierCalc::Gefaess g = topf(bh, anlageRow, ms->data(sudRow, ModelSud::ColMengeSollKochende).toDouble(), false);
    const double faktor = anlageWert(bh, anlageRow, ModelAusruestung::ColWhirlpoolFaktor, 1.0);
    return BierCalc::abkuehlDauer(tAusschlag, maxTemperatur, g, tAussen, faktor, 600.0);
}

double Brauvorbereitung::dmsPotential(Brauhelfer *bh, int sudRow)
{
    ModelSud *ms = bh->modelSud();
    const int sudId = ms->data(sudRow, ModelSud::ColID).toInt();
    const double pfannevoll = ms->data(sudRow, ModelSud::ColMengeSollKochbeginn).toDouble();
    if (pfannevoll <= 0.0)
        return 0.0;
    ModelMalzschuettung *mm = bh->modelMalzschuettung();
    double mg = 0.0;
    for (int r = 0; r < mm->rowCount(); ++r)
    {
        if (geloescht(mm, r, ModelMalzschuettung::ColDeleted) || mm->data(r, ModelMalzschuettung::ColSudID).toInt() != sudId)
            continue;
        mg += mm->data(r, ModelMalzschuettung::Colerg_Menge).toDouble() *
              BierCalc::smmMalz(mm->data(r, ModelMalzschuettung::ColFarbe).toDouble());
    }
    return mg * 1000.0 * 0.8 / pfannevoll;   // 80 % Uebergang in die Wuerze [U]
}

BierCalc::DmsErgebnis Brauvorbereitung::dmsSchaetzung(const QList<Zuordnung> &z, Brauhelfer *bh, int sudRow, int anlageRow,
                                                       double deckelAb, double kochdauer)
{
    ModelSud *ms = bh->modelSud();
    BierCalc::DmsEingabe e;
    e.potential = dmsPotential(bh, sudRow);
    e.kochdauer = kochdauer >= 0.0 ? kochdauer : ms->data(sudRow, ModelSud::ColKochdauer).toDouble();
    e.whirlpool = ms->data(sudRow, ModelSud::ColNachisomerisierungszeit).toDouble();
    e.tAussen = ms->data(sudRow, ModelSud::ColAussentemperatur).toDouble();
    e.faktor = anlageWert(bh, anlageRow, ModelAusruestung::ColWhirlpoolFaktor, 1.0);
    const double vEnde = ms->data(sudRow, ModelSud::ColMengeSollKochende).toDouble();
    e.topf = topf(bh, anlageRow, vEnde, ms->data(sudRow, ModelSud::ColWhirlpoolDeckel).toBool());
    const int kuehlart = anlageRow < 0 ? 0 : bh->modelAusruestung()->data(anlageRow, ModelAusruestung::ColKuehlart).toInt();
    e.kuehler = kuehlart != static_cast<int>(ModelAusruestung::Kuehlart::OhneKuehler);
    e.deckelAb = deckelAb;
    if (!e.kuehler)
    {
        // groesster eingeplanter Gaerbehaelter mit der Fuellung nach Aufteilung
        const Bedarf b = bedarfGaerung(z, bh, sudRow, anlageRow);
        const Zuordnung *best = nullptr;
        for (const Zuordnung &x : z)
            if ((x.einsatz & ModelGeraete::EinsatzGaerung) && x.anzahl > 0 && ModelGeraete::istBehaelter(x.art) &&
                (!best || x.volumen > best->volumen))
                best = &x;
        const int n = qMax(1, b.benoetigt);
        if (best)
            e.behaelter = behaelter(*best, qMin(best->volumen, b.menge / n), true);
        else
        {
            e.behaelter.volumen = b.menge;
            e.behaelter.durchmesser = std::cbrt(4.0 * b.menge / 3.14159265358979) * 10.0;
            e.behaelter.emissionsgrad = 0.9;
            e.behaelter.deckel = true;
        }
    }
    return BierCalc::dms(e);
}

int Brauvorbereitung::dmsAmpel(const BierCalc::DmsErgebnis &r)
{
    const double mittel = (r.bierMin + r.bierMax) / 2.0;
    return mittel < 25.0 ? 0 : (mittel <= 45.0 ? 1 : 2);
}

int Brauvorbereitung::schalterCode(const Zuordnung &e)
{
    return ModelMesswerte::SchrittHeizquelle + e.geraetId.toInt();
}

QList<int> Brauvorbereitung::schalterVorschlag(const QList<Zuordnung> &z, int einsatzBit)
{
    QList<int> l;
    for (const Zuordnung &e : z)
        l << (ModelGeraete::istHeizquelle(e.art) && (e.einsatz & einsatzBit) ? qMax(0, e.anzahl) : 0);
    return l;
}

QList<int> Brauvorbereitung::schalterStand(const QList<Zuordnung> &z, Brauhelfer *bh, const QVariant &sudId,
                                           const QDateTime &bis, const QList<int> &standard)
{
    QList<int> l = standard;
    while (l.size() < z.size())
        l << 0;
    ModelMesswerte *mw = bh->modelMesswerte();
    for (int i = 0; i < z.size(); ++i)
    {
        if (!ModelGeraete::istHeizquelle(z[i].art))
            continue;
        for (int r : mw->zwischenwerte(sudId, schalterCode(z[i])))
        {
            if (mw->data(r, ModelMesswerte::ColZeitstempel).toDateTime() > bis)
                break;
            l[i] = qBound(0, mw->data(r, ModelMesswerte::ColWert).toInt(), z[i].vorhanden);
        }
    }
    return l;
}

QString Brauvorbereitung::schalterText(const QList<Zuordnung> &z, const QList<int> &anzahlAn)
{
    QStringList teile;
    for (int i = 0; i < z.size() && i < anzahlAn.size(); ++i)
        if (ModelGeraete::istHeizquelle(z[i].art) && anzahlAn[i] > 0)
            teile << (anzahlAn[i] > 1 ? QStringLiteral("%1 × %2").arg(anzahlAn[i]).arg(z[i].name) : z[i].name);
    return teile.join(QStringLiteral(" + "));
}

QString Brauvorbereitung::kochenEmpfehlung(const QList<Zuordnung> &z, Brauhelfer *bh, int sudRow, int anlageRow, double *kWNoetig)
{
    ModelSud *ms = bh->modelSud();
    const double verdampfung = ms->data(sudRow, ModelSud::ColVerdampfungsrate).toDouble();
    const double tAussen = ms->data(sudRow, ModelSud::ColAussentemperatur).toDouble();
    const BierCalc::Gefaess g = topf(bh, anlageRow, ms->data(sudRow, ModelSud::ColMengeSollKochbeginn).toDouble(), false);
    const double noetig = BierCalc::leistungKochen(verdampfung, g, tAussen);
    if (kWNoetig)
        *kWNoetig = noetig;
    // kleinste Kombination (nach Leistung) aus den eingeplanten Heizquellen, die reicht
    const QList<int> plan = schalterVorschlag(z, ModelGeraete::EinsatzKochen);
    QList<int> idx;
    for (int i = 0; i < z.size(); ++i)
        if (plan[i] > 0)
            idx << i;
    const double k = faktorK(bh, anlageRow);
    QList<int> beste;
    double besteKW = -1.0;
    const int n = idx.size();
    for (int maske = 1; maske < (1 << n) && n <= 6; ++maske)
    {
        // je Geraet 0..Anzahl: hier vereinfachend alle Stueck oder eines
        for (int variante = 0; variante < (1 << n); ++variante)
        {
            QList<int> an(z.size(), 0);
            for (int b = 0; b < n; ++b)
                if (maske & (1 << b))
                    an[idx[b]] = (variante & (1 << b)) ? 1 : plan[idx[b]];
            const double kW = leistungEffektiv(z, ModelGeraete::EinsatzKochen, k, &an);
            if (kW >= noetig && (besteKW < 0.0 || kW < besteKW))
            {
                besteKW = kW;
                beste = an;
            }
        }
    }
    const QLocale loc;
    QString s = tr("Zum Halten des Kochens (%1 L/h Verdampfung) reichen ≈ %2 kW").arg(loc.toString(verdampfung, 'f', 1), loc.toString(noetig, 'f', 1));
    if (besteKW > 0.0)
        s += tr(", z. B. %1 (%2 kW).").arg(schalterText(z, beste), loc.toString(besteKW, 'f', 1));
    else
        s += tr("; die eingeplanten Heizquellen reichen dafür nicht.");
    return s;
}

double Brauvorbereitung::deckelAb(Brauhelfer *bh, const QVariant &sudId)
{
    const QVariant v = bh->modelMesswerte()->wert(sudId, ModelMesswerte::SchrittKuehlen, ModelMesswerte::GroesseDeckelAb);
    return v.isValid() && v.toDouble() > 0.0 ? v.toDouble() : std::numeric_limits<double>::quiet_NaN();
}

QString Brauvorbereitung::dmsText(const QList<Zuordnung> &z, Brauhelfer *bh, int sudRow, int anlageRow, int *ampel, QStringList *vorschlaege)
{
    const QLocale loc;
    auto zahl0 = [&](double v) { return loc.toString(v, 'f', 0); };
    ModelSud *ms = bh->modelSud();
    const QVariant sudId = ms->data(sudRow, ModelSud::ColID);
    const double deckel = deckelAb(bh, sudId);
    const BierCalc::DmsErgebnis r = dmsSchaetzung(z, bh, sudRow, anlageRow, deckel);
    const int a = dmsAmpel(r);
    if (ampel)
        *ampel = a;
    const QString text = tr("≈ %1–%2 µg/L im Bier (Würze ≈ %3 µg/L; Wahrnehmung ab ≈ 30–60 µg/L)")
                             .arg(zahl0(r.bierMin), zahl0(r.bierMax), zahl0(r.wuerze));
    if (vorschlaege)
    {
        vorschlaege->clear();
        if (a >= 1)
        {
            auto bier = [](const BierCalc::DmsErgebnis &x) { return (x.bierMin + x.bierMax) / 2.0; };
            const double koch = ms->data(sudRow, ModelSud::ColKochdauer).toDouble();
            const double laenger = koch < 90.0 ? 90.0 : koch + 15.0;
            const BierCalc::DmsErgebnis rk = dmsSchaetzung(z, bh, sudRow, anlageRow, deckel, laenger);
            *vorschlaege << tr("%1 min statt %2 min kochen ⇒ ≈ %3 µg/L (Hopfengaben bleiben relativ zum Kochende)")
                                .arg(zahl0(laenger), zahl0(koch), zahl0(bier(rk)));
            const int kuehlart = anlageRow < 0 ? 0 : bh->modelAusruestung()->data(anlageRow, ModelAusruestung::ColKuehlart).toInt();
            if (kuehlart == static_cast<int>(ModelAusruestung::Kuehlart::OhneKuehler) && std::isnan(deckel))
            {
                const BierCalc::DmsErgebnis ro = dmsSchaetzung(z, bh, sudRow, anlageRow, 80.0);
                *vorschlaege << tr("Behälter bis 80 °C offen lassen ⇒ ≈ %1 µg/L (Infektionsrisiko!)").arg(zahl0(bier(ro)));
            }
            *vorschlaege << tr("sprudelnd kochen, Topf nicht abdecken (Heizleistung prüfen)");
        }
    }
    return text;
}

double Brauvorbereitung::faktorK(Brauhelfer *bh, int anlageRow)
{
    if (anlageRow < 0)
        return 1.0;
    return Kalibrierung::heizfaktor(bh, bh->modelAusruestung()->data(anlageRow, ModelAusruestung::ColName).toString());
}

double Brauvorbereitung::heizfaktorSud(Brauhelfer *bh, int sudRow, bool *geschaltet)
{
    if (geschaltet)
        *geschaltet = false;
    ModelSud *ms = bh->modelSud();
    ModelMesswerte *mw = bh->modelMesswerte();
    const QVariant sudId = ms->data(sudRow, ModelSud::ColID);
    const int anlageRow = anlageZeile(bh, sudRow);
    if (anlageRow < 0)
        return 0.0;
    const QList<Zuordnung> z = zuordnung(bh, sudRow, anlageRow);
    bool protokolliert = false;
    for (const Zuordnung &e : z)
        if (ModelGeraete::istHeizquelle(e.art) && !mw->zwischenwerte(sudId, schalterCode(e)).isEmpty())
            protokolliert = true;
    const double tAussen = ms->data(sudRow, ModelSud::ColAussentemperatur).toDouble();

    struct Abschnitt { int schritt; int bit; double volumen; double ziel; double cZusatz; };
    QList<Abschnitt> abschnitte;
    // Aufheizen zum Kochen
    {
        const QVariant v = mw->wert(sudId, ModelMesswerte::SchrittKochbeginn, ModelMesswerte::GroesseVolumen);
        abschnitte.append({ModelMesswerte::SchrittKochen, ModelGeraete::EinsatzKochen,
                           v.isValid() ? v.toDouble() : ms->data(sudRow, ModelSud::ColWuerzemengeKochbeginn).toDouble(), 99.5, 0.0});
    }
    // Hauptguss aufheizen (Einmaischtemperatur aus der ersten Maischplan-Zeile)
    {
        ModelMaischplan *mp = bh->modelMaischplan();
        for (int r = 0; r < mp->rowCount(); ++r)
        {
            if (mp->data(r, ModelMaischplan::ColDeleted).toBool() || mp->data(r, ModelMaischplan::ColSudID) != sudId)
                continue;
            if (static_cast<Brauhelfer::RastTyp>(mp->data(r, ModelMaischplan::ColTyp).toInt()) == Brauhelfer::RastTyp::Einmaischen)
                abschnitte.append({ModelMesswerte::SchrittHauptguss, ModelGeraete::EinsatzHauptguss,
                                   mp->data(r, ModelMaischplan::ColMengeWasser).toDouble(), mp->data(r, ModelMaischplan::ColTempWasser).toDouble(), 0.0});
            break;
        }
    }
    QVector<double> werte;
    for (const Abschnitt &a : abschnitte)
    {
        const int startSchritt = a.schritt == ModelMesswerte::SchrittKochen ? static_cast<int>(ModelMesswerte::SchrittKochbeginn) : a.schritt;
        const QVariant t0 = mw->wert(sudId, startSchritt, ModelMesswerte::GroesseTemperatur);
        const QVariant dauer = mw->wert(sudId, a.schritt, ModelMesswerte::GroesseDauerAufheizen);
        const QVariant beginn = mw->wert(sudId, a.schritt, ModelMesswerte::GroesseBeginnAufheizen);
        if (!t0.isValid() || !dauer.isValid() || dauer.toDouble() <= 0.0 || a.volumen <= 0.0 || t0.toDouble() >= a.ziel - 1.0)
            continue;
        const QDateTime b = beginn.isValid() ? ModelMesswerte::wertZeit(beginn).addSecs(1) : QDateTime();
        const QList<int> plan = schalterVorschlag(z, a.bit);
        const QList<int> stand = b.isValid() ? schalterStand(z, bh, sudId, b, plan) : plan;
        const double nominal = leistungEffektiv(z, a.bit, 1.0, &stand);
        if (nominal <= 0.0)
            continue;
        const BierCalc::Gefaess g = topf(bh, anlageRow, a.volumen, false);
        // gemessene Leistung: Bisektion auf aufheizdauer(P) = Dauer (Dauer faellt mit P)
        double lo = 0.05, hi = 60.0;
        for (int i = 0; i < 60; ++i)
        {
            const double mitte = 0.5 * (lo + hi);
            const double d = BierCalc::aufheizdauer(t0.toDouble(), a.ziel, mitte, g, tAussen, a.cZusatz);
            if (d < 0.0 || d > dauer.toDouble())
                lo = mitte;
            else
                hi = mitte;
        }
        werte.append(0.5 * (lo + hi) / nominal);
    }
    if (werte.isEmpty())
        return 0.0;
    if (geschaltet)
        *geschaltet = protokolliert;
    return Kalibrierung::median(werte);
}
