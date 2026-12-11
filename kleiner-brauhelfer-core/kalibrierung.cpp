#include "kalibrierung.h"
#include "brauhelfer.h"
#include "brauvorbereitung.h"
#include "modelsud.h"
#include "modelmesswerte.h"
#include "modelausruestung.h"
#include "modelhefegaben.h"
#include "biercalc.h"
#include <QObject>
#include <QLocale>
#include <algorithm>
#include <cmath>

double Kalibrierung::median(QVector<double> werte)
{
    if (werte.isEmpty())
        return 0.0;
    std::sort(werte.begin(), werte.end());
    const int n = werte.size();
    return n % 2 ? werte[n / 2] : (werte[n / 2 - 1] + werte[n / 2]) / 2.0;
}

void Kalibrierung::plausibel(Parameter parameter, double &min, double &max)
{
    // Plausibilitaetsbereiche (Annahme, Pruefliste fachmodelle.md §8)
    switch (parameter)
    {
    case Ausbeute: min = 30.0; max = 95.0; break;
    case Verdampfung: min = 0.1; max = 50.0; break;
    case Treberaufnahme: min = 0.4; max = 1.6; break;
    case Heizleistung: min = 0.5; max = 30.0; break;
    case HefeVergaerungsgrad: min = 40.0; max = 100.0; break;
    case Heizfaktor: min = 0.3; max = 2.0; break;
    }
}

QString Kalibrierung::name(Parameter parameter)
{
    switch (parameter)
    {
    case Ausbeute: return QObject::tr("Effektive Ausbeute");
    case Verdampfung: return QObject::tr("Verdampfungsrate");
    case Treberaufnahme: return QObject::tr("Treberaufnahme");
    case Heizleistung: return QObject::tr("Heizleistung");
    case HefeVergaerungsgrad: return QObject::tr("Vergärungsgrad");
    case Heizfaktor: return QObject::tr("Faktor Heizquellen");
    }
    return QString();
}

QString Kalibrierung::einheit(Parameter parameter)
{
    switch (parameter)
    {
    case Ausbeute: return QStringLiteral("%");
    case Verdampfung: return QStringLiteral("L/h");
    case Treberaufnahme: return QStringLiteral("L/kg");
    case Heizleistung: return QStringLiteral("kW");
    case HefeVergaerungsgrad: return QStringLiteral("%");
    case Heizfaktor: return QStringLiteral("×");
    }
    return QString();
}

int Kalibrierung::dezimalstellen(Parameter parameter)
{
    return (parameter == Treberaufnahme || parameter == Heizfaktor) ? 2 : (parameter == HefeVergaerungsgrad ? 0 : 1);
}

QString Kalibrierung::einzigeHefe(const Brauhelfer* bh, const QVariant &sudId)
{
    ModelHefegaben* model = bh->modelHefegaben();
    QString name;
    for (int row = 0; row < model->rowCount(); ++row)
    {
        if (model->data(row, ModelHefegaben::ColSudID) != sudId || model->data(row, ModelHefegaben::ColDeleted).toBool())
            continue;
        const QString n = model->data(row, ModelHefegaben::ColName).toString();
        if (name.isEmpty())
            name = n;
        else if (n != name)
            return QString();
    }
    return name;
}

bool Kalibrierung::wertSud(const Brauhelfer* bh, int row, Parameter parameter, double &wert, bool &gemessen, bool &schuettungGemessen)
{
    ModelSud* ms = bh->modelSud();
    ModelMesswerte* mw = bh->modelMesswerte();
    const QVariant id = ms->data(row, ModelSud::ColID);
    auto hat = [&](int schritt, int groesse) { return mw->wert(id, schritt, groesse).isValid(); };
    schuettungGemessen = hat(ModelMesswerte::SchrittSchuettung, ModelMesswerte::GroesseMasse);
    wert = 0.0;
    gemessen = false;
    switch (parameter)
    {
    case Ausbeute:
        wert = ms->data(row, ModelSud::Colerg_EffektiveAusbeute).toDouble();
        gemessen = hat(ModelMesswerte::SchrittAnstellen, ModelMesswerte::GroesseVolumen) && hat(ModelMesswerte::SchrittAnstellen, ModelMesswerte::GroesseExtrakt);
        return wert > 0.0;
    case Verdampfung:
        wert = ms->data(row, ModelSud::ColVerdampfungsrateIst).toDouble();
        gemessen = hat(ModelMesswerte::SchrittKochbeginn, ModelMesswerte::GroesseVolumen) && hat(ModelMesswerte::SchrittVorHopfenseihen, ModelMesswerte::GroesseVolumen);
        return wert > 0.0;
    case Treberaufnahme:
    {
        // Wie Wasserrechnung: Kochbeginn = HG + NG - T * S - KorrekturWasser
        // => T = (HG + NG - KorrekturWasser - V_Kochbeginn) / S; nur mit Messwerten
        const QVariant hg = mw->wert(id, ModelMesswerte::SchrittHauptguss, ModelMesswerte::GroesseVolumen);
        const QVariant ng = mw->wert(id, ModelMesswerte::SchrittNachguss, ModelMesswerte::GroesseVolumen);
        const QVariant kb = mw->wert(id, ModelMesswerte::SchrittKochbeginn, ModelMesswerte::GroesseVolumen);
        if (!hg.isValid() || !ng.isValid() || !kb.isValid())
            return false;
        gemessen = true;
        const QVariant s = mw->wert(id, ModelMesswerte::SchrittSchuettung, ModelMesswerte::GroesseMasse);
        const double schuettung = s.isValid() ? s.toDouble() : ms->data(row, ModelSud::Colerg_S_Gesamt).toDouble();
        if (schuettung <= 0.0)
            return false;
        const double korrektur = ms->dataAnlage(row, ModelAusruestung::ColKorrekturWasser).toDouble();
        wert = (hg.toDouble() + ng.toDouble() - korrektur - ms->data(row, ModelSud::ColWuerzemengeKochbeginn).toDouble()) / schuettung;
        return std::isfinite(wert);
    }
    case Heizleistung:
    {
        // Aufheizen zum Kochen: Temperatur vor dem Aufheizen und gemessene Aufheizdauer bis 100 °C;
        // Menge = Wuerzemenge Kochbeginn (Messwert bzw. Braudaten)
        const QVariant t = mw->wert(id, ModelMesswerte::SchrittKochbeginn, ModelMesswerte::GroesseTemperatur);
        const QVariant dauer = mw->wert(id, ModelMesswerte::SchrittKochen, ModelMesswerte::GroesseDauerAufheizen);
        if (!t.isValid() || !dauer.isValid())
            return false;
        gemessen = true;
        wert = BierCalc::heizleistung(ms->data(row, ModelSud::ColWuerzemengeKochbeginn).toDouble(), 100.0 - t.toDouble(), dauer.toDouble());
        return wert > 0.0;
    }
    case Heizfaktor:
    {
        // ext-s18c: Aufheizabschnitte mit Schalterstellung; gemessen = Schalter protokolliert
        wert = Brauvorbereitung::heizfaktorSud(const_cast<Brauhelfer*>(bh), row, &gemessen);
        return wert > 0.0;
    }
    case HefeVergaerungsgrad:
    {
        // scheinbarer Vergaerungsgrad; Endvergaerung zuverlaessig nur mit Schnellgaerprobe
        if (static_cast<Brauhelfer::SudStatus>(ms->data(row, ModelSud::ColStatus).toInt()) < Brauhelfer::SudStatus::Abgefuellt
            && !ms->data(row, ModelSud::ColSchnellgaerprobeAktiv).toBool())
            return false;
        gemessen = ms->data(row, ModelSud::ColSchnellgaerprobeAktiv).toBool();
        wert = ms->data(row, ModelSud::ColsEVG).toDouble();
        return wert > 0.0;
    }
    }
    return false;
}

Kalibrierung::Ergebnis Kalibrierung::berechne(const Brauhelfer* bh, const QString &anlage, Parameter parameter, Methode methode,
                                              int anzahlSude, bool nurGemessen)
{
    Ergebnis erg;
    ModelSud* ms = bh->modelSud();
    double pmin = 0.0, pmax = 0.0;
    plausibel(parameter, pmin, pmax);
    const int dez = dezimalstellen(parameter);

    // gebraute Sude der Anlage, neueste zuerst
    QVector<int> rows;
    for (int row = 0; row < ms->rowCount(); ++row)
    {
        if (ms->data(row, ModelSud::ColDeleted).toBool())
            continue;
        if (parameter == HefeVergaerungsgrad ? einzigeHefe(bh, ms->data(row, ModelSud::ColID)) != anlage
                                             : ms->data(row, ModelSud::ColAnlage).toString() != anlage)
            continue;
        if (static_cast<Brauhelfer::SudStatus>(ms->data(row, ModelSud::ColStatus).toInt()) == Brauhelfer::SudStatus::Rezept)
            continue;
        rows.append(row);
    }
    std::stable_sort(rows.begin(), rows.end(), [ms](int a, int b) {
        return ms->data(a, ModelSud::ColBraudatum).toDateTime() > ms->data(b, ModelSud::ColBraudatum).toDateTime();
    });

    QVector<int> kandidaten;
    // ext-s22: Teile eines geteilten Suds (gleicher Brauzeitpunkt, gleicher Wert) nur einmal werten
    QVector<QPair<QDateTime, double>> gezaehlt;
    auto teilVon = [&gezaehlt](const QDateTime &zeit, double wert) {
        if (!zeit.isValid())
            return false;
        for (const auto &g : std::as_const(gezaehlt))
            if (g.first == zeit && std::fabs(g.second - wert) <= 1e-6 * qMax(1.0, std::fabs(wert)))
                return true;
        return false;
    };
    for (int row : rows)
    {
        Eintrag e;
        e.sudRow = row;
        e.sudId = ms->data(row, ModelSud::ColID);
        e.sudname = ms->data(row, ModelSud::ColSudname).toString();
        e.braudatum = ms->data(row, ModelSud::ColBraudatum).toDate();
        const bool ok = wertSud(bh, row, parameter, e.wert, e.gemessen, e.schuettungGemessen);
        if (ms->data(row, ModelSud::ColAusbeuteIgnorieren).toBool() && parameter != HefeVergaerungsgrad)
        {
            e.status = Ignoriert;
            e.grund = QObject::tr("für Durchschnitt ignoriert");
        }
        else if (!ok)
        {
            e.status = Ungueltig;
            if (parameter == Treberaufnahme)
                e.grund = QObject::tr("Messwerte Hauptguss, Nachguss oder Kochbeginn fehlen");
            else if (parameter == Heizleistung)
                e.grund = QObject::tr("Messwerte Temperatur vor dem Aufheizen oder Aufheizdauer fehlen");
            else if (parameter == Heizfaktor)
                e.grund = QObject::tr("kein Aufheizabschnitt mit Temperatur, Dauer und Heizquellen");
            else if (parameter == HefeVergaerungsgrad)
                e.grund = QObject::tr("noch nicht abgefüllt, keine Schnellgärprobe");
            else
                e.grund = QObject::tr("kein Wert");
        }
        else if (e.wert < pmin || e.wert > pmax)
        {
            e.status = Ungueltig;
            e.grund = QObject::tr("außerhalb %1 – %2 %3").arg(QLocale().toString(pmin, 'f', dez), QLocale().toString(pmax, 'f', dez), einheit(parameter));
        }
        else if (teilVon(ms->data(row, ModelSud::ColBraudatum).toDateTime(), e.wert))
        {
            e.status = Ignoriert;
            e.grund = QObject::tr("Teil eines geteilten Suds, schon gezählt");
        }
        else if (nurGemessen && !e.gemessen)
        {
            e.status = OhneMesswerte;
            e.grund = parameter == HefeVergaerungsgrad ? QObject::tr("ohne Schnellgärprobe") : QObject::tr("ohne Messwerte (Altbestand)");
        }
        else
        {
            gezaehlt.append(qMakePair(ms->data(row, ModelSud::ColBraudatum).toDateTime(), e.wert));
            ++erg.verfuegbar;
            if (kandidaten.size() < anzahlSude)
            {
                e.status = Verwendet;
                kandidaten.append(erg.eintraege.size());
            }
            else
            {
                e.status = Aelter;
                e.grund = QObject::tr("älter als die letzten %1 Sude").arg(anzahlSude);
            }
        }
        erg.eintraege.append(e);
    }

    // Ausreisser ueber Median +/- k * normierte MAD
    QVector<double> werte;
    for (int i : kandidaten)
        werte.append(erg.eintraege[i].wert);
    const double med = median(werte);
    QVector<double> abw;
    for (double w : werte)
        abw.append(std::fabs(w - med));
    erg.mad = 1.4826 * median(abw);
    if (werte.size() >= 3 && erg.mad > 0.0)
    {
        for (int i : kandidaten)
        {
            Eintrag &e = erg.eintraege[i];
            if (std::fabs(e.wert - med) > AusreisserK * erg.mad)
            {
                e.status = Ausreisser;
                e.grund = QObject::tr("Ausreißer (Median %1, zulässige Abweichung %2)")
                              .arg(QLocale().toString(med, 'f', dez), QLocale().toString(AusreisserK * erg.mad, 'f', dez));
                ++erg.ausreisser;
            }
        }
    }

    QVector<double> verwendet;
    for (int i : kandidaten)
    {
        const Eintrag &e = erg.eintraege[i];
        if (e.status != Verwendet)
            continue;
        verwendet.append(e.wert);
        if (!e.gemessen)
            ++erg.altbestand;
    }
    erg.anzahl = verwendet.size();
    if (erg.anzahl > 0)
    {
        double summe = 0.0;
        for (double w : verwendet)
            summe += w;
        erg.mittelwert = summe / erg.anzahl;
        erg.median = median(verwendet);
        erg.wert = methode == Mittelwert ? erg.mittelwert : erg.median;
    }
    return erg;
}

double Kalibrierung::heizfaktor(const Brauhelfer* bh, const QString &anlage)
{
    ModelAusruestungHistorie* m = bh->modelAusruestungHistorie();
    QDateTime neuest;
    double wert = 1.0;
    for (int row = 0; row < m->rowCount(); ++row)
    {
        if (m->data(row, ModelAusruestungHistorie::ColDeleted).toBool() ||
            m->data(row, ModelAusruestungHistorie::ColParameter).toInt() != Heizfaktor ||
            m->data(row, ModelAusruestungHistorie::ColAnlage).toString() != anlage)
            continue;
        const QDateTime d = m->data(row, ModelAusruestungHistorie::ColDatum).toDateTime();
        const double w = m->data(row, ModelAusruestungHistorie::ColWertNeu).toDouble();
        if (w > 0.0 && (!neuest.isValid() || d >= neuest))
        {
            neuest = d;
            wert = w;
        }
    }
    return wert;
}
