#include "plausibilitaet.h"
#include <QLocale>
#include <QStringList>
#include <QtMath>
#include <cmath>
#include "modelmesswerte.h"
#include "modelsud.h"

Plausibilitaet::Bereich Plausibilitaet::bereich(double min, double max, const QString &einheit, int dezimalen)
{
    Bereich b;
    b.min = min;
    b.max = max;
    b.einheit = einheit;
    b.dezimalen = dezimalen;
    return b;
}

Plausibilitaet::Bereich Plausibilitaet::aussentemperatur()     { return bereich(-30, 45, QStringLiteral("°C")); }
Plausibilitaet::Bereich Plausibilitaet::temperaturHeiss()      { return bereich(0, 100, QStringLiteral("°C")); }
Plausibilitaet::Bereich Plausibilitaet::temperaturGaerung()    { return bereich(-5, 40, QStringLiteral("°C")); }
Plausibilitaet::Bereich Plausibilitaet::restextrakt()          { return bereich(-2, 25, QStringLiteral("°P")); }
Plausibilitaet::Bereich Plausibilitaet::druck()                { return bereich(0, 6, QStringLiteral("bar"), 2); }
Plausibilitaet::Bereich Plausibilitaet::geraetVolumen()        { return bereich(0.5, 500, QStringLiteral("L")); }
Plausibilitaet::Bereich Plausibilitaet::geraetDurchmesser()    { return bereich(5, 150, QStringLiteral("cm")); }
Plausibilitaet::Bereich Plausibilitaet::geraetHoehe()          { return bereich(5, 200, QStringLiteral("cm")); }
Plausibilitaet::Bereich Plausibilitaet::heizLeistung()         { return bereich(0.1, 20, QStringLiteral("kW"), 2); }
Plausibilitaet::Bereich Plausibilitaet::wirkungsgrad()         { return bereich(10, 100, QStringLiteral("%"), 0); }
Plausibilitaet::Bereich Plausibilitaet::heizleistungEffektiv() { return bereich(0.5, 20, QStringLiteral("kW"), 2); }

Plausibilitaet::Bereich Plausibilitaet::messwert(int schritt, int groesse, double maxVolumen)
{
    const bool maischschritt = schritt >= ModelMesswerte::SchrittMaischschritt && schritt < ModelMesswerte::SchrittHopfengabe;
    const bool dekoktion = schritt >= ModelMesswerte::SchrittDekoktion && schritt < ModelMesswerte::SchrittHeizquelle;
    switch (groesse)
    {
    case ModelMesswerte::GroesseTemperatur:
    case ModelMesswerte::GroesseZwischenwert:
        if (schritt == ModelMesswerte::SchrittAussentemperatur)
            return aussentemperatur();
        if (schritt == ModelMesswerte::SchrittKuehlen || schritt == ModelMesswerte::SchrittAnstellen || schritt == ModelMesswerte::SchrittAbfuellen)
            return temperaturGaerung();
        return temperaturHeiss();
    case ModelMesswerte::GroesseVolumen:
    {
        Bereich b = bereich(0.1, maxVolumen > 0 ? maxVolumen * 1.1 : 500.0, QStringLiteral("L"));
        b.abweichungRel = 0.3;
        return b;
    }
    case ModelMesswerte::GroesseExtrakt:
    {
        if (schritt == ModelMesswerte::SchrittAbfuellen)
            return restextrakt();
        Bereich b = bereich(0, 35, QStringLiteral("°P"));
        b.abweichungAbs = 4.0;
        return b;
    }
    case ModelMesswerte::GroesseMasse:
    {
        Bereich b = bereich(0.01, 100, QStringLiteral("kg"), 2);
        b.abweichungRel = 0.2;
        return b;
    }
    case ModelMesswerte::GroesseDeckelAb:
        return bereich(60, 100, QStringLiteral("°C"), 0);
    case ModelMesswerte::GroesseDauerAufheizen:
        return bereich(0, 240, QStringLiteral("min"), 0);
    case ModelMesswerte::GroesseDauerRast:
        return bereich(0, 180, QStringLiteral("min"), 0);
    case ModelMesswerte::GroesseDauer:
        if (schritt == ModelMesswerte::SchrittLaeuterruhe || maischschritt || dekoktion)
            return bereich(0, 180, QStringLiteral("min"), 0);
        if (schritt == ModelMesswerte::SchrittWhirlpool)
            return bereich(0, 120, QStringLiteral("min"), 0);
        if (schritt == ModelMesswerte::SchrittKuehlen)
            return bereich(0, 2880, QStringLiteral("min"), 0);
        return bereich(0, 300, QStringLiteral("min"), 0);
    default:
        return Bereich();
    }
}

Plausibilitaet::Bereich Plausibilitaet::sudSpalte(int col)
{
    switch (col)
    {
    case ModelSud::ColAussentemperatur:
        return aussentemperatur();
    case ModelSud::ColWhirlpoolEndtemperatur:
        return temperaturHeiss();
    case ModelSud::ColTemperaturJungbier:
    case ModelSud::ColTemperaturKarbonisierung:
        return temperaturGaerung();
    case ModelSud::ColSW:
    case ModelSud::ColSWIst:
    case ModelSud::ColSWKochbeginn:
    case ModelSud::ColSWKochende:
    case ModelSud::ColSWAnstellen:
        return bereich(0, 35, QStringLiteral("°P"));
    case ModelSud::ColSWSchnellgaerprobe:
    case ModelSud::ColSWJungbier:
        return restextrakt();
    case ModelSud::ColMenge:
    case ModelSud::ColWuerzemengeKochbeginn:
    case ModelSud::ColWuerzemengeVorHopfenseihen:
    case ModelSud::ColWuerzemengeKochende:
    case ModelSud::ColWuerzemengeAnstellen:
    case ModelSud::ColWuerzemengeAnstellenTotal:
    case ModelSud::ColJungbiermengeAbfuellen:
        return bereich(0, 500, QStringLiteral("L"));
    case ModelSud::ColPhMaische:
    case ModelSud::ColPhMaischeSoll:
    case ModelSud::ColPhMalz:
        return bereich(4.0, 7.0, QString(), 2);
    case ModelSud::ColSudhausausbeute:
        return bereich(30, 95, QStringLiteral("%"));
    case ModelSud::ColVerdampfungsrate:
    case ModelSud::ColVerdampfungsrateIst:
        return bereich(0, 15, QStringLiteral("L/h"));
    case ModelSud::ColVergaerungsgrad:
    case ModelSud::ColsEVG:
        return bereich(40, 100, QStringLiteral("%"));
    case ModelSud::ColKochdauer:
        return bereich(0, 240, QStringLiteral("min"), 0);
    case ModelSud::ColCO2:
        return bereich(0, 10, QStringLiteral("g/L"));
    case ModelSud::ColSpundungsdruck:
        return druck();
    default:
        return Bereich();
    }
}

QString Plausibilitaet::pruefe(const Bereich &b, double wert, const QString &name, const QVariant &soll)
{
    if (!b.gueltig() || qIsNaN(wert))
        return QString();
    const QLocale loc;
    auto zahl = [&](double v) { return loc.toString(v, 'f', b.dezimalen); };
    auto grenze = [&](double v) { return loc.toString(v, 'f', qFuzzyCompare(v, std::round(v)) || v == 0.0 ? 0 : b.dezimalen); };
    const QString einheit = b.einheit.isEmpty() ? QString() : QStringLiteral(" ") + b.einheit;
    if ((!qIsNaN(b.min) && wert < b.min) || (!qIsNaN(b.max) && wert > b.max))
        return tr("%1: %2%3 (üblich %4 … %5%3)").arg(name, zahl(wert), einheit, grenze(b.min), grenze(b.max));
    bool okSoll = false;
    const double s = soll.isValid() && !soll.isNull() ? soll.toDouble(&okSoll) : 0.0;
    if (okSoll && s > 0)
    {
        const double d = qAbs(wert - s);
        if ((!qIsNaN(b.abweichungAbs) && d > b.abweichungAbs) || (!qIsNaN(b.abweichungRel) && d > b.abweichungRel * s))
            return tr("%1: %2%3 weicht stark vom Sollwert %4%3 ab").arg(name, zahl(wert), einheit, zahl(s));
    }
    return QString();
}

QString Plausibilitaet::frageText(const QStringList &zeilen)
{
    return tr("Ungewöhnlicher Wert – vielleicht ein Tippfehler?") + QStringLiteral("\n\n• ") +
           zeilen.join(QStringLiteral("\n• ")) + QStringLiteral("\n\n") + tr("Ist der Wert wirklich richtig?");
}
