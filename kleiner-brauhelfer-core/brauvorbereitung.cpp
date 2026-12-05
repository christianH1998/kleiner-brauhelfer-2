#include "brauvorbereitung.h"
#include <QLocale>
#include <QtMath>
#include <algorithm>
#include "brauhelfer.h"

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
            w << tr("%1 ist nur bis %2 °C hitzefest, beim Ausschlagen ohne Kühler hat die Würze ≈ %3 °C: Whirlpoolruhe verlängern oder anderen Behälter wählen.")
                     .arg(e.name, zahl(e.maxTemperatur, 0), zahl(tAusschlag, 0));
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
