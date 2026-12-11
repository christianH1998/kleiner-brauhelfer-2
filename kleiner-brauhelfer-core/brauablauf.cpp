#include "brauablauf.h"
#include "brauhelfer.h"
#include "biercalc.h"
#include "brauvorbereitung.h"
#include <QLocale>
#include <QMap>
#include <algorithm>
#include <cmath>

namespace
{

QList<int> zeilenSud(const SqlTableModel *m, int colSud, int colDeleted, const QVariant &sudId)
{
    QList<int> liste;
    const int id = sudId.toInt();
    for (int r = 0; r < m->rowCount(); ++r)
        if (m->data(r, colSud).toInt() == id && !m->data(r, colDeleted).toBool())
            liste.append(r);
    return liste;
}

QString zahl(double wert, int dez)
{
    return QLocale().toString(wert, 'f', dez);
}

QString grad(double t)
{
    // ganze Grad, sonst eine Nachkommastelle (z. B. Einmaischwasser 52,5 °C)
    const bool ganz = std::fabs(t - std::round(t)) < 0.05;
    return zahl(t, ganz ? 0 : 1) + QStringLiteral(" °C");
}

QString minuten(double m)
{
    return zahl(m, 0) + QStringLiteral(" min");
}

// lange Dauer als "x h y min" (ext-s18c)
QString stunden(double m)
{
    if (m < 120.0)
        return minuten(m);
    const int g = qRound(m);
    return g % 60 == 0 ? QStringLiteral("%1 h").arg(g / 60) : QStringLiteral("%1 h %2 min").arg(g / 60).arg(g % 60);
}

int standardMethode(int groesse)
{
    switch (groesse)
    {
    case ModelMesswerte::GroesseVolumen: return ModelMesswerte::MethodeMessstab;
    case ModelMesswerte::GroesseExtrakt: return ModelMesswerte::MethodeSpindel;
    case ModelMesswerte::GroesseTemperatur:
    case ModelMesswerte::GroesseZwischenwert: return ModelMesswerte::MethodeThermometer;
    case ModelMesswerte::GroesseMasse: return ModelMesswerte::MethodeWaage;
    default: return ModelMesswerte::MethodeEingabe;
    }
}

// Weitere Zutat "Name Menge Einheit"; erg_Menge ist in g bzw. ml gespeichert
QString zutatZeile(const ModelWeitereZutatenGaben *mz, int r)
{
    const QString einheiten[] = {Brauablauf::tr("kg"), Brauablauf::tr("g"), Brauablauf::tr("mg"),
                                 Brauablauf::tr("Stk"), Brauablauf::tr("L"), Brauablauf::tr("mL")};
    const int ei = mz->data(r, ModelWeitereZutatenGaben::ColEinheit).toInt();
    double menge = mz->data(r, ModelWeitereZutatenGaben::Colerg_Menge).toDouble();
    if (ei == static_cast<int>(Brauhelfer::Einheit::Kg) || ei == static_cast<int>(Brauhelfer::Einheit::l))
        menge /= 1000.0;
    else if (ei == static_cast<int>(Brauhelfer::Einheit::mg))
        menge *= 1000.0;
    return mz->data(r, ModelWeitereZutatenGaben::ColName).toString() + QStringLiteral(" ") +
           zahl(menge, ei == static_cast<int>(Brauhelfer::Einheit::Stk) ? 0 : 1) + QStringLiteral(" ") +
           ((ei >= 0 && ei < 6) ? einheiten[ei] : QString());
}

int aufheizMinuten(double von, double nach, double rate)
{
    if (nach <= von || rate <= 0.0)
        return 0;
    return qRound((nach - von) / rate);
}

} // namespace

QString Brauablauf::phaseText(Phase phase)
{
    switch (phase)
    {
    case Phase::Start: return tr("Start");
    case Phase::Hauptguss: return tr("Hauptguss");
    case Phase::Maischen: return tr("Maischen");
    case Phase::Laeutern: return tr("Läutern");
    case Phase::Kochen: return tr("Kochen");
    case Phase::Whirlpool: return tr("Whirlpool");
    case Phase::Kuehlen: return tr("Kühlen");
    case Phase::Anstellen: return tr("Anstellen");
    case Phase::Abschluss: return tr("Abschluss");
    }
    return QString();
}

QString Brauablauf::artText(Art art)
{
    switch (art)
    {
    case Art::Messung: return tr("Messung");
    case Art::Handlung: return tr("Handlung");
    case Art::Aufheizen: return tr("Aufheizen");
    case Art::Countdown: return tr("Countdown");
    case Art::Stoppuhr: return tr("Stoppuhr");
    }
    return QString();
}

QList<Brauablauf::Schritt> Brauablauf::erzeugen(Brauhelfer *bh, int sudRow, const Einstellungen &e)
{
    QList<Schritt> liste;
    ModelSud *ms = bh->modelSud();
    if (sudRow < 0 || sudRow >= ms->rowCount())
        return liste;
    ModelMesswerte *mw = bh->modelMesswerte();
    const QVariant sudId = ms->data(sudRow, ModelSud::ColID);
    const QString L = tr("L"), P = QStringLiteral("°P"), C = QStringLiteral("°C"), kg = tr("kg"), min = tr("min");
    auto sud = [&](int col) { return ms->data(sudRow, col); };
    auto anlage = [&](int col) { return ms->dataAnlage(sudRow, col).toDouble(); };
    auto gemessen = [&](int schritt, int groesse) { return mw->wert(sudId, schritt, groesse); };
    auto eingabe = [](int schritt, int groesse, const QString &text, const QString &einheit, int dez,
                      const QVariant &soll, int hilfe = HilfeKeine) {
        return Eingabe{schritt, groesse, text, einheit, dez, soll, hilfe, standardMethode(groesse), false, QString()};
    };
    auto sollTemp = [&](double t) { return Soll{tr("Temperatur"), grad(t) + QStringLiteral(" (±") + zahl(e.toleranz, 0) + QStringLiteral(" K)")}; };
    auto sollDauer = [&](double m) { return Soll{tr("Dauer"), minuten(m)}; };
    // Fuellhoehe in einem Zylinder (Durchmesser/Hoehe cm): "x cm hoch, y cm von oben"
    auto fuellhoehe = [&](double liter, int colD, int colH) -> QString {
        const double d = anlage(colD);
        if (d <= 0.0 || liter <= 0.0)
            return QString();
        const double unten = liter * 1000.0 / (M_PI * d * d / 4.0);
        const double h = anlage(colH);
        QString s = tr("%1 cm hoch").arg(zahl(unten, 1));
        if (h > unten)
            s += tr(", %1 cm von oben").arg(zahl(h - unten, 1));
        return s;
    };
    auto sollMenge = [&](const QString &text, double liter, int colD = -1, int colH = -1, bool heiss = false) {
        QString w = zahl(liter, 1) + QStringLiteral(" ") + L;
        if (colD >= 0)
        {
            const double v = heiss ? BierCalc::volumenWasser(20.0, 100.0, liter) : liter;
            const QString f = fuellhoehe(v, colD, colH);
            if (!f.isEmpty())
                w += heiss ? tr(" (heiß %1 L: %2)").arg(zahl(v, 1), f) : QStringLiteral(" (") + f + QStringLiteral(")");
        }
        return Soll{text, w};
    };
    auto sollExtrakt = [&](const QString &text, double p) {
        return Soll{text, zahl(p, 1) + QStringLiteral(" °P / ") + zahl(BierCalc::platoToBrix(p), 1) + QStringLiteral(" °Brix")};
    };

    // Rohdaten des Suds
    const double hg = sud(ModelSud::Colerg_WHauptguss).toDouble();
    const double ng = sud(ModelSud::Colerg_WNachguss).toDouble();
    const double kochdauer = sud(ModelSud::ColKochdauer).toDouble();
    const double nachiso = sud(ModelSud::ColNachisomerisierungszeit).toDouble();
    ModelMaischplan *mp = bh->modelMaischplan();
    const QList<int> rasten = zeilenSud(mp, ModelMaischplan::ColSudID, ModelMaischplan::ColDeleted, sudId);
    ModelHopfengaben *mh = bh->modelHopfengaben();
    const QList<int> hopfen = zeilenSud(mh, ModelHopfengaben::ColSudID, ModelHopfengaben::ColDeleted, sudId);
    ModelWeitereZutatenGaben *mz = bh->modelWeitereZutatenGaben();
    const QList<int> zutaten = zeilenSud(mz, ModelWeitereZutatenGaben::ColSudID, ModelWeitereZutatenGaben::ColDeleted, sudId);
    ModelMalzschuettung *mm = bh->modelMalzschuettung();
    const QList<int> malze = zeilenSud(mm, ModelMalzschuettung::ColSudID, ModelMalzschuettung::ColDeleted, sudId);
    ModelHefegaben *mhe = bh->modelHefegaben();
    const QList<int> hefen = zeilenSud(mhe, ModelHefegaben::ColSudID, ModelHefegaben::ColDeleted, sudId);
    // ext-s21: Hefe erst an einem spaeteren Tag (Anstelltag > 0, noch nicht angestellt) => ohne Anstellen-Schritte
    const int anstelltag = mhe->anstelltag(sudId);
    const bool anstellenSpaeter = anstelltag > 0 && !ms->anstellzeitpunkt(sudRow).isValid();

    // Verfahren und Kuehlart der Anlage, eingeplante Geraete (ext-s18c)
    const int anlageRow = Brauvorbereitung::anlageZeile(bh, sudRow);
    const int verfahren = anlageRow >= 0 ? bh->modelAusruestung()->data(anlageRow, ModelAusruestung::ColVerfahren).toInt() : 0;
    const int kuehlart = anlageRow >= 0 ? bh->modelAusruestung()->data(anlageRow, ModelAusruestung::ColKuehlart).toInt() : 0;
    const bool einTopf = verfahren == static_cast<int>(ModelAusruestung::Verfahren::EinTopfLaeutereinsatz);
    const bool biab = verfahren == static_cast<int>(ModelAusruestung::Verfahren::BIAB);
    const bool allInOne = verfahren == static_cast<int>(ModelAusruestung::Verfahren::AllInOne);
    const bool ohneKuehler = kuehlart == static_cast<int>(ModelAusruestung::Kuehlart::OhneKuehler);
    const QList<Brauvorbereitung::Zuordnung> geraete = anlageRow >= 0 ? Brauvorbereitung::zuordnung(bh, sudRow, anlageRow)
                                                                      : QList<Brauvorbereitung::Zuordnung>();
    auto geraeteText = [&](int bit, int anzahl) {
        QStringList teile;
        for (const Brauvorbereitung::Zuordnung &g : geraete)
            if ((g.einsatz & bit) && g.anzahl > 0 && ModelGeraete::istBehaelter(g.art))
            {
                const int n = anzahl > 0 ? qMin(anzahl, g.anzahl) : g.anzahl;
                teile << (n > 1 ? QStringLiteral("%1 × %2").arg(n).arg(g.name) : g.name);
                if (anzahl > 0 && (anzahl -= n) <= 0)
                    break;
            }
        return teile.join(QStringLiteral(" + "));
    };
    const Brauvorbereitung::Bedarf bedarfZw = einTopf ? Brauvorbereitung::bedarfZwischen(geraete, bh, sudRow, anlageRow)
                                                      : Brauvorbereitung::Bedarf();
    QString zwischenText = geraeteText(ModelGeraete::EinsatzZwischenbehaelter, bedarfZw.benoetigt);
    if (zwischenText.isEmpty())
        zwischenText = tr("die Zwischenbehälter");

    auto zutatText = [&](int r) { return zutatZeile(mz, r); };
    auto hopfenText = [&](int r) {
        return mh->data(r, ModelHopfengaben::ColName).toString() + QStringLiteral(" ") +
               zahl(mh->data(r, ModelHopfengaben::Colerg_Menge).toDouble(), 1) + QStringLiteral(" g");
    };

    // 1 Start: Brauanlage und Einstellungen pruefen und quittieren (ext-s20)
    {
        Schritt s{};
        s.id = QStringLiteral("start.anlage");
        s.phase = Phase::Start;
        s.art = Art::Handlung;
        s.titel = tr("Brauanlage und Einstellungen");
        s.anweisung = tr("Brauanlage und Einstellungen des Braumodus prüfen. Die Planung aller folgenden Schritte beruht auf diesen Werten.");
        s.hinweis = tr("Andere Anlage: hier wählen. Werte der Anlage: „Anlage bearbeiten“. Richtwerte und Temperaturen: „Einstellungen“. "
                       "Danach folgt die Vorbereitung (Geräte, Checkliste).");
        s.knopf = tr("Quittieren");
        s.richtzeit = 2.0;
        s.quittungSchritt = ModelMesswerte::SchrittAnlage;
        const QString pz = QStringLiteral(" %");
        if (anlageRow >= 0)
        {
            ModelAusruestung *ma = bh->modelAusruestung();
            auto a = [&](int col) { return ma->data(anlageRow, col).toDouble(); };
            s.soll.append(Soll{tr("Brauanlage"), ma->data(anlageRow, ModelAusruestung::ColName).toString()});
            s.soll.append(Soll{tr("Verfahren / Kühlen"), ModelAusruestung::verfahrenText(verfahren) + QStringLiteral(" / ") + ModelAusruestung::kuehlartText(kuehlart)});
            s.soll.append(Soll{tr("Sudhausausbeute"), zahl(a(ModelAusruestung::ColSudhausausbeute), 1) + pz});
            s.soll.append(Soll{tr("Verdampfung"), zahl(a(ModelAusruestung::ColVerdampfungsrate), 1) + QStringLiteral(" L/h")});
            s.soll.append(Soll{tr("Korrektur Wasser / Menge"), zahl(a(ModelAusruestung::ColKorrekturWasser), 1) + QStringLiteral(" L / ") +
                                                                   zahl(a(ModelAusruestung::ColKorrekturMenge), 1) + QStringLiteral(" L")});
            const double kw = a(ModelAusruestung::ColHeizleistung);
            s.soll.append(Soll{tr("Heizleistung"), kw > 0.0 ? zahl(kw, 1) + QStringLiteral(" kW") : tr("nicht kalibriert")});
            s.soll.append(Soll{tr("Faktor K"), zahl(Brauvorbereitung::faktorK(bh, anlageRow), 2)});
        }
        else
        {
            s.soll.append(Soll{tr("Brauanlage"), tr("keine gewählt")});
        }
        s.soll.append(Soll{tr("Aufheizrate"), zahl(e.aufheizrate, 1) + QStringLiteral(" K/min")});
        s.soll.append(Soll{tr("Leitungswasser (Planung)"), grad(e.leitungswasser)});
        s.soll.append(Soll{tr("Läuterruhe"), minuten(e.laeuterruhe)});
        s.soll.append(Soll{tr("Nachguss / Anstellen"), grad(e.nachgussTemperatur) + QStringLiteral(" / ") + grad(e.anstellTemperatur)});
        s.soll.append(Soll{tr("Toleranz / Kontrolle"), QStringLiteral("±") + zahl(e.toleranz, 1) + QStringLiteral(" K / ") +
                                                           (e.kontrolleAbstand > 0.0 ? minuten(e.kontrolleAbstand) : tr("aus"))});
        liste.append(s);
    }

    // 2 Aussentemperatur
    {
        Schritt s{};
        s.id = QStringLiteral("start.aussen");
        s.phase = Phase::Start;
        s.art = Art::Messung;
        s.titel = tr("Außentemperatur");
        s.anweisung = tr("Lufttemperatur am Brauplatz messen.");
        s.knopf = tr("Weiter");
        s.richtzeit = 2.0;
        s.eingaben.append(eingabe(ModelMesswerte::SchrittAussentemperatur, ModelMesswerte::GroesseTemperatur,
                                  tr("Außentemperatur"), C, 1, sud(ModelSud::ColAussentemperatur)));
        liste.append(s);
    }

    // 2/3 Hauptguss
    const bool einmaischen = !rasten.isEmpty() &&
            static_cast<Brauhelfer::RastTyp>(mp->data(rasten.first(), ModelMaischplan::ColTyp).toInt()) == Brauhelfer::RastTyp::Einmaischen;
    const double tEinmaischWasser = einmaischen ? mp->data(rasten.first(), ModelMaischplan::ColTempWasser).toDouble() : 0.0;
    const double hgEinmaischen = einmaischen ? mp->data(rasten.first(), ModelMaischplan::ColMengeWasser).toDouble() : hg;
    {
        Schritt s{};
        s.id = QStringLiteral("hg.messen");
        s.phase = Phase::Hauptguss;
        s.art = Art::Messung;
        s.titel = tr("Hauptguss abmessen");
        s.anweisung = tr("Wasser für den Hauptguss abmessen und die Temperatur messen.");
        s.hinweis = tr("Tipp: Warmes Trinkwasser aus der Warmwasserbereitung (Boiler, Durchlauferhitzer, Heizungs-Warmwasser) "
                       "verkürzt das Aufheizen deutlich. Nie Wasser aus dem Heizkreislauf verwenden; Leitung vorher kurz laufen lassen.");
        s.knopf = einmaischen ? tr("Aufheizen starten") : tr("Weiter");
        s.richtzeit = e.richtzeitHandgriff;
        s.soll.append(sollMenge(tr("Wasser"), hgEinmaischen, ModelAusruestung::ColMaischebottich_Durchmesser, ModelAusruestung::ColMaischebottich_Hoehe));
        if (einmaischen)
            s.soll.append(Soll{tr("Aufheizen auf"), grad(tEinmaischWasser)});
        s.eingaben.append(eingabe(ModelMesswerte::SchrittHauptguss, ModelMesswerte::GroesseVolumen, tr("Wassermenge"), L, 1,
                                  sud(ModelSud::Colerg_WHauptguss), HilfeVolumen));
        s.eingaben.append(eingabe(ModelMesswerte::SchrittHauptguss, ModelMesswerte::GroesseTemperatur, tr("Wassertemperatur"), C, 1, QVariant()));
        liste.append(s);
    }
    if (einmaischen)
    {
        Schritt s{};
        s.id = QStringLiteral("hg.aufheizen");
        s.phase = Phase::Hauptguss;
        s.art = Art::Aufheizen;
        s.titel = tr("Hauptguss aufheizen");
        s.heizBit = ModelGeraete::EinsatzHauptguss;
        s.heizVolumen = hgEinmaischen;
        s.anweisung = tr("Hauptguss auf die Einmaischtemperatur des Wassers aufheizen.");
        s.knopf = tr("Temperatur erreicht");
        s.zieltemperatur = tEinmaischWasser;
        const QVariant tStart = gemessen(ModelMesswerte::SchrittHauptguss, ModelMesswerte::GroesseTemperatur);
        s.starttemperatur = tStart.isValid() ? tStart.toDouble() : e.leitungswasser;
        s.solldauer = aufheizMinuten(s.starttemperatur, s.zieltemperatur, e.aufheizrate);
        s.soll.append(sollTemp(s.zieltemperatur));
        s.soll.append(Soll{tr("Aufheizzeit"), minuten(s.solldauer) + (tStart.isValid() ? QString() : tr(" (geschätzt ab %1)").arg(grad(e.leitungswasser)))});
        s.fenster = true;
        s.trigger = Trigger::Aufheizen;
        s.kontrollSchritt = ModelMesswerte::SchrittHauptguss;
        s.beginnSchritt = ModelMesswerte::SchrittHauptguss;
        s.beginnGroesse = ModelMesswerte::GroesseBeginnAufheizen;
        s.dauerSchritt = ModelMesswerte::SchrittHauptguss;
        s.dauerGroesse = ModelMesswerte::GroesseDauerAufheizen;
        Eingabe ein = eingabe(ModelMesswerte::SchrittHauptguss, ModelMesswerte::GroesseZwischenwert, tr("Erreichte Temperatur"), C, 1, s.zieltemperatur);
        ein.zwischenwert = true;
        ein.bemerkung = tr("erreicht");
        s.eingaben.append(ein);
        liste.append(s);
    }

    // Malze, die erst spaeter zugeschuettet werden (ext-s12b)
    QStringList spaeteMalze;
    for (int r : rasten)
        if (static_cast<Brauhelfer::RastTyp>(mp->data(r, ModelMaischplan::ColTyp).toInt()) == Brauhelfer::RastTyp::Zuschuetten)
            spaeteMalze += ModelMaischplan::malzListe(mp->data(r, ModelMaischplan::ColMalze));

    // Letzte Verzuckerungsrast fuer die Jodprobe (Rasttemperatur 65..75 °C)
    int jodNach = -1;
    if (e.jodprobe)
    {
        for (int i = 0; i < rasten.size(); ++i)
        {
            const double t = mp->data(rasten[i], ModelMaischplan::ColTempRast).toDouble();
            if (t >= 65.0 && t <= 75.0 && mp->data(rasten[i], ModelMaischplan::ColDauerRast).toDouble() > 0.0)
                jodNach = i;
        }
    }

    // Spaete Malzzugabe ohne Wasser als letzte Maischplan-Zeile (Farbmalz zur Laeuterruhe, ext-s12b):
    // wird nicht als eigene Rast gefuehrt, sondern waehrend der Laeuterruhe aufgestreut (nicht ruehren).
    // Kontaktzeit laut Rezept = Rastdauer der Zeile.
    int farbmalz = -1;
    if (e.farbmalzInLaeuterruhe && !rasten.isEmpty())
    {
        const int r = rasten.last();
        if (static_cast<Brauhelfer::RastTyp>(mp->data(r, ModelMaischplan::ColTyp).toInt()) == Brauhelfer::RastTyp::Zuschuetten &&
            !ModelMaischplan::malzListe(mp->data(r, ModelMaischplan::ColMalze)).isEmpty() &&
            mp->data(r, ModelMaischplan::ColMengeWasser).toDouble() <= 0.0 && rasten.size() > 1)
            farbmalz = rasten.size() - 1;
    }

    // 4 Maischplan
    bool laeuterruheImPlan = false;
    double tVorher = einmaischen ? tEinmaischWasser : 0.0;
    for (int i = 0; i < rasten.size(); ++i)
    {
        if (i == farbmalz)
            continue;
        const int r = rasten[i];
        const int code = ModelMesswerte::SchrittMaischschritt + i;
        const Brauhelfer::RastTyp typ = static_cast<Brauhelfer::RastTyp>(mp->data(r, ModelMaischplan::ColTyp).toInt());
        const QString name = mp->data(r, ModelMaischplan::ColName).toString();
        const double tRast = mp->data(r, ModelMaischplan::ColTempRast).toDouble();
        const double dauer = mp->data(r, ModelMaischplan::ColDauerRast).toDouble();
        const double mWasser = mp->data(r, ModelMaischplan::ColMengeWasser).toDouble();
        const double tWasser = mp->data(r, ModelMaischplan::ColTempWasser).toDouble();
        const double mMalz = mp->data(r, ModelMaischplan::ColMengeMalz).toDouble();
        const double tMalz = mp->data(r, ModelMaischplan::ColTempMalz).toDouble();
        if (name.contains(tr("Läuterruhe"), Qt::CaseInsensitive))
            laeuterruheImPlan = true;
        const QString pfx = QStringLiteral("m%1.").arg(i);
        const QString rastTitel = name.isEmpty() ? tr("Rast %1").arg(grad(tRast)) : name;
        auto temperaturEingabe = [&](const QString &text) {
            return eingabe(code, ModelMesswerte::GroesseTemperatur, text, C, 1, tRast);
        };
        auto handlung = [&](const QString &id, const QString &titel, const QString &anweisung) {
            Schritt s{};
            s.id = pfx + id;
            s.phase = Phase::Maischen;
            s.art = Art::Handlung;
            s.titel = titel;
            s.anweisung = anweisung;
            s.knopf = tr("Temperatur erreicht");
            s.richtzeit = e.richtzeitHandgriff;
            s.soll.append(sollTemp(tRast));
            s.eingaben.append(temperaturEingabe(tr("Temperatur der Maische")));
            return s;
        };
        auto aufheizen = [&](const QString &id, const QString &titel, double von, double ziel, int bSchritt, int dauerGroesse, bool mitTemperatur) {
            Schritt s{};
            s.id = pfx + id;
            s.phase = Phase::Maischen;
            s.art = Art::Aufheizen;
            s.heizBit = ModelGeraete::EinsatzMaischen;
            s.titel = titel;
            s.anweisung = tr("Unter Rühren auf %1 aufheizen.").arg(grad(ziel));
            s.knopf = tr("Temperatur erreicht");
            s.zieltemperatur = ziel;
            s.starttemperatur = von;
            s.solldauer = aufheizMinuten(von, ziel, e.aufheizrate);
            s.soll.append(sollTemp(ziel));
            s.soll.append(Soll{tr("Aufheizzeit"), minuten(s.solldauer)});
            s.fenster = true;
            s.trigger = Trigger::Aufheizen;
            s.kontrollSchritt = bSchritt;
            s.beginnSchritt = bSchritt;
            s.beginnGroesse = ModelMesswerte::GroesseBeginnAufheizen;
            s.dauerSchritt = bSchritt;
            s.dauerGroesse = dauerGroesse;
            if (mitTemperatur)
                s.eingaben.append(temperaturEingabe(tr("Erreichte Temperatur")));
            return s;
        };
        auto countdown = [&](const QString &id, const QString &titel, double t, double d, int bSchritt, int dauerGroesse, bool rastKontrolle) {
            Schritt s{};
            s.id = pfx + id;
            s.phase = Phase::Maischen;
            s.art = Art::Countdown;
            s.titel = titel;
            s.anweisung = tr("Temperatur halten, gelegentlich umrühren.");
            s.knopf = tr("Rast beendet");
            s.zieltemperatur = t;
            s.solldauer = d;
            s.soll.append(sollTemp(t));
            s.soll.append(sollDauer(d));
            s.fenster = true;
            s.trigger = rastKontrolle ? Trigger::Rast : Trigger::Keiner;
            s.kontrollSchritt = bSchritt;
            s.beginnSchritt = bSchritt;
            s.beginnGroesse = ModelMesswerte::GroesseBeginn;
            s.dauerSchritt = bSchritt;
            s.dauerGroesse = dauerGroesse;
            return s;
        };

        switch (typ)
        {
        case Brauhelfer::RastTyp::Einmaischen:
        {
            QStringList namen;
            for (int m : malze)
            {
                const QString n = mm->data(m, ModelMalzschuettung::ColName).toString();
                if (!spaeteMalze.contains(n))
                    namen.append(n);
            }
            QStringList zusaetze;
            for (int z : zutaten)
                if (static_cast<Brauhelfer::ZusatzZeitpunkt>(mz->data(z, ModelWeitereZutatenGaben::ColZeitpunkt).toInt()) == Brauhelfer::ZusatzZeitpunkt::Maischen)
                    zusaetze.append(zutatText(z));
            QString a = tr("%1 kg Malz (%2) in %3 L Wasser von %4 einrühren.")
                            .arg(zahl(mMalz, 2), namen.join(QStringLiteral(", ")), zahl(mWasser, 1), grad(tWasser));
            if (!zusaetze.isEmpty())
                a += QStringLiteral(" ") + tr("Zugeben: %1.").arg(zusaetze.join(QStringLiteral(", ")));
            Schritt s = handlung(QStringLiteral("einmaischen"), tr("Einmaischen"), a);
            s.knopf = tr("Rast starten");
            s.soll.prepend(Soll{tr("Malz"), zahl(mMalz, 2) + QStringLiteral(" ") + kg});
            // gewogene Gesamtschuettung (Nebenaufgabe "Schuettung abwiegen"), optional
            s.eingaben.prepend(eingabe(ModelMesswerte::SchrittSchuettung, ModelMesswerte::GroesseMasse, tr("Schüttung gewogen, gesamt (optional)"),
                                       kg, 2, sud(ModelSud::Colerg_S_Gesamt)));
            liste.append(s);
            break;
        }
        case Brauhelfer::RastTyp::Aufheizen:
        {
            Schritt s = aufheizen(QStringLiteral("aufheizen"), tr("Aufheizen auf %1").arg(grad(tRast)), tVorher, tRast,
                                  code, ModelMesswerte::GroesseDauerAufheizen, true);
            if (tRast < tVorher - 0.5)
            {
                // ext-s22: fallende Temperatur (z. B. Abmaischen 76 -> Rast 50 °C) ist kein Heizschritt
                s.titel = tr("Abkühlen auf %1").arg(grad(tRast));
                s.anweisung = tr("Nicht heizen; unter Rühren auf %1 abkühlen lassen.").arg(grad(tRast));
                s.heizBit = 0;
                s.soll.removeLast(); // Aufheizzeit entfaellt (0 min)
            }
            liste.append(s);
            break;
        }
        case Brauhelfer::RastTyp::Zubruehen:
        {
            Schritt s = handlung(QStringLiteral("zubruehen"), tr("Zubrühen"),
                                 tr("%1 L Wasser mit %2 zubrühen und gut umrühren.").arg(zahl(mWasser, 1), grad(tWasser)));
            s.soll.prepend(Soll{tr("Zubrühwasser"), zahl(mWasser, 1) + QStringLiteral(" L, ") + grad(tWasser)});
            s.knopf = tr("Rast starten");
            liste.append(s);
            break;
        }
        case Brauhelfer::RastTyp::Zuschuetten:
        {
            const QStringList namen = ModelMaischplan::malzListe(mp->data(r, ModelMaischplan::ColMalze));
            QString a = mWasser > 0.0
                    ? tr("%1 kg Malz%2 mit %3 L Wasser von %4 zuschütten.").arg(zahl(mMalz, 2),
                         namen.isEmpty() ? QString() : QStringLiteral(" (") + namen.join(QStringLiteral(", ")) + QStringLiteral(")"),
                         zahl(mWasser, 1), grad(tWasser))
                    : tr("%1 kg Malz%2 (%3) zuschütten.").arg(zahl(mMalz, 2),
                         namen.isEmpty() ? QString() : QStringLiteral(" (") + namen.join(QStringLiteral(", ")) + QStringLiteral(")"),
                         grad(tMalz));
            Schritt s = handlung(QStringLiteral("zuschuetten"), tr("Zuschütten"), a);
            s.soll.prepend(Soll{tr("Malz"), zahl(mMalz, 2) + QStringLiteral(" ") + kg});
            s.knopf = tr("Rast starten");
            liste.append(s);
            break;
        }
        case Brauhelfer::RastTyp::Dekoktion:
        {
            const double mMaische = mp->data(r, ModelMaischplan::ColMengeMaische).toDouble();
            const double t1 = mp->data(r, ModelMaischplan::ColTempExtra1).toDouble();
            const double d1 = mp->data(r, ModelMaischplan::ColDauerExtra1).toDouble();
            const double t2 = mp->data(r, ModelMaischplan::ColTempExtra2).toDouble();
            const double d2 = mp->data(r, ModelMaischplan::ColDauerExtra2).toDouble();
            const int basis = ModelMesswerte::SchrittDekoktion + 10 * i;
            {
                Schritt s{};
                s.id = pfx + QStringLiteral("ziehen");
                s.phase = Phase::Maischen;
                s.art = Art::Handlung;
                s.titel = tr("Teilmaische ziehen");
                s.anweisung = tr("%1 L dicke Teilmaische in einen zweiten Topf schöpfen.").arg(zahl(mMaische, 1));
                s.knopf = tr("Aufheizen starten");
                s.richtzeit = e.richtzeitHandgriff;
                s.soll.append(Soll{tr("Teilmaische"), zahl(mMaische, 1) + QStringLiteral(" ") + L});
                liste.append(s);
            }
            double tTeil = tVorher;
            if (d2 > 0.0)
            {
                Schritt a = aufheizen(QStringLiteral("zw.aufheizen"), tr("Teilmaische auf %1").arg(grad(t2)), tTeil, t2,
                                      basis + 1, ModelMesswerte::GroesseDauerAufheizen, false);
                a.trigger = Trigger::Keiner;
                liste.append(a);
                Schritt c = countdown(QStringLiteral("zw.rast"), tr("Teilmaische-Rast %1").arg(grad(t2)), t2, d2,
                                      basis + 2, ModelMesswerte::GroesseDauer, true);
                c.knopf = tr("Weiter aufheizen");
                liste.append(c);
                tTeil = t2;
            }
            Schritt a = aufheizen(QStringLiteral("kochen.aufheizen"), tr("Teilmaische auf %1").arg(grad(t1)), tTeil, t1,
                                  basis + 3, ModelMesswerte::GroesseDauerAufheizen, false);
            a.trigger = Trigger::Keiner;
            liste.append(a);
            Schritt c = countdown(QStringLiteral("kochen"), tr("Teilmaische kochen"), t1, d1, basis + 4, ModelMesswerte::GroesseDauer, false);
            c.anweisung = tr("Teilmaische unter Rühren kochen, nicht anbrennen lassen.");
            c.knopf = tr("Kochen beendet");
            liste.append(c);
            Schritt h = handlung(QStringLiteral("rueckgabe"), tr("Teilmaische zurückgeben"),
                                 tr("Teilmaische langsam unter Rühren zur Restmaische geben."));
            h.knopf = tr("Rast starten");
            liste.append(h);
            break;
        }
        }
        if (dauer > 0.0)
        {
            const bool kontrolle = e.kontrolleAbstand > 0.0;
            liste.append(countdown(QStringLiteral("rast"), rastTitel, tRast, dauer, code, ModelMesswerte::GroesseDauerRast, kontrolle));
        }
        if (i == jodNach)
        {
            Schritt s{};
            s.id = pfx + QStringLiteral("jod");
            s.phase = Phase::Maischen;
            s.art = Art::Handlung;
            s.titel = tr("Jodprobe");
            s.anweisung = tr("Probe auf einen weißen Teller, Jodlösung zutropfen. Dunkelviolett/schwarz: viel Stärke; "
                             "orange/braunrot: kaum noch Stärke; gelb/hellorange: jodnormal.");
            s.hinweis = tr("Nicht jodnormal: Rast verlängern (Zurück) und erneut prüfen.");
            s.knopf = tr("Jodnormal");
            s.richtzeit = 2.0;
            liste.append(s);
        }
        tVorher = tRast;
    }

    // 6..10 Laeutern
    const double ruhe = laeuterruheImPlan ? 0.0 : e.laeuterruhe;
    const double dFarbmalz = farbmalz >= 0 ? mp->data(rasten[farbmalz], ModelMaischplan::ColDauerRast).toDouble() : 0.0;
    {
        Schritt s{};
        s.id = QStringLiteral("l.abmaischen");
        s.phase = Phase::Laeutern;
        s.art = Art::Handlung;
        s.titel = tr("Umfüllen in den Läuterbottich");
        s.anweisung = tr("Maische in den Läuterbottich umfüllen.");
        if (einTopf)
        {
            s.titel = tr("Läutern vorbereiten");
            s.anweisung = tr("Rührer und Thermometer heraus, Schlauch an den Hahn, %1 bereitstellen. "
                             "Die Maische bleibt im Topf auf dem Läutereinsatz.").arg(zwischenText);
        }
        else if (biab)
        {
            s.titel = tr("Beutel ziehen");
            s.anweisung = tr("Maischebeutel hochziehen und über dem Topf abtropfen lassen (nicht auspressen).");
        }
        else if (allInOne)
        {
            s.titel = tr("Malzrohr ziehen");
            s.anweisung = tr("Malzrohr anheben und über dem Kessel abtropfen lassen.");
        }
        s.knopf = (ruhe > 0.0 || farbmalz >= 0) ? tr("Läuterruhe starten") : tr("Weiter");
        s.richtzeit = 2.0 * e.richtzeitHandgriff;
        liste.append(s);
    }
    if (ruhe > 0.0 || farbmalz >= 0)
    {
        Schritt s{};
        s.id = QStringLiteral("l.ruhe");
        s.phase = Phase::Laeutern;
        s.art = Art::Countdown;
        s.titel = tr("Läuterruhe");
        s.anweisung = tr("Treber absetzen lassen, nicht rühren.");
        s.knopf = tr("Läuterruhe beendet");
        s.solldauer = qMax(ruhe, dFarbmalz);
        s.soll.append(sollDauer(s.solldauer));
        if (farbmalz >= 0)
        {
            const int r = rasten[farbmalz];
            const QStringList namen = ModelMaischplan::malzListe(mp->data(r, ModelMaischplan::ColMalze));
            const double mMalz = mp->data(r, ModelMaischplan::ColMengeMalz).toDouble();
            s.titel = tr("Läuterruhe mit %1").arg(namen.join(QStringLiteral(", ")));
            s.zugabeSchritt = ModelMesswerte::SchrittMaischschritt + farbmalz;
            s.zugabeNach = s.solldauer - dFarbmalz;
            s.zugabeText = tr("%1 kg %2 gleichmäßig auf die Maische streuen, nicht einrühren").arg(zahl(mMalz, 2), namen.join(QStringLiteral(", ")));
            s.anweisung = s.zugabeNach > 0.0
                    ? tr("Treber absetzen lassen, nicht rühren. Nach %1: %2.").arg(minuten(s.zugabeNach), s.zugabeText)
                    : tr("Jetzt: %1. Dann Treber absetzen lassen, nicht rühren.").arg(s.zugabeText);
            s.hinweis = tr("Kontaktzeit laut Rezept %1 (Maischplan-Zeile „%2“); das Läutern verlängert sie etwas.")
                            .arg(minuten(dFarbmalz), mp->data(r, ModelMaischplan::ColName).toString());
            s.soll.append(Soll{tr("Zugabe"), zahl(mMalz, 2) + QStringLiteral(" ") + kg + QStringLiteral(" ") + namen.join(QStringLiteral(", "))});
            s.soll.append(Soll{tr("Kontaktzeit"), minuten(dFarbmalz) + (s.zugabeNach > 0.0 ? tr(" (ab Minute %1)").arg(zahl(s.zugabeNach, 0)) : QString())});
        }
        s.fenster = true;
        s.beginnSchritt = ModelMesswerte::SchrittLaeuterruhe;
        s.beginnGroesse = ModelMesswerte::GroesseBeginn;
        s.dauerSchritt = ModelMesswerte::SchrittLaeuterruhe;
        s.dauerGroesse = ModelMesswerte::GroesseDauer;
        liste.append(s);
    }
    QStringList vwh;
    for (int h : hopfen)
        if (static_cast<Brauhelfer::HopfenZeitpunkt>(mh->data(h, ModelHopfengaben::ColZeitpunkt).toInt()) == Brauhelfer::HopfenZeitpunkt::Vorderwuerze)
            vwh.append(hopfenText(h));
    if (!vwh.isEmpty())
    {
        Schritt s{};
        s.id = QStringLiteral("l.vwh");
        s.phase = Phase::Laeutern;
        s.art = Art::Handlung;
        s.titel = tr("Vorderwürzehopfen");
        s.anweisung = einTopf ? tr("In den ersten Zwischenbehälter geben: %1.").arg(vwh.join(QStringLiteral(", ")))
                              : tr("In die Sudpfanne geben: %1.").arg(vwh.join(QStringLiteral(", ")));
        s.knopf = tr("Läutern starten");
        s.richtzeit = 2.0;
        liste.append(s);
    }
    {
        Schritt s{};
        s.id = QStringLiteral("l.laeutern");
        s.phase = Phase::Laeutern;
        s.art = Art::Stoppuhr;
        s.titel = tr("Läutern");
        s.anweisung = tr("Trübwürze zurückgeben, bis die Würze klar läuft. Dann langsam abläutern und Nachguss nachgießen, "
                         "bevor der Treber trocken läuft.");
        if (!e.nachgussSeparat)
            s.hinweis = tr("Ohne zweites Heizgefäß: warmes Trinkwasser aus der Warmwasserbereitung (Heizung/Boiler) direkt als Nachguss "
                           "verwenden. Es erreicht meist nur 55–65 °C statt %1; dann eher langsam läutern.").arg(grad(e.nachgussTemperatur));
        s.knopf = tr("Pfanne voll");
        if (einTopf)
        {
            s.titel = tr("Läutern in die Behälter");
            s.anweisung = tr("Trübwürze zurückgeben, bis die Würze klar läuft. Dann über den Hahn in %1 abläutern "
                             "und Nachguss nachgießen, bevor der Treber trocken läuft.").arg(zwischenText);
            s.knopf = tr("Läutern beendet");
        }
        else if (biab)
        {
            s.titel = tr("Nachguss über den Beutel");
            s.anweisung = tr("Nachguss langsam über den hängenden Beutel gießen und abtropfen lassen.");
        }
        else if (allInOne)
        {
            s.titel = tr("Nachguss über das Malzrohr");
            s.anweisung = tr("Nachguss langsam über das angehobene Malzrohr gießen, bevor der Treber trocken läuft.");
        }
        s.richtzeit = e.richtzeitLaeutern;
        if (einTopf && bedarfZw.relevant && !bedarfZw.text.isEmpty())
            s.soll.append(Soll{tr("Behälter"), bedarfZw.text});
        s.soll.append(sollMenge(tr("Nachguss"), ng));
        s.soll.append(Soll{tr("Nachgusstemperatur"), grad(e.nachgussTemperatur)});
        s.trigger = Trigger::Nachguss;
        s.beginnSchritt = ModelMesswerte::SchrittLaeutern;
        s.beginnGroesse = ModelMesswerte::GroesseBeginn;
        s.dauerSchritt = ModelMesswerte::SchrittLaeutern;
        s.dauerGroesse = ModelMesswerte::GroesseDauer;
        s.eingaben.append(eingabe(ModelMesswerte::SchrittVorderwuerze, ModelMesswerte::GroesseVolumen, tr("Vorderwürze (optional)"), L, 1, QVariant(), HilfeVolumen));
        s.eingaben.append(eingabe(ModelMesswerte::SchrittVorderwuerze, ModelMesswerte::GroesseExtrakt, tr("Vorderwürze Extrakt (optional)"), P, 1, QVariant(), HilfeExtrakt));
        s.eingaben.append(eingabe(ModelMesswerte::SchrittNachguss, ModelMesswerte::GroesseVolumen, tr("Nachguss verwendet"), L, 1,
                                  sud(ModelSud::Colerg_WNachguss), HilfeVolumen));
        liste.append(s);
    }
    // Ein-Topf mit Laeutereinsatz: Umbau und Zurueckfuellen (ext-s18c)
    if (einTopf)
    {
        Schritt s{};
        s.id = QStringLiteral("l.umbau");
        s.phase = Phase::Laeutern;
        s.art = Art::Handlung;
        s.titel = tr("Umbau");
        s.anweisung = tr("Läutereinsatz mit dem Treber herausnehmen, Topf kurz ausspülen und wieder auf die Heizquelle stellen.");
        s.hinweis = tr("Treber gleich in einen Eimer oder Sack geben; den Läutereinsatz während des Kochens reinigen.");
        s.knopf = tr("Weiter");
        s.richtzeit = 3.0 * e.richtzeitHandgriff;
        liste.append(s);
        Schritt z{};
        z.id = QStringLiteral("l.zurueck");
        z.phase = Phase::Laeutern;
        z.art = Art::Handlung;
        z.titel = tr("Würze zurückfüllen");
        z.anweisung = tr("Würze aus %1 in den Topf füllen.").arg(zwischenText);
        z.knopf = tr("Pfanne voll");
        z.richtzeit = 2.0 * e.richtzeitHandgriff;
        liste.append(z);
    }

    // 11..14 Kochen
    const double vKochbeginn = sud(ModelSud::ColMengeSollKochbeginn).toDouble();
    {
        Schritt s{};
        s.id = QStringLiteral("k.pfannevoll");
        s.phase = Phase::Kochen;
        s.art = Art::Messung;
        s.titel = tr("Pfannevollwürze messen");
        s.anweisung = tr("Würzemenge und Stammwürze messen, dann Temperatur vor dem Aufheizen.");
        s.knopf = tr("Aufheizen starten");
        s.richtzeit = e.richtzeitHandgriff;
        s.soll.append(sollMenge(tr("Würzemenge"), vKochbeginn, ModelAusruestung::ColSudpfanne_Durchmesser, ModelAusruestung::ColSudpfanne_Hoehe, true));
        s.soll.append(sollExtrakt(tr("Stammwürze"), sud(ModelSud::ColSWSollKochbeginn).toDouble()));
        s.eingaben.append(eingabe(ModelMesswerte::SchrittKochbeginn, ModelMesswerte::GroesseVolumen, tr("Würzemenge (20 °C)"), L, 1,
                                  vKochbeginn, HilfeVolumenSudpfanne));
        s.eingaben.append(eingabe(ModelMesswerte::SchrittKochbeginn, ModelMesswerte::GroesseExtrakt, tr("Stammwürze"), P, 1,
                                  sud(ModelSud::ColSWSollKochbeginn), HilfeExtrakt));
        s.eingaben.append(eingabe(ModelMesswerte::SchrittKochbeginn, ModelMesswerte::GroesseTemperatur, tr("Temperatur vor dem Aufheizen"), C, 1, QVariant()));
        liste.append(s);
    }
    {
        Schritt s{};
        s.id = QStringLiteral("k.aufheizen");
        s.phase = Phase::Kochen;
        s.art = Art::Aufheizen;
        s.titel = tr("Aufheizen zum Kochen");
        s.heizBit = ModelGeraete::EinsatzKochen;
        s.anweisung = tr("Würze zum sprudelnden Kochen bringen.");
        s.knopf = tr("Kocht!");
        s.zieltemperatur = 100.0;
        const QVariant tStart = gemessen(ModelMesswerte::SchrittKochbeginn, ModelMesswerte::GroesseTemperatur);
        const QVariant vIst = gemessen(ModelMesswerte::SchrittKochbeginn, ModelMesswerte::GroesseVolumen);
        s.starttemperatur = tStart.isValid() ? tStart.toDouble() : e.wuerzeStart;
        double tLaeuterwuerze = -1.0;
        if (!tStart.isValid() && einTopf && bedarfZw.benoetigt > 0)
        {
            // Laeuterwuerze kuehlt im Zwischenbehaelter (mit Deckel) bis zum Zurueckfuellen ab (Konzept 4.3)
            for (const Brauvorbereitung::Zuordnung &g : geraete)
            {
                if (!(g.einsatz & ModelGeraete::EinsatzZwischenbehaelter) || g.anzahl <= 0 || !ModelGeraete::istBehaelter(g.art))
                    continue;
                const BierCalc::Gefaess gef = Brauvorbereitung::behaelter(g, bedarfZw.menge / bedarfZw.benoetigt, true);
                const double warten = e.richtzeitLaeutern / 2.0 + 5.0 * e.richtzeitHandgriff;
                tLaeuterwuerze = BierCalc::abkuehlen(e.nachgussTemperatur - 3.0, warten, gef, sud(ModelSud::ColAussentemperatur).toDouble());
                s.starttemperatur = tLaeuterwuerze;
                break;
            }
        }
        const double kW = anlage(ModelAusruestung::ColHeizleistung);
        const double v = vIst.isValid() ? vIst.toDouble() : vKochbeginn;
        s.heizVolumen = v;
        // ext-s18c: ohne kalibrierte Heizleistung aus den eingeplanten Heizquellen mit Waermeverlusten (Konzept 4.1/4.2)
        const double kWQuellen = kW > 0.0 ? 0.0 : Brauvorbereitung::leistungEffektiv(geraete, ModelGeraete::EinsatzKochen,
                                                                                    Brauvorbereitung::faktorK(bh, anlageRow));
        double dauerQuellen = -1.0;
        if (kWQuellen > 0.0)
            dauerQuellen = BierCalc::aufheizdauer(s.starttemperatur, 99.5, kWQuellen, Brauvorbereitung::topf(bh, anlageRow, v, false),
                                                  sud(ModelSud::ColAussentemperatur).toDouble());
        if (kW > 0.0)
            s.solldauer = qRound(BierCalc::aufheizdauerLeistung(v, 100.0 - s.starttemperatur, kW));
        else if (dauerQuellen > 0.0)
            s.solldauer = qRound(dauerQuellen);
        else
            s.solldauer = aufheizMinuten(s.starttemperatur, 100.0, e.aufheizrate);
        s.soll.append(Soll{tr("Ziel"), tr("sprudelnd kochen")});
        QString herkunft;
        if (kW > 0.0)
            herkunft = tr(" (Heizleistung %1 kW)").arg(zahl(kW, 1));
        else if (dauerQuellen > 0.0)
            herkunft = tr(" (Heizquellen %1 kW effektiv, mit Wärmeverlust)").arg(zahl(kWQuellen, 1));
        else
            herkunft = tr(" (Richtwert %1 K/min)").arg(zahl(e.aufheizrate, 1));
        s.soll.append(Soll{tr("Aufheizzeit"), minuten(s.solldauer) + herkunft});
        if (kWQuellen > 0.0 && dauerQuellen < 0.0)
            s.hinweis = tr("Die eingeplanten Heizquellen (%1 kW effektiv) reichen rechnerisch nicht zum Kochen. Weitere Heizquelle einschalten "
                           "oder Topf abdecken.").arg(zahl(kWQuellen, 1));
        if (tLaeuterwuerze > 0.0)
            s.soll.append(Soll{tr("Starttemperatur"), tr("≈ %1 (Läuterwürze im Behälter abgekühlt)").arg(grad(tLaeuterwuerze))});
        s.fenster = true;
        s.beginnSchritt = ModelMesswerte::SchrittKochen;
        s.beginnGroesse = ModelMesswerte::GroesseBeginnAufheizen;
        s.dauerSchritt = ModelMesswerte::SchrittKochen;
        s.dauerGroesse = ModelMesswerte::GroesseDauerAufheizen;
        liste.append(s);
    }
    {
        // Gaben waehrend des Kochens (Zugabe nach x min ab Kochbeginn)
        QList<QPair<int, QString>> gaben;
        for (int h : hopfen)
        {
            if (static_cast<Brauhelfer::HopfenZeitpunkt>(mh->data(h, ModelHopfengaben::ColZeitpunkt).toInt()) == Brauhelfer::HopfenZeitpunkt::Vorderwuerze)
                continue;
            const int zeit = mh->data(h, ModelHopfengaben::ColZeit).toInt();
            if (zeit > 0)
                gaben.append({qMax(0, static_cast<int>(kochdauer) - zeit), hopfenText(h)});
        }
        for (int z : zutaten)
        {
            if (static_cast<Brauhelfer::ZusatzZeitpunkt>(mz->data(z, ModelWeitereZutatenGaben::ColZeitpunkt).toInt()) != Brauhelfer::ZusatzZeitpunkt::Kochen)
                continue;
            const int zeit = mz->data(z, ModelWeitereZutatenGaben::ColZugabedauer).toInt();
            if (zeit > 0)
                gaben.append({qMax(0, static_cast<int>(kochdauer) - zeit), zutatText(z)});
        }
        std::stable_sort(gaben.begin(), gaben.end(), [](const QPair<int, QString> &a, const QPair<int, QString> &b) { return a.first < b.first; });
        QStringList zeilen;
        for (const auto &g : gaben)
            zeilen.append(g.first == 0 ? tr("sofort: %1").arg(g.second) : tr("nach %1 min: %2").arg(g.first).arg(g.second));
        Schritt s{};
        s.id = QStringLiteral("k.kochen");
        s.phase = Phase::Kochen;
        s.art = Art::Countdown;
        s.titel = tr("Kochen");
        s.heizBit = ModelGeraete::EinsatzKochen;
        s.anweisung = zeilen.isEmpty() ? tr("Würze sprudelnd kochen.") : tr("Gaben: %1").arg(zeilen.join(QStringLiteral(" · ")));
        s.knopf = tr("Kochende");
        s.solldauer = kochdauer;
        s.soll.append(sollDauer(kochdauer));
        // ext-s18c: DMS-Schaetzung (Konzept 8.2), nur wenn die Schuettung DMS-Potential hat
        if (anlageRow >= 0 && Brauvorbereitung::dmsPotential(bh, sudRow) > 0.0)
        {
            int ampel = 0;
            QStringList vorschlaege;
            const QString dms = Brauvorbereitung::dmsText(geraete, bh, sudRow, anlageRow, &ampel, &vorschlaege);
            const QString farbe = ampel == 0 ? tr("grün") : (ampel == 1 ? tr("gelb") : tr("rot"));
            s.soll.append(Soll{tr("DMS (Schätzung)"), farbe + QStringLiteral(": ") + dms});
            if (!vorschlaege.isEmpty())
                s.hinweis = tr("DMS senken: %1.").arg(vorschlaege.join(QStringLiteral("; ")));
        }
        s.fenster = true;
        s.beginnSchritt = ModelMesswerte::SchrittKochen;
        s.beginnGroesse = ModelMesswerte::GroesseBeginn;
        s.dauerSchritt = ModelMesswerte::SchrittKochen;
        s.dauerGroesse = ModelMesswerte::GroesseDauer;
        liste.append(s);
    }
    {
        Schritt s{};
        s.id = QStringLiteral("k.ende");
        s.phase = Phase::Kochen;
        s.art = Art::Messung;
        s.titel = tr("Kochende messen");
        s.anweisung = tr("Würzemenge vor dem Hopfenseihen und Stammwürze messen.");
        s.knopf = nachiso > 0.0 ? tr("Whirlpool starten") : tr("Kühlen starten");
        s.richtzeit = e.richtzeitHandgriff;
        const double vKochende = sud(ModelSud::ColMengeSollKochende).toDouble();
        s.soll.append(sollMenge(tr("Würzemenge"), vKochende, ModelAusruestung::ColSudpfanne_Durchmesser, ModelAusruestung::ColSudpfanne_Hoehe, true));
        s.soll.append(sollExtrakt(tr("Stammwürze"), sud(ModelSud::ColSWSollKochende).toDouble()));
        s.eingaben.append(eingabe(ModelMesswerte::SchrittVorHopfenseihen, ModelMesswerte::GroesseVolumen, tr("Würzemenge (20 °C)"), L, 1,
                                  vKochende, HilfeVolumenSudpfanne));
        s.eingaben.append(eingabe(ModelMesswerte::SchrittKochende, ModelMesswerte::GroesseExtrakt, tr("Stammwürze"), P, 1,
                                  sud(ModelSud::ColSWSollKochende), HilfeExtrakt));
        liste.append(s);
    }

    // 15 Whirlpool
    if (nachiso > 0.0)
    {
        QStringList gaben;
        for (int h : hopfen)
        {
            if (static_cast<Brauhelfer::HopfenZeitpunkt>(mh->data(h, ModelHopfengaben::ColZeitpunkt).toInt()) == Brauhelfer::HopfenZeitpunkt::Vorderwuerze)
                continue;
            const int zeit = mh->data(h, ModelHopfengaben::ColZeit).toInt();
            if (zeit <= 0)
                gaben.append(zeit == 0 ? tr("sofort: %1").arg(hopfenText(h)) : tr("nach %1 min: %2").arg(-zeit).arg(hopfenText(h)));
        }
        for (int z : zutaten)
        {
            if (static_cast<Brauhelfer::ZusatzZeitpunkt>(mz->data(z, ModelWeitereZutatenGaben::ColZeitpunkt).toInt()) != Brauhelfer::ZusatzZeitpunkt::Kochen)
                continue;
            const int zeit = mz->data(z, ModelWeitereZutatenGaben::ColZugabedauer).toInt();
            if (zeit <= 0)
                gaben.append(zeit == 0 ? tr("sofort: %1").arg(zutatText(z)) : tr("nach %1 min: %2").arg(-zeit).arg(zutatText(z)));
        }
        Schritt s{};
        s.id = QStringLiteral("w.whirlpool");
        s.phase = Phase::Whirlpool;
        s.art = Art::Countdown;
        s.titel = tr("Whirlpool / Absetzen");
        s.anweisung = tr("Kocher aus, Whirlpool erzeugen und den Trubkegel absetzen lassen.");
        if (!gaben.isEmpty())
            s.anweisung += QStringLiteral(" ") + tr("Gaben: %1").arg(gaben.join(QStringLiteral(" · ")));
        s.knopf = tr("Kühlen starten");
        s.solldauer = nachiso;
        s.soll.append(sollDauer(nachiso));
        const bool whirlpool = ms->istWhirlpool(sudRow);
        if (whirlpool)
            s.soll.append(Soll{tr("Endtemperatur"), grad(sud(ModelSud::ColWhirlpoolEndtemperatur).toDouble())});
        s.fenster = true;
        s.beginnSchritt = ModelMesswerte::SchrittWhirlpool;
        s.beginnGroesse = ModelMesswerte::GroesseBeginn;
        s.dauerSchritt = ModelMesswerte::SchrittWhirlpool;
        s.dauerGroesse = ModelMesswerte::GroesseDauer;
        s.eingaben.append(eingabe(ModelMesswerte::SchrittWhirlpool, ModelMesswerte::GroesseTemperatur, tr("Temperatur beim Ablassen"), C, 1,
                                  whirlpool ? sud(ModelSud::ColWhirlpoolEndtemperatur) : QVariant()));
        liste.append(s);
    }

    // 16 Kuehlen; ohne Kuehler: Ausschlagen heiss und im Behaelter abkuehlen lassen (ext-s18c)
    const Brauvorbereitung::Bedarf bedarfG = Brauvorbereitung::bedarfGaerung(geraete, bh, sudRow, anlageRow);
    QString gaerText = geraeteText(ModelGeraete::EinsatzGaerung, bedarfG.benoetigt);
    if (gaerText.isEmpty())
        gaerText = tr("die Gärbehälter");
    double tAusschlag = 100.0;
    if (ohneKuehler)
    {
        tAusschlag = nachiso > 0.0 && ms->istWhirlpool(sudRow) ? sud(ModelSud::ColWhirlpoolEndtemperatur).toDouble() : 98.0;
        Schritt s{};
        s.id = QStringLiteral("u.ausschlagen");
        s.phase = Phase::Kuehlen;
        s.art = Art::Handlung;
        s.titel = tr("Ausschlagen (ohne Kühler)");
        s.anweisung = tr("Heiß (über 80 °C) durch das Hopfensieb in %1 füllen, Luft herausdrücken und Deckel sofort schließen.").arg(gaerText);
        s.knopf = tr("Abkühlen lassen");
        s.richtzeit = 2.0 * e.richtzeitHandgriff;
        s.soll.append(sollMenge(tr("Ausschlagwürze"), sud(ModelSud::ColMengeSollKochende).toDouble()));
        if (!bedarfG.text.isEmpty())
            s.soll.append(Soll{tr("Behälter"), bedarfG.text});
        s.soll.append(Soll{tr("Würzetemperatur"), tr("≈ %1").arg(grad(tAusschlag))});
        // Hitzefestigkeit der Gaerbehaelter (Konzept 4.4)
        for (const Brauvorbereitung::Zuordnung &g : geraete)
        {
            if (!(g.einsatz & ModelGeraete::EinsatzGaerung) || g.anzahl <= 0 || g.maxTemperatur <= 0.0 || tAusschlag <= g.maxTemperatur)
                continue;
            const double extra = Brauvorbereitung::ruheBisHitzefest(bh, sudRow, anlageRow, g.maxTemperatur);
            s.hinweis = extra > 0.0
                    ? tr("Achtung: %1 ist nur bis %2 hitzefest. Würze noch ≈ %3 min offen im Topf stehen lassen.").arg(g.name, grad(g.maxTemperatur), zahl(std::ceil(extra), 0))
                    : tr("Achtung: %1 ist nur bis %2 hitzefest.").arg(g.name, grad(g.maxTemperatur));
        }
        s.eingaben.append(eingabe(ModelMesswerte::SchrittKochende, ModelMesswerte::GroesseVolumen, tr("Ausschlagwürze (20 °C)"), L, 1,
                                  sud(ModelSud::ColMengeSollKochende), HilfeVolumen));
        liste.append(s);
    }
    {
        Schritt s{};
        s.id = QStringLiteral("u.kuehlen");
        s.phase = Phase::Kuehlen;
        s.art = Art::Stoppuhr;
        s.titel = tr("Ausschlagen und Kühlen");
        s.anweisung = tr("Würze durch das Hopfensieb in den Gärbehälter ablassen und auf Anstelltemperatur kühlen.");
        s.knopf = tr("Kühlen beendet");
        s.richtzeit = e.richtzeitKuehlen;
        s.zieltemperatur = e.anstellTemperatur;
        if (kuehlart == static_cast<int>(ModelAusruestung::Kuehlart::Durchlaufkuehler))
            s.anweisung = tr("Würze durch das Hopfensieb und den Durchlaufkühler (Gegenstrom/Platte) in den Gärbehälter laufen lassen.");
        else if (kuehlart == static_cast<int>(ModelAusruestung::Kuehlart::Wasserbad))
            s.anweisung = tr("Würze im kalten Wasserbad auf Anstelltemperatur kühlen (Wasser mehrmals wechseln), dann durch das Hopfensieb in den Gärbehälter ablassen.");
        if (ohneKuehler)
        {
            s.titel = tr("Abkühlen lassen");
            s.anweisung = tr("Würze im geschlossenen Behälter auf Anstelltemperatur abkühlen lassen. Der Braumodus kann geschlossen werden "
                             "und setzt hier wieder ein, z. B. am Folgetag.");
            const double deckel = Brauvorbereitung::deckelAb(bh, sudId);
            if (!std::isnan(deckel))
                s.anweisung = tr("Behälter offen lassen (sauber abgedeckt mit Tuch), bis die Würze %1 hat, dann Deckel schließen. "
                                 "Danach auf Anstelltemperatur abkühlen lassen; der Braumodus kann geschlossen werden.").arg(grad(deckel));
            s.knopf = tr("Abgekühlt");
            double dauer = -1.0;
            const double tAussen = sud(ModelSud::ColAussentemperatur).toDouble();
            // naeher als 2 K an die Umgebung kommt die Wuerze nur sehr langsam
            const double tZiel = qMax(e.anstellTemperatur, tAussen + 2.0);
            if (tZiel > e.anstellTemperatur + 0.05)
                s.hinweis = tr("Bei %1 Außentemperatur kühlt die Würze nur langsam unter %2 ab; Behälter kühler stellen "
                               "(Keller, Wasserbad).").arg(grad(tAussen), grad(tZiel));
            for (const Brauvorbereitung::Zuordnung &g : geraete)
            {
                if (!(g.einsatz & ModelGeraete::EinsatzGaerung) || g.anzahl <= 0 || !ModelGeraete::istBehaelter(g.art))
                    continue;
                const BierCalc::Gefaess gef = Brauvorbereitung::behaelter(g, bedarfG.menge / qMax(1, bedarfG.benoetigt), true);
                dauer = BierCalc::abkuehlDauer(tAusschlag - 3.0, tZiel, gef, tAussen);
                break;
            }
            s.richtzeit = dauer > 0.0 ? std::round(dauer / 10.0) * 10.0 : 24.0 * 60.0;
            s.soll.append(Soll{tr("Anstelltemperatur"), grad(e.anstellTemperatur)});
            s.soll.append(Soll{tr("Dauer geschätzt"), dauer > 0.0 ? stunden(s.richtzeit) : tr("≈ 1 Tag")});
        }
        else
        {
            s.soll.append(Soll{tr("Anstelltemperatur"), grad(e.anstellTemperatur)});
            s.soll.append(sollMenge(tr("Ausschlagwürze"), sud(ModelSud::ColMengeSollKochende).toDouble()));
        }
        s.fenster = true;
        s.trigger = Trigger::Kuehlen;
        s.kontrollSchritt = ModelMesswerte::SchrittKuehlen;
        s.beginnSchritt = ModelMesswerte::SchrittKuehlen;
        s.beginnGroesse = ModelMesswerte::GroesseBeginn;
        s.dauerSchritt = ModelMesswerte::SchrittKuehlen;
        s.dauerGroesse = ModelMesswerte::GroesseDauer;
        s.eingaben.append(eingabe(ModelMesswerte::SchrittKuehlen, ModelMesswerte::GroesseTemperatur, tr("Anstelltemperatur"), C, 1, e.anstellTemperatur));
        if (!ohneKuehler)
            s.eingaben.append(eingabe(ModelMesswerte::SchrittKochende, ModelMesswerte::GroesseVolumen, tr("Ausschlagwürze (20 °C)"), L, 1,
                                      sud(ModelSud::ColMengeSollKochende), HilfeVolumen));
        liste.append(s);
    }

    // 17..19 Anstellen (ext-s21: entfaellt, wenn erst an einem spaeteren Tag angestellt wird)
    if (!anstellenSpaeter)
    {
        const double swSoll = sud(ModelSud::ColSWSollAnstellen).toDouble();
        const QVariant swIst = gemessen(ModelMesswerte::SchrittKochende, ModelMesswerte::GroesseExtrakt);
        const QVariant vIst = gemessen(ModelMesswerte::SchrittKochende, ModelMesswerte::GroesseVolumen);
        const double v = vIst.isValid() ? vIst.toDouble() : sud(ModelSud::ColMengeSollKochende).toDouble();
        Schritt s{};
        s.id = QStringLiteral("a.verduennen");
        s.phase = Phase::Anstellen;
        s.art = Art::Handlung;
        s.titel = tr("Verdünnen");
        if (swIst.isValid())
        {
            const double wasser = BierCalc::verschneidung(swIst.toDouble(), swSoll, 0.0, v);
            s.anweisung = wasser > 0.05 ? tr("%1 L abgekochtes Wasser zugeben (%2 °P → %3 °P).").arg(zahl(wasser, 1), zahl(swIst.toDouble(), 1), zahl(swSoll, 1))
                                        : tr("Keine Verdünnung nötig.");
            if (wasser > 0.05)
                s.soll.append(Soll{tr("Wasser"), zahl(wasser, 1) + QStringLiteral(" ") + L});
        }
        else
        {
            s.anweisung = tr("Ohne Messung der Stammwürze am Kochende ist keine Verdünnung berechenbar.");
        }
        const double speise = sud(ModelSud::ColSpeisemenge).toDouble();
        if (speise > 0.0)
            s.anweisung += QStringLiteral(" ") + tr("%1 L Speise abfüllen und kühl lagern.").arg(zahl(speise, 1));
        s.knopf = tr("Weiter");
        s.richtzeit = e.richtzeitHandgriff;
        liste.append(s);
    }
    if (!anstellenSpaeter)
    {
        Schritt s{};
        s.id = QStringLiteral("a.anstellwuerze");
        s.phase = Phase::Anstellen;
        s.art = Art::Messung;
        s.titel = tr("Anstellwürze messen");
        s.anweisung = tr("Würzemenge im Gärbehälter und Stammwürze messen.");
        s.knopf = tr("Weiter");
        s.richtzeit = e.richtzeitHandgriff;
        s.soll.append(sollMenge(tr("Würzemenge"), sud(ModelSud::ColMengeSollAnstellen).toDouble()));
        s.soll.append(sollExtrakt(tr("Stammwürze"), sud(ModelSud::ColSWSollAnstellen).toDouble()));
        s.eingaben.append(eingabe(ModelMesswerte::SchrittAnstellen, ModelMesswerte::GroesseVolumen, tr("Würzemenge"), L, 1,
                                  sud(ModelSud::ColMengeSollAnstellen), HilfeVolumen));
        s.eingaben.append(eingabe(ModelMesswerte::SchrittAnstellen, ModelMesswerte::GroesseExtrakt, tr("Stammwürze"), P, 1,
                                  sud(ModelSud::ColSWSollAnstellen), HilfeExtrakt));
        liste.append(s);
    }
    if (!anstellenSpaeter)
    {
        QStringList namen;
        for (int h : mhe->anstellZeilen(sudId))
            namen.append(mhe->data(h, ModelHefegaben::ColName).toString() + QStringLiteral(" (") +
                         zahl(mhe->data(h, ModelHefegaben::ColMenge).toDouble(), 0) + QStringLiteral(")"));
        Schritt s{};
        s.id = QStringLiteral("a.hefe");
        s.phase = Phase::Anstellen;
        s.art = Art::Handlung;
        s.titel = tr("Hefe zugeben");
        s.anweisung = namen.isEmpty() ? tr("Hefe zugeben.") : tr("Zugeben: %1.").arg(namen.join(QStringLiteral(", ")));
        s.knopf = tr("Weiter");
        s.richtzeit = 2.0;
        s.quittungSchritt = ModelMesswerte::SchrittAnstellen; // ext-s21: Anstellzeitpunkt = Gaerbeginn
        liste.append(s);
    }
    {
        Schritt s{};
        s.id = QStringLiteral("ende");
        s.phase = Phase::Abschluss;
        s.art = Art::Handlung;
        s.titel = tr("Brautag abgeschlossen");
        s.anweisung = tr("Zusammenfassung prüfen. „Sud gebraut…“ setzt das Braudatum und bucht auf Wunsch die Rohstoffe ab.");
        if (anstellenSpaeter)
        {
            // ext-s22: Einzahl/Mehrzahl ohne "Tag(e)"
            const QString datum = QLocale().toString(QDate::currentDate().addDays(anstelltag), QLocale::ShortFormat);
            s.anweisung += QStringLiteral(" ") + (anstelltag == 1
                           ? tr("Hefe am %1 zugeben (1 Tag nach dem Brautag): Reiter Gärverlauf → „Jetzt anstellen…“.").arg(datum)
                           : tr("Hefe am %1 zugeben (%2 Tage nach dem Brautag): Reiter Gärverlauf → „Jetzt anstellen…“.").arg(datum).arg(anstelltag));
        }
        s.knopf = tr("Sud gebraut…");
        s.abschluss = true;
        liste.append(s);
    }
    Q_UNUSED(min)
    return liste;
}

QDateTime Brauablauf::beginn(const Schritt &s, Brauhelfer *bh, const QVariant &sudId)
{
    if (!s.hatTimer())
        return QDateTime();
    return ModelMesswerte::wertZeit(bh->modelMesswerte()->wert(sudId, s.beginnSchritt, s.beginnGroesse));
}

bool Brauablauf::hatSpur(const Schritt &s, Brauhelfer *bh, const QVariant &sudId)
{
    ModelMesswerte *mw = bh->modelMesswerte();
    if (s.hatTimer() && mw->zeile(sudId, s.beginnSchritt, s.beginnGroesse) >= 0)
        return true;
    if (s.dauerSchritt >= 0 && mw->zeile(sudId, s.dauerSchritt, s.dauerGroesse) >= 0)
        return true;
    if (s.quittungSchritt >= 0 && mw->zeile(sudId, s.quittungSchritt, ModelMesswerte::GroesseBeginn) >= 0)
        return true;
    for (const Eingabe &ein : s.eingaben)
    {
        if (ein.zwischenwert)
            continue;
        if (mw->zeile(sudId, ein.schritt, ein.groesse) >= 0)
            return true;
    }
    return false;
}

Brauablauf::Stand Brauablauf::fortsetzen(const QList<Schritt> &schritte, Brauhelfer *bh, const QVariant &sudId)
{
    Stand st;
    ModelMesswerte *mw = bh->modelMesswerte();
    for (int i = schritte.size() - 1; i >= 0; --i)
    {
        const Schritt &s = schritte[i];
        if (!hatSpur(s, bh, sudId))
            continue;
        st.hatProtokoll = true;
        const QDateTime b = beginn(s, bh, sudId);
        const bool beendet = s.dauerSchritt < 0 || mw->zeile(sudId, s.dauerSchritt, s.dauerGroesse) >= 0;
        if (b.isValid() && !beendet)
        {
            st.aktuell = i;
            st.beginn = b;
            st.laeuft = true;
            return st;
        }
        st.aktuell = qMin(i + 1, static_cast<int>(schritte.size()) - 1);
        if (st.aktuell != i)
        {
            st.beginn = beginn(schritte[st.aktuell], bh, sudId);
            st.laeuft = st.beginn.isValid();
        }
        return st;
    }
    return st;
}

QVector<QDateTime> Brauablauf::zeitplan(const QList<Schritt> &schritte, Brauhelfer *bh, const QVariant &sudId,
                                        int aktuell, const QDateTime &beginnAktuell, const QDateTime &jetzt)
{
    QVector<QDateTime> plan(schritte.size());
    ModelMesswerte *mw = bh->modelMesswerte();
    for (int i = 0; i < schritte.size(); ++i)
    {
        const Schritt &s = schritte[i];
        if (i < aktuell)
        {
            const QDateTime b = beginn(s, bh, sudId);
            plan[i] = b.isValid() ? b : (i > 0 && plan[i - 1].isValid() ? plan[i - 1] : jetzt);
            continue;
        }
        if (i == aktuell)
        {
            plan[i] = beginnAktuell.isValid() ? beginnAktuell : jetzt;
            continue;
        }
        // Ende des vorigen Schritts
        const Schritt &v = schritte[i - 1];
        // ext-s16b: verlaengerte Rast des laufenden Schritts beruecksichtigen
        const double extra = (i - 1 == aktuell) ? verlaengerung(v, bh, sudId) : 0.0;
        QDateTime ende = plan[i - 1].addSecs(qRound64((v.planDauer() + extra) * 60.0));
        if (i - 1 == aktuell && ende < jetzt)
            ende = jetzt;
        plan[i] = ende;
    }
    Q_UNUSED(mw)
    return plan;
}

QList<Brauablauf::Nebenaufgabe> Brauablauf::nebenaufgaben(const QList<Schritt> &schritte, const QVector<QDateTime> &plan,
                                                          Brauhelfer *bh, int sudRow, const Einstellungen &e)
{
    QList<Nebenaufgabe> liste;
    if (schritte.isEmpty() || plan.size() != schritte.size())
        return liste;
    ModelSud *ms = bh->modelSud();
    const QVariant sudId = ms->data(sudRow, ModelSud::ColID);
    auto index = [&](const QString &id) {
        for (int i = 0; i < schritte.size(); ++i)
            if (schritte[i].id == id)
                return i;
        return -1;
    };
    auto erster = [&](const QString &prefix, const QString &suffix) {
        for (int i = 0; i < schritte.size(); ++i)
            if (schritte[i].id.startsWith(prefix) && schritte[i].id.endsWith(suffix))
                return i;
        return -1;
    };
    auto aus = [&](int k) { return e.nebenaufgabenAus.contains(k); };
    // Verfahren, Kuehlart und eingeplante Geraete (ext-s18c)
    const int anlageRow = Brauvorbereitung::anlageZeile(bh, sudRow);
    const int verfahren = anlageRow >= 0 ? bh->modelAusruestung()->data(anlageRow, ModelAusruestung::ColVerfahren).toInt() : 0;
    const int kuehlart = anlageRow >= 0 ? bh->modelAusruestung()->data(anlageRow, ModelAusruestung::ColKuehlart).toInt() : 0;
    const bool einTopf = verfahren == static_cast<int>(ModelAusruestung::Verfahren::EinTopfLaeutereinsatz);
    const QList<Brauvorbereitung::Zuordnung> geraete = anlageRow >= 0 ? Brauvorbereitung::zuordnung(bh, sudRow, anlageRow)
                                                                      : QList<Brauvorbereitung::Zuordnung>();
    // Reinigungsaufgabe aus den Geraeten: Namen und Dauer (Reinigungszeit je Stueck, ohne Angabe 5 min)
    auto reinigung = [&](auto filter, int maxAnzahl, double &dauer) {
        QStringList namen;
        dauer = 0.0;
        for (const Brauvorbereitung::Zuordnung &g : geraete)
        {
            if (g.anzahl <= 0 || !filter(g))
                continue;
            const int n = maxAnzahl > 0 ? qMin(maxAnzahl, g.anzahl) : g.anzahl;
            namen << (n > 1 ? QStringLiteral("%1 × %2").arg(n).arg(g.name) : g.name);
            dauer += n * (g.reinigung > 0.0 ? g.reinigung : 5.0);
        }
        return namen.join(QStringLiteral(", "));
    };
    QVector<double> kapazitaet(schritte.size(), 0.0);
    for (int i = 0; i < schritte.size(); ++i)
        if (schritte[i].fenster)
            kapazitaet[i] = qMax(0.0, schritte[i].planDauer() - e.puffer);

    const int iHgAuf = index(QStringLiteral("hg.aufheizen"));
    const int iEinmaischen = erster(QStringLiteral("m"), QStringLiteral(".einmaischen"));
    int iErsteRast = erster(QStringLiteral("m"), QStringLiteral(".rast"));
    const int iAbmaischen = index(QStringLiteral("l.abmaischen"));
    const int iVwh = index(QStringLiteral("l.vwh"));
    const int iLaeutern = index(QStringLiteral("l.laeutern"));
    const int iKochen = index(QStringLiteral("k.kochen"));
    const int iKochende = index(QStringLiteral("k.ende"));
    const int iWhirlpool = index(QStringLiteral("w.whirlpool"));
    const int iKuehlen = index(QStringLiteral("u.kuehlen"));
    const int iHefe = index(QStringLiteral("a.hefe"));
    const int iUmbau = index(QStringLiteral("l.umbau"));
    const int iZurueck = index(QStringLiteral("l.zurueck"));
    const int iEnde = index(QStringLiteral("ende"));
    const int iStart = iHgAuf >= 0 ? iHgAuf : 0;
    if (iErsteRast < 0)
        iErsteRast = iStart;

    // freie Aufgabe: erstes Fenster in [ab, bis) mit genug Kapazitaet (first fit)
    auto frei = [&](int k, const QString &text, double dauer, int ab, int bis) {
        if (aus(k) || ab < 0 || bis < 0)
            return;
        Nebenaufgabe n{k, text, dauer, -1, bis, false, QDateTime(), false};
        int letztes = -1;
        for (int i = ab; i < bis; ++i)
        {
            if (!schritte[i].fenster)
                continue;
            letztes = i;
            if (kapazitaet[i] >= dauer)
            {
                kapazitaet[i] -= dauer;
                n.fenster = i;
                break;
            }
        }
        if (n.fenster < 0)
        {
            n.knapp = true;
            n.fenster = letztes >= 0 ? letztes : qMax(0, bis - 1);
        }
        liste.append(n);
    };
    // zeitgebundene Aufgabe: Fenster, in das der spaeteste Beginn faellt (innerhalb [ab, bis))
    auto zeitgebunden = [&](int k, const QString &text, double dauer, int ab, int bis, const QDateTime &faellig) {
        if (aus(k) || ab < 0 || bis < 0 || bis <= ab)
            return;
        Nebenaufgabe n{k, text, dauer, ab, bis, true, faellig, false};
        if (faellig < plan[ab])
            n.knapp = true;
        for (int i = ab; i < bis; ++i)
            if (plan[i] <= faellig)
                n.fenster = i;
        liste.append(n);
    };

    // 1 Schuettung, 2 Hopfen/Zutaten
    frei(1, tr("Schüttung abwiegen (%1 kg)").arg(zahl(ms->data(sudRow, ModelSud::Colerg_S_Gesamt).toDouble(), 2)), 10.0,
         iStart, iEinmaischen >= 0 ? iEinmaischen : iStart + 1);
    frei(2, tr("Hopfen und Zutaten abwiegen und je Zeitpunkt beschriften"), 10.0, iStart, iVwh >= 0 ? iVwh : iKochen);
    // 3 Laeuterbottich bzw. Laeutergeraet des Verfahrens
    QString laeuterText = tr("Läuterbottich vorbereiten (Senkboden, Hahn, Schlauch)");
    if (einTopf)
        laeuterText = tr("Hahn und Schlauch prüfen, Zwischenbehälter bereitstellen");
    else if (verfahren == static_cast<int>(ModelAusruestung::Verfahren::BIAB))
        laeuterText = tr("Aufhängung für den Maischebeutel vorbereiten");
    else if (verfahren == static_cast<int>(ModelAusruestung::Verfahren::AllInOne))
        laeuterText = tr("Hebevorrichtung des Malzrohrs und Ablaufsieb prüfen");
    frei(3, laeuterText, 10.0, iErsteRast, iAbmaischen);
    // 4 Nachguss
    const double ng = ms->data(sudRow, ModelSud::Colerg_WNachguss).toDouble();
    if (e.nachgussSeparat)
    {
        const int dauer = aufheizMinuten(e.leitungswasser, e.nachgussTemperatur, e.aufheizrate);
        if (iLaeutern >= 0)
            zeitgebunden(4, tr("Nachguss %1 L abmessen und auf %2 aufheizen (≈ %3 min)").arg(zahl(ng, 1), grad(e.nachgussTemperatur)).arg(dauer),
                         dauer, iErsteRast, iLaeutern, plan[iLaeutern].addSecs(-60 * dauer));
    }
    else
    {
        // erst in der Laeuterruhe, sonst kuehlt das Warmwasser nur aus
        const int iRuhe = index(QStringLiteral("l.ruhe"));
        frei(4, tr("Nachguss %1 L Warmwasser bereitstellen (erst jetzt, sonst kühlt er aus)").arg(zahl(ng, 1)), 5.0,
             iRuhe >= 0 ? iRuhe : (iAbmaischen >= 0 ? iAbmaischen : iErsteRast), iLaeutern);
    }
    // 5 Wasser zum Zubruehen/Zuschuetten (je Zeile)
    for (int i = 0; i < schritte.size(); ++i)
    {
        const QString &id = schritte[i].id;
        if (!(id.endsWith(QStringLiteral(".zubruehen")) || id.endsWith(QStringLiteral(".zuschuetten"))))
            continue;
        const int n = id.mid(1, id.indexOf(QLatin1Char('.')) - 1).toInt();
        ModelMaischplan *mp = bh->modelMaischplan();
        const QList<int> rasten = zeilenSud(mp, ModelMaischplan::ColSudID, ModelMaischplan::ColDeleted, sudId);
        if (n < 0 || n >= rasten.size())
            continue;
        const double menge = mp->data(rasten[n], ModelMaischplan::ColMengeWasser).toDouble();
        const double temp = mp->data(rasten[n], ModelMaischplan::ColTempWasser).toDouble();
        if (menge <= 0.0)
            continue;
        const int dauer = aufheizMinuten(e.leitungswasser, temp, e.aufheizrate);
        zeitgebunden(50 + n, tr("%1 L Wasser auf %2 aufheizen (≈ %3 min)").arg(zahl(menge, 1), grad(temp)).arg(dauer),
                     dauer, iStart, i, plan[i].addSecs(-60 * dauer));
    }
    // 6 Messgeraete
    frei(6, tr("Messgeräte bereitlegen (Spindel/Refraktometer, Messzylinder)"), 5.0, iErsteRast, iLaeutern);
    // 7, 8 Reinigen waehrend des Kochens; mit erfassten Geraeten je Geraet (ext-s18c)
    const int maischLaeutern = ModelGeraete::EinsatzHauptguss | ModelGeraete::EinsatzMaischen | ModelGeraete::EinsatzLaeutern |
                               ModelGeraete::EinsatzNachguss;
    double d7 = 0.0;
    const QString g7 = reinigung([&](const Brauvorbereitung::Zuordnung &g) {
        return (g.einsatz & maischLaeutern) && !(g.einsatz & (ModelGeraete::EinsatzKochen | ModelGeraete::EinsatzGaerung)) &&
               !ModelGeraete::istHeizquelle(g.art) && g.art != static_cast<int>(ModelGeraete::Art::Messgeraet);
    }, 0, d7);
    if (g7.isEmpty())
        frei(7, tr("Treber entsorgen, Maisch- und Läutergeräte reinigen"), 15.0, iKochen, iKuehlen);
    else
        frei(7, tr("Treber entsorgen, %1 reinigen").arg(g7), qMax(5.0, d7), iKochen, iKuehlen);
    double d8 = 0.0;
    const Brauvorbereitung::Bedarf bedarfG = Brauvorbereitung::bedarfGaerung(geraete, bh, sudRow, anlageRow);
    const QString g8 = reinigung([](const Brauvorbereitung::Zuordnung &g) {
        return (g.einsatz & ModelGeraete::EinsatzGaerung) && ModelGeraete::istBehaelter(g.art);
    }, bedarfG.benoetigt, d8);
    if (g8.isEmpty())
        frei(8, tr("Gärbehälter reinigen und desinfizieren"), 15.0, iKochen, iKuehlen);
    else if (einTopf && iZurueck >= 0)
    {
        // Die Behaelter dienen erst als Zwischenbehaelter (vor dem Laeutern sauber), dann zur Gaerung
        frei(8, tr("%1 reinigen und desinfizieren (Läuterwürze, Gärung)").arg(g8), qMax(5.0, d8), iStart, iLaeutern);
        frei(12, tr("%1 nach dem Zurückfüllen ausspülen und desinfizieren (für die Gärung)").arg(g8), qMax(5.0, d8 / 2.0), iZurueck, iKuehlen);
    }
    else
        frei(8, tr("%1 reinigen und desinfizieren").arg(g8), qMax(5.0, d8), iKochen, iKuehlen);
    // 11 Sudpfanne/Topf nach dem Ausschlagen
    double d11 = 0.0;
    const QString g11 = reinigung([](const Brauvorbereitung::Zuordnung &g) {
        return (g.einsatz & ModelGeraete::EinsatzKochen) && g.reinigung > 0.0 &&
               (g.art == static_cast<int>(ModelGeraete::Art::Topf) || g.art == static_cast<int>(ModelGeraete::Art::AllInOne));
    }, 0, d11);
    if (!g11.isEmpty() && iKuehlen >= 0 && iEnde >= 0)
        frei(11, tr("%1 reinigen (nach dem Ausschlagen)").arg(g11), d11, iKuehlen, iEnde);
    Q_UNUSED(iUmbau)
    // 9 Kuehler (Kochende - 10 min); ohne Kuehler entfaellt die Aufgabe
    if (iKochen >= 0 && iKochende >= 0 && kuehlart != static_cast<int>(ModelAusruestung::Kuehlart::OhneKuehler))
        zeitgebunden(9, tr("Kühler anschließen und Kühlspirale zum Desinfizieren einhängen"), 5.0, iKochen, iKochende,
                     plan[iKochende].addSecs(-600));
    // 10 Hefe
    if (iHefe >= 0)
    {
        bool trocken = false;
        ModelHefegaben *mhe = bh->modelHefegaben();
        for (int r : mhe->anstellZeilen(sudId)) // ext-s21: nur Anstell-Hefen
        {
            const QString name = mhe->data(r, ModelHefegaben::ColName).toString();
            if (bh->modelHefe()->getValueFromSameRow(ModelHefe::ColName, name, ModelHefe::ColTypTrFl).toInt() == static_cast<int>(Brauhelfer::HefeTyp::Trocken))
                trocken = true;
        }
        const int ab = iWhirlpool >= 0 ? iWhirlpool : (iKuehlen >= 0 ? iKuehlen : iHefe - 1);
        zeitgebunden(10, trocken ? tr("Trockenhefe rehydrieren") : tr("Hefe/Starter auf Anstelltemperatur bringen"),
                     e.rehydrierzeit, ab, iHefe, plan[iHefe].addSecs(qRound64(-60.0 * e.rehydrierzeit)));
    }
    return liste;
}

double Brauablauf::verlaengerung(const Schritt &s, Brauhelfer *bh, const QVariant &sudId)
{
    if (!s.hatTimer())
        return 0.0;
    ModelMesswerte *mw = bh->modelMesswerte();
    const int r = mw->zeile(sudId, s.beginnSchritt, s.beginnGroesse);
    if (r < 0)
        return 0.0;
    const QVariant v = mw->data(r, ModelMesswerte::ColSollwert);
    return v.isNull() ? 0.0 : qMax(0.0, v.toDouble());
}

QString Brauablauf::nebenaufgabeText(int k)
{
    switch (k)
    {
    case 1: return tr("Schüttung abwiegen");
    case 2: return tr("Hopfen und Zutaten abwiegen");
    case 3: return tr("Läuterbottich vorbereiten");
    case 4: return tr("Nachguss vorbereiten/aufheizen");
    case 6: return tr("Messgeräte bereitlegen");
    case 7: return tr("Treber entsorgen, Geräte reinigen");
    case 8: return tr("Gärbehälter reinigen/desinfizieren");
    case 9: return tr("Kühler vorbereiten");
    case 10: return tr("Hefe vorbereiten");
    case 11: return tr("Sudpfanne reinigen");
    case 12: return tr("Behälter für die Gärung ausspülen");
    default:
        if (k >= 50 && k < 100)
            return tr("Wasser für Maischschritt %1 aufheizen").arg(k - 50 + 1);
        return tr("Nebenaufgabe %1").arg(k);
    }
}

QList<Brauablauf::Ereignis> Brauablauf::ereignisse(const QList<Schritt> &schritte, const QVector<QDateTime> &plan,
                                                   const QList<Nebenaufgabe> &neben, Brauhelfer *bh, int sudRow)
{
    QList<Ereignis> liste;
    if (schritte.isEmpty() || plan.size() != schritte.size())
        return liste;
    ModelSud *ms = bh->modelSud();
    const QVariant sudId = ms->data(sudRow, ModelSud::ColID);
    auto index = [&](const QString &id) {
        for (int i = 0; i < schritte.size(); ++i)
            if (schritte[i].id == id)
                return i;
        return -1;
    };
    const int iKochen = index(QStringLiteral("k.kochen"));
    const int iWhirlpool = index(QStringLiteral("w.whirlpool"));
    const int iNachKochen = iWhirlpool >= 0 ? iWhirlpool : index(QStringLiteral("u.kuehlen"));
    const int kochdauer = ms->data(sudRow, ModelSud::ColKochdauer).toInt();

    // Gabe: Zeit > 0 -> Kochbeginn + (Kochdauer - Zeit); Zeit <= 0 -> Kochende + (-Zeit)
    // Wurde das Kochen frueher beendet, sind offene Kochgaben spaetestens dann faellig.
    auto gabe = [&](int code, const QString &text, int zeit) {
        if (zeit > 0 && iKochen >= 0)
        {
            QDateTime t = plan[iKochen].addSecs(60 * qMax(0, kochdauer - zeit));
            const Schritt &k = schritte[iKochen];
            const QVariant d = k.dauerSchritt >= 0 ? bh->modelMesswerte()->wert(sudId, k.dauerSchritt, k.dauerGroesse) : QVariant();
            if (d.isValid() && plan[iKochen].isValid())
                t = qMin(t, plan[iKochen].addSecs(qRound64(d.toDouble() * 60.0)));
            liste.append({code, text, iKochen, t});
        }
        else if (zeit <= 0 && iNachKochen >= 0)
            liste.append({code, text, iNachKochen, plan[iNachKochen].addSecs(60 * (-zeit))});
    };
    ModelHopfengaben *mh = bh->modelHopfengaben();
    const QList<int> hopfen = zeilenSud(mh, ModelHopfengaben::ColSudID, ModelHopfengaben::ColDeleted, sudId);
    for (int n = 0; n < hopfen.size(); ++n)
    {
        const int r = hopfen[n];
        if (static_cast<Brauhelfer::HopfenZeitpunkt>(mh->data(r, ModelHopfengaben::ColZeitpunkt).toInt()) == Brauhelfer::HopfenZeitpunkt::Vorderwuerze)
            continue;
        gabe(ModelMesswerte::SchrittHopfengabe + n,
             tr("Hopfen: %1 %2 g").arg(mh->data(r, ModelHopfengaben::ColName).toString(),
                                      zahl(mh->data(r, ModelHopfengaben::Colerg_Menge).toDouble(), 1)),
             mh->data(r, ModelHopfengaben::ColZeit).toInt());
    }
    ModelWeitereZutatenGaben *mz = bh->modelWeitereZutatenGaben();
    const QList<int> zutaten = zeilenSud(mz, ModelWeitereZutatenGaben::ColSudID, ModelWeitereZutatenGaben::ColDeleted, sudId);
    for (int n = 0; n < zutaten.size(); ++n)
    {
        const int r = zutaten[n];
        if (static_cast<Brauhelfer::ZusatzZeitpunkt>(mz->data(r, ModelWeitereZutatenGaben::ColZeitpunkt).toInt()) != Brauhelfer::ZusatzZeitpunkt::Kochen)
            continue;
        gabe(ModelMesswerte::SchrittZutat + n, tr("Zutat: %1").arg(zutatZeile(mz, r)),
             mz->data(r, ModelWeitereZutatenGaben::ColZugabedauer).toInt());
    }
    // Zugaben waehrend eines Schritts (Farbmalz in der Laeuterruhe)
    for (int i = 0; i < schritte.size(); ++i)
        if (schritte[i].zugabeSchritt >= 0)
            liste.append({schritte[i].zugabeSchritt, schritte[i].zugabeText, i, plan[i].addSecs(qRound64(schritte[i].zugabeNach * 60.0))});
    // Zeitgebundene Nebenaufgaben
    for (const Nebenaufgabe &n : neben)
        if (n.zeitgebunden && n.faellig.isValid())
            liste.append({ModelMesswerte::SchrittNebenaufgabe + n.k, n.text, qMax(0, n.fenster), n.faellig});
    std::stable_sort(liste.begin(), liste.end(), [](const Ereignis &a, const Ereignis &b) { return a.faellig < b.faellig; });
    return liste;
}

QList<Brauablauf::Hopfenposten> Brauablauf::hopfenposten(Brauhelfer *bh, int sudRow)
{
    QList<Hopfenposten> liste;
    ModelSud *ms = bh->modelSud();
    if (sudRow < 0 || sudRow >= ms->rowCount())
        return liste;
    const QVariant sudId = ms->data(sudRow, ModelSud::ColID);
    ModelHopfengaben *mh = bh->modelHopfengaben();
    const QList<int> hopfen = zeilenSud(mh, ModelHopfengaben::ColSudID, ModelHopfengaben::ColDeleted, sudId);
    QList<QPair<int, Hopfenposten>> sortiert; // Schluessel: Vorderwuerze zuerst, dann nach Kochzeit absteigend
    for (int n = 0; n < hopfen.size(); ++n)
    {
        const int r = hopfen[n];
        Hopfenposten p;
        p.index = n;
        p.name = mh->data(r, ModelHopfengaben::ColName).toString();
        p.menge = mh->data(r, ModelHopfengaben::Colerg_Menge).toDouble();
        p.alpha = mh->data(r, ModelHopfengaben::ColAlpha).toDouble();
        p.ibu = mh->data(r, ModelHopfengaben::ColIBUAnteil).toDouble();
        p.alphaRest = p.alpha;
        const int zeit = mh->data(r, ModelHopfengaben::ColZeit).toInt();
        const bool vwh = static_cast<Brauhelfer::HopfenZeitpunkt>(mh->data(r, ModelHopfengaben::ColZeitpunkt).toInt()) == Brauhelfer::HopfenZeitpunkt::Vorderwuerze;
        if (vwh)
            p.zeitpunkt = tr("Vorderwürze");
        else if (zeit > 0)
            p.zeitpunkt = tr("Kochen %1 min").arg(zeit);
        else if (zeit == 0)
            p.zeitpunkt = tr("Kochende/Whirlpool");
        else
            p.zeitpunkt = tr("Whirlpool nach %1 min").arg(-zeit);
        // Bittergabe: Vorderwuerze oder mindestens 30 min Kochzeit (im Fenster umschaltbar)
        p.kochgabe = vwh || zeit >= 30;
        p.modus = p.kochgabe ? StueckelungBitterkeit : StueckelungMenge;
        sortiert.append({vwh ? 100000 : zeit, p});
    }
    std::stable_sort(sortiert.begin(), sortiert.end(), [](const QPair<int, Hopfenposten> &a, const QPair<int, Hopfenposten> &b) { return a.first > b.first; });
    for (const auto &x : sortiert)
        liste.append(x.second);
    return liste;
}

double Brauablauf::stueckeln(QList<Hopfenposten> &posten, bool ausgleich)
{
    auto fest = [](const Hopfenposten &p, double *masse) {
        double a = 0.0, m = 0.0;
        for (const Charge &t : p.chargen)
        {
            a += t.menge * t.alpha;
            m += t.menge;
        }
        if (masse)
            *masse = m;
        return a;
    };
    // Ausgleich nur ueber Bittergaben (Zeitpunkt) im Dreisatz-Modus; gibt es keine, ueber alle im Dreisatz-Modus
    bool nurKochgaben = false;
    for (const Hopfenposten &p : posten)
        if (p.modus == StueckelungBitterkeit && p.kochgabe)
            nurKochgaben = true;
    auto nimmtAusgleich = [&](const Hopfenposten &p) { return p.modus == StueckelungBitterkeit && (p.kochgabe || !nurKochgaben); };
    // 1. Aroma-Modi: gleiche Menge bzw. gleiche Oelmenge
    double deltaAroma = 0.0, ibuBitter = 0.0;
    for (Hopfenposten &p : posten)
    {
        if (p.modus == StueckelungBitterkeit)
        {
            if (nimmtAusgleich(p))
                ibuBitter += p.ibu;
            continue;
        }
        double mf = 0.0;
        const double af = fest(p, &mf);
        const double asoll = p.menge * p.alpha;
        if (p.modus == StueckelungOel && p.oelRezept > 0.0)
        {
            // unbekanntes Oel einer Charge = wie Rezept
            double of = 0.0;
            for (const Charge &c : p.chargen)
                of += c.menge * (c.oel > 0.0 ? c.oel : p.oelRezept);
            const double oziel = p.menge * p.oelRezept;
            const double oRest = p.oelRest > 0.0 ? p.oelRest : p.oelRezept;
            p.zuViel = of > oziel + 1e-9;
            p.mengeRest = qMax(0.0, (oziel - of) / oRest);
        }
        else
        {
            p.zuViel = mf > p.menge + 1e-9;
            p.mengeRest = qMax(0.0, p.menge - mf);
        }
        const double a = af + p.mengeRest * p.alphaRest;
        p.ibuIst = asoll > 0.0 ? p.ibu * a / asoll : 0.0;
        deltaAroma += p.ibuIst - p.ibu;
    }
    // 2. Bittergaben: gleiche Alpha-Menge, ggf. um die Abweichung der Aromagaben korrigiert
    for (Hopfenposten &p : posten)
    {
        if (p.modus != StueckelungBitterkeit)
            continue;
        const double af = fest(p, nullptr);
        const double asoll = p.menge * p.alpha;
        double ibuZiel = p.ibu;
        if (ausgleich && ibuBitter > 0.0 && nimmtAusgleich(p))
            ibuZiel = qMax(0.0, p.ibu - deltaAroma * p.ibu / ibuBitter);
        const double aziel = p.ibu > 0.0 ? asoll * ibuZiel / p.ibu : asoll;
        p.zuViel = af > aziel + 1e-9;
        p.mengeRest = p.alphaRest > 0.0 ? qMax(0.0, (aziel - af) / p.alphaRest) : 0.0;
        const double a = af + p.mengeRest * p.alphaRest;
        p.ibuIst = asoll > 0.0 ? p.ibu * a / asoll : 0.0;
    }
    double delta = 0.0;
    for (const Hopfenposten &p : posten)
        delta += p.ibuIst - p.ibu;
    return delta;
}

QString Brauablauf::abwiegeliste(Brauhelfer *bh, int sudRow, int k)
{
    ModelSud *ms = bh->modelSud();
    if (sudRow < 0 || sudRow >= ms->rowCount())
        return QString();
    const QVariant sudId = ms->data(sudRow, ModelSud::ColID);
    QStringList z;
    if (k == 1)
    {
        ModelMaischplan *mp = bh->modelMaischplan();
        QMap<QString, QString> spaeter; // Malz -> Maischplan-Zeile
        for (int r : zeilenSud(mp, ModelMaischplan::ColSudID, ModelMaischplan::ColDeleted, sudId))
            if (static_cast<Brauhelfer::RastTyp>(mp->data(r, ModelMaischplan::ColTyp).toInt()) == Brauhelfer::RastTyp::Zuschuetten)
                for (const QString &n : ModelMaischplan::malzListe(mp->data(r, ModelMaischplan::ColMalze)))
                    spaeter.insert(n, mp->data(r, ModelMaischplan::ColName).toString());
        ModelMalzschuettung *mm = bh->modelMalzschuettung();
        QStringList zuerst, danach;
        for (int r : zeilenSud(mm, ModelMalzschuettung::ColSudID, ModelMalzschuettung::ColDeleted, sudId))
        {
            const QString n = mm->data(r, ModelMalzschuettung::ColName).toString();
            const QString zeile = QStringLiteral("☐ %1 kg  %2  (%3 %)").arg(zahl(mm->data(r, ModelMalzschuettung::Colerg_Menge).toDouble(), 3), n,
                                                                         zahl(mm->data(r, ModelMalzschuettung::ColProzent).toDouble(), 1));
            if (spaeter.contains(n))
                danach << zeile + QStringLiteral("  → ") + tr("getrennt: %1").arg(spaeter.value(n));
            else
                zuerst << zeile;
        }
        z << tr("Zum Einmaischen:") << zuerst;
        if (!danach.isEmpty())
            z << QString() << tr("Getrennt abwiegen (spätere Zugabe):") << danach;
        z << QString() << tr("Gesamt: %1 kg").arg(zahl(ms->data(sudRow, ModelSud::Colerg_S_Gesamt).toDouble(), 3));
    }
    else if (k == 2 || k == 3)
    {
        QString letzter;
        for (const Hopfenposten &p : k == 2 ? hopfenposten(bh, sudRow) : QList<Hopfenposten>())
        {
            if (p.zeitpunkt != letzter)
            {
                if (!z.isEmpty())
                    z << QString();
                z << tr("Hopfen – %1:").arg(p.zeitpunkt);
                letzter = p.zeitpunkt;
            }
            z << QStringLiteral("☐ %1 g  %2  (%3 % α, %4 IBU)").arg(zahl(p.menge, 1), p.name, zahl(p.alpha, 1), zahl(p.ibu, 1));
        }
        ModelWeitereZutatenGaben *mz = bh->modelWeitereZutatenGaben();
        QStringList maischen, kochen, gaerung;
        for (int r : zeilenSud(mz, ModelWeitereZutatenGaben::ColSudID, ModelWeitereZutatenGaben::ColDeleted, sudId))
        {
            switch (static_cast<Brauhelfer::ZusatzZeitpunkt>(mz->data(r, ModelWeitereZutatenGaben::ColZeitpunkt).toInt()))
            {
            case Brauhelfer::ZusatzZeitpunkt::Maischen:
                maischen << QStringLiteral("☐ ") + zutatZeile(mz, r);
                break;
            case Brauhelfer::ZusatzZeitpunkt::Kochen:
                kochen << QStringLiteral("☐ ") + zutatZeile(mz, r) + QStringLiteral("  ") +
                          tr("(%1 min vor Kochende)").arg(mz->data(r, ModelWeitereZutatenGaben::ColZugabedauer).toInt());
                break;
            default:
                gaerung << QStringLiteral("  ") + zutatZeile(mz, r);
                break;
            }
        }
        if (!maischen.isEmpty())
            z << QString() << tr("Zutaten – Maischen:") << maischen;
        if (!kochen.isEmpty())
            z << QString() << tr("Zutaten – Kochen:") << kochen;
        if (!gaerung.isEmpty())
            z << QString() << tr("Erst zur Gärung (heute nicht nötig):") << gaerung;
    }
    else if (k == 10)
    {
        ModelHefegaben *mhe = bh->modelHefegaben();
        for (int r : mhe->anstellZeilen(sudId)) // ext-s21: Anstell-Hefen (kleinster Anstelltag)
        {
            const QString name = mhe->data(r, ModelHefegaben::ColName).toString();
            const bool trocken = bh->modelHefe()->getValueFromSameRow(ModelHefe::ColName, name, ModelHefe::ColTypTrFl).toInt() == static_cast<int>(Brauhelfer::HefeTyp::Trocken);
            z << QStringLiteral("☐ %1 × %2  (%3)").arg(mhe->data(r, ModelHefegaben::ColMenge).toInt()).arg(name, trocken ? tr("Trockenhefe") : tr("Flüssighefe"));
        }
        if (!z.isEmpty())
            z.prepend(tr("Zum Anstellen:"));
    }
    return z.join(QStringLiteral("\n"));
}
