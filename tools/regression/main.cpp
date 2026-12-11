// kbh-dump: schreibt alle gespeicherten und virtuellen Werte der Modelle als JSON.
// Zweck: Regressionsvergleich der Berechnungen vor/nach einer Code-Aenderung.
// Die Datenbank wird in ein Temp-Verzeichnis kopiert und nie gespeichert.
//
// Aufruf: kbh-dump <datenbank.sqlite> <ausgabe.json> [--no-recalc] [--save]
//   ohne --no-recalc wird fuer jeden Sud ModelSud::update() ausgefuehrt
//   (wie beim Bearbeiten in der App; wirkt nur auf Sude im Status Rezept).
//   --save: NUR FUER TESTDATEN. Arbeitet direkt auf der angegebenen Datenbank
//   (keine Kopie) und speichert die Neuberechnung (Brauhelfer::save).
//   --rundlauf-hopfen: statt Dump Rundlauftest der Hopfen-Berechnungsarten (Exit 0 = OK).
//   --umkehrtest: Werte aendern und zuruecksetzen, Umkehrbarkeit pruefen (Exit 0 = OK).
//   --rundlauf-malz: Rundlauftest Malz-Berechnungsart Ziel-SW <-> Mengen fest (Exit 0 = OK).
//   --rundlauf-wasser: Rundlauftest Wasserberechnung, Presets, Treberaufnahme (Exit 0 = OK).
//   --rundlauf-nachiso: Rundlauftest Modell "Bittere nach Kochende" (Whirlpool mit Abkuehlkurve, Exit 0 = OK).
//   --rundlauf-protokoll: Rundlauftest Brauprotokoll (Messwerte schuetzen Ist-Felder, Entfernen exakt, Exit 0 = OK).
//   --rundlauf-farbmalz: Rundlauftest Malz-Zugabe im Maischplan (Farbausbeute, Malzanteile, Entfernen exakt, Exit 0 = OK).
//   --rundlauf-kalibrierung: Kalibrierung der Anlagen (Median/Mittel, Ausreisser, nur gemessen, Historie, Exit 0 = OK).
//   --rundlauf-abfuellart: Rundlauftest Abfuellart (Zucker/Speise/Alkohol je Art, Rueckweg exakt, Exit 0 = OK).
//   --braumodus: statt Dump Schrittliste/Zeitplan/Nebenaufgaben je Sud als Text in <ausgabe> (ext-s16).
//   --anlage-standard: vorher alle Anlagen im Speicher auf Verfahren 0 / Tauchkuehler setzen (ext-s18c,
//                      Vergleich mit dem bisherigen Ablauf).
//   --rundlauf-s22: Sudliste nach Kopieren/Teilen/Import, BeerXML-Rundweg, Kalibrierung geteilter Sud (ext-s22, Exit 0 = OK).
//   --rundlauf-braumodus: Ablauf simulieren, Fortsetzen und Entfernen pruefen (ext-s16, Exit 0 = OK).
//   --rundlauf-vorbereitung: Startseite Braumodus (Behaelterzahl, Zuordnung, Warnungen, Checkliste) und Plausibilitaet (ext-s18b, Exit 0 = OK).
//   --rundlauf-etiketten: Etikettenbogen (Raster, Startposition, Seiten, JSON) (ext-s19a, Exit 0 = OK).
//   --rundlauf-waerme: Abkuehl-/Aufheizmodell, Kochleistung, DMS-Schaetzung, Heizleistung je Anlage (ext-s18c, Exit 0 = OK).
//   --rundlauf-geraete: Geraete-Stueckliste, Anlagen-Felder, SudGeraete bei Kopieren/Teilen/Loeschen (ext-s18a, Exit 0 = OK).
//   --export2009: Kopie im Format 2009 nach <ausgabe> schreiben, Verluste ausgeben (ext-s17, Exit 0 = OK).
//   --migrate: aeltere Datenbank vorher aktualisieren (auf der Kopie; mit --save auf der Datei).

#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTextStream>
#include <algorithm>
#include <cmath>
#include <qmath.h>
#include "brauhelfer.h"
#include "biercalc.h"
#include "kalibrierung.h"
#include "etikettenbogen.h"
#include "etikettvorlage.h"
#include "brauablauf.h"
#include "brauvorbereitung.h"
#include "plausibilitaet.h"
#include "datenbankexport.h"
#include "importexport.h"
#include "proxymodelsud.h"

static QJsonValue toJson(const QVariant& v)
{
    if (!v.isValid() || v.isNull())
        return QJsonValue();
    switch (v.typeId())
    {
    case QMetaType::Double:
    case QMetaType::Float:
        return QString::number(v.toDouble(), 'g', 12);
    case QMetaType::Bool:
        return v.toBool();
    case QMetaType::Int:
    case QMetaType::LongLong:
    case QMetaType::UInt:
    case QMetaType::ULongLong:
        return QString::number(v.toLongLong());
    default:
        return v.toString();
    }
}

// ---- Rundlauftest Hopfen-Berechnungsart (ext-s01) ----
// Prueft: Moduswechsel zwischen Ziel-IBU (Gewicht/IBU) und "Mengen fest -> IBU berechnet"
// veraendert weder Hopfenmengen noch IBU. Arbeitet nur im Speicher (kein save()).
struct HopfenStand
{
    QList<double> mengen;
    double ibu;
};

static HopfenStand hopfenStand(Brauhelfer& bh, int sudRow)
{
    HopfenStand s;
    const QVariant sudId = bh.modelSud()->data(sudRow, ModelSud::ColID);
    ModelHopfengaben* m = bh.modelHopfengaben();
    const int colDeleted = m->fieldIndex(QStringLiteral("deleted"));
    for (int r = 0; r < m->rowCount(); ++r)
        if (m->data(r, ModelHopfengaben::ColSudID) == sudId && !m->data(r, colDeleted).toBool())
            s.mengen.append(m->data(r, ModelHopfengaben::Colerg_Menge).toDouble());
    s.ibu = bh.modelSud()->data(sudRow, ModelSud::ColIBU).toDouble();
    return s;
}

static double maxRelDiff(const HopfenStand& a, const HopfenStand& b)
{
    auto rel = [](double x, double y) { return std::fabs(x - y) / std::max(1.0, std::max(std::fabs(x), std::fabs(y))); };
    double d = rel(a.ibu, b.ibu);
    if (a.mengen.size() != b.mengen.size())
        return 1.0;
    for (int i = 0; i < a.mengen.size(); ++i)
        d = std::max(d, rel(a.mengen[i], b.mengen[i]));
    return d;
}

static void setArt(Brauhelfer& bh, int sudRow, Brauhelfer::BerechnungsartHopfen art)
{
    bh.modelSud()->setData(sudRow, ModelSud::ColberechnungsArtHopfen, static_cast<int>(art));
}

static int rundlaufHopfen(Brauhelfer& bh, QTextStream& out)
{
    using Art = Brauhelfer::BerechnungsartHopfen;
    const double tol = 1e-9;
    int fehler = 0;
    for (int row = 0; row < bh.modelSud()->rowCount(); ++row)
    {
        const QString name = bh.modelSud()->data(row, ModelSud::ColSudname).toString();
        // Test im Rezeptstatus (nur im Speicher), damit gerechnet wird
        bh.modelSud()->setData(row, ModelSud::ColStatus, static_cast<int>(Brauhelfer::SudStatus::Rezept));
        if (hopfenStand(bh, row).mengen.isEmpty())
            continue;

        // Start: Mengen fest -> IBU berechnet (aus den vorhandenen Mengen)
        setArt(bh, row, Art::IBUBerechnet);
        const HopfenStand basis = hopfenStand(bh, row);
        QStringList zeilen;
        double worst = 0.0;
        for (Art ziel : {Art::Gewicht, Art::IBU})
        {
            setArt(bh, row, ziel);
            const HopfenStand nachZiel = hopfenStand(bh, row);
            // Eingabe im Ziel-Modus ohne Aenderung: IBU auf denselben Wert setzen -> Mengen neu berechnet
            bh.modelSud()->setData(row, ModelSud::ColIBU, nachZiel.ibu + 1.0);
            bh.modelSud()->setData(row, ModelSud::ColIBU, nachZiel.ibu);
            const HopfenStand nachNeurechnung = hopfenStand(bh, row);
            setArt(bh, row, Art::IBUBerechnet);
            const HopfenStand zurueck = hopfenStand(bh, row);
            const double d = std::max({maxRelDiff(basis, nachZiel), maxRelDiff(basis, nachNeurechnung), maxRelDiff(basis, zurueck)});
            worst = std::max(worst, d);
            zeilen << QStringLiteral("%1: %2").arg(ziel == Art::Gewicht ? QStringLiteral("Gewicht") : QStringLiteral("IBU")).arg(d, 0, 'g', 3);
        }
        // Aenderung im Modus "berechnet": Menge +10 % -> IBU muss steigen, Rueckweg wieder exakt
        ModelHopfengaben* m = bh.modelHopfengaben();
        const QVariant sudId = bh.modelSud()->data(row, ModelSud::ColID);
        for (int r = 0; r < m->rowCount(); ++r)
        {
            if (m->data(r, ModelHopfengaben::ColSudID) == sudId)
            {
                m->setData(r, ModelHopfengaben::Colerg_Menge, m->data(r, ModelHopfengaben::Colerg_Menge).toDouble() * 1.1);
                break;
            }
        }
        const HopfenStand geaendert = hopfenStand(bh, row);
        const bool ibuGestiegen = geaendert.ibu > basis.ibu;
        setArt(bh, row, Art::IBU);
        setArt(bh, row, Art::IBUBerechnet);
        worst = std::max(worst, maxRelDiff(geaendert, hopfenStand(bh, row)));

        const bool ok = worst <= tol && ibuGestiegen;
        if (!ok)
            ++fehler;
        out << (ok ? "OK    " : "FEHLER") << " Sud '" << name << "' IBU " << QString::number(basis.ibu, 'f', 2)
            << " | max. rel. Abweichung " << zeilen.join(QStringLiteral(", "))
            << " | Menge+10% -> IBU " << QString::number(geaendert.ibu, 'f', 2) << (ibuGestiegen ? "" : " (nicht gestiegen!)") << "\n";
    }
    return fehler;
}

// ---- Rundlauftest Malz-Berechnungsart (ext-s09) ----
struct MalzStand
{
    QList<double> kg;
    double sw;
    double schuettung;
};

static MalzStand malzStand(Brauhelfer& bh, int sudRow)
{
    MalzStand s;
    const QVariant sudId = bh.modelSud()->data(sudRow, ModelSud::ColID);
    ModelMalzschuettung* m = bh.modelMalzschuettung();
    const int colDeleted = m->fieldIndex(QStringLiteral("deleted"));
    for (int r = 0; r < m->rowCount(); ++r)
        if (m->data(r, ModelMalzschuettung::ColSudID) == sudId && !m->data(r, colDeleted).toBool())
            s.kg.append(m->data(r, ModelMalzschuettung::Colerg_Menge).toDouble());
    s.sw = bh.modelSud()->data(sudRow, ModelSud::ColSW).toDouble();
    s.schuettung = bh.modelSud()->data(sudRow, ModelSud::Colerg_S_Gesamt).toDouble();
    return s;
}

static double malzDiff(const MalzStand& a, const MalzStand& b)
{
    auto rel = [](double x, double y) { return std::fabs(x - y) / std::max(1.0, std::max(std::fabs(x), std::fabs(y))); };
    double d = std::max(rel(a.sw, b.sw), rel(a.schuettung, b.schuettung));
    if (a.kg.size() != b.kg.size())
        return 1.0;
    for (int i = 0; i < a.kg.size(); ++i)
        d = std::max(d, rel(a.kg[i], b.kg[i]));
    return d;
}

static int rundlaufMalz(Brauhelfer& bh, QTextStream& out)
{
    const double tol = 1e-9;
    const int fest = static_cast<int>(Brauhelfer::BerechnungsartMalz::MengenFest);
    const int ziel = static_cast<int>(Brauhelfer::BerechnungsartMalz::ZielSW);
    int fehler = 0;
    ModelSud* sud = bh.modelSud();
    for (int row = 0; row < sud->rowCount(); ++row)
    {
        const QString name = sud->data(row, ModelSud::ColSudname).toString();
        sud->setData(row, ModelSud::ColStatus, static_cast<int>(Brauhelfer::SudStatus::Rezept));
        sud->setData(row, ModelSud::ColberechnungsArtMalz, ziel);
        if (malzStand(bh, row).kg.isEmpty())
            continue;
        // Ausgangslage stimmig machen (Prozentsumme 100 %), wie "Ausgleichen" in der App
        ModelMalzschuettung* m = bh.modelMalzschuettung();
        const QVariant sudId = sud->data(row, ModelSud::ColID);
        {
            double summe = 0.0;
            for (int r = 0; r < m->rowCount(); ++r)
                if (m->data(r, ModelMalzschuettung::ColSudID) == sudId)
                    summe += m->data(r, ModelMalzschuettung::ColProzent).toDouble();
            if (std::fabs(summe - 100.0) > 1e-9 && summe > 0.0)
                for (int r = 0; r < m->rowCount(); ++r)
                    if (m->data(r, ModelMalzschuettung::ColSudID) == sudId)
                        m->setData(r, ModelMalzschuettung::ColProzent, m->data(r, ModelMalzschuettung::ColProzent).toDouble() * 100.0 / summe);
        }
        const MalzStand a = malzStand(bh, row);

        sud->setData(row, ModelSud::ColberechnungsArtMalz, fest);           // Ziel -> fest
        const MalzStand b = malzStand(bh, row);
        int r0 = -1;
        for (int r = 0; r < m->rowCount() && r0 < 0; ++r)
            if (m->data(r, ModelMalzschuettung::ColSudID) == sudId)
                r0 = r;
        const double kg0 = m->data(r0, ModelMalzschuettung::Colerg_Menge).toDouble();
        // ext-s10: Im Modus "Rezept nachbrauen" waechst mit dem Malz die Menge (SW darf sinken)
        const bool nachbrauen = sud->istNachbrauen(row);
        const double mengeVor = sud->data(row, ModelSud::ColMenge).toDouble();
        m->setData(r0, ModelMalzschuettung::Colerg_Menge, kg0 * 1.1);      // Menge +10 %
        const MalzStand mehr = malzStand(bh, row);
        const bool mengeGestiegen = sud->data(row, ModelSud::ColMenge).toDouble() > mengeVor;
        m->setData(r0, ModelMalzschuettung::Colerg_Menge, kg0);            // zurueck
        const MalzStand c = malzStand(bh, row);
        sud->setData(row, ModelSud::ColberechnungsArtMalz, ziel);           // fest -> Ziel
        const MalzStand d = malzStand(bh, row);
        const double sw0 = sud->data(row, ModelSud::ColSW).toDouble();
        sud->setData(row, ModelSud::ColSW, sw0 + 0.5);                      // Ziel-Modus: SW aendern
        sud->setData(row, ModelSud::ColSW, sw0);                            // und zurueck
        const MalzStand e = malzStand(bh, row);
        sud->setData(row, ModelSud::ColberechnungsArtMalz, fest);           // nochmal Ziel -> fest
        const MalzStand f = malzStand(bh, row);

        const double dWechsel = std::max({malzDiff(a, b), malzDiff(b, d), malzDiff(e, f)});
        const double dZurueck = std::max(malzDiff(b, c), malzDiff(d, e));
        const bool swGestiegen = nachbrauen ? mengeGestiegen : mehr.sw > b.sw;
        const bool ok = dWechsel <= tol && dZurueck <= tol && swGestiegen;
        if (!ok)
            ++fehler;
        out << (ok ? "OK    " : "FEHLER") << " Sud '" << name << "' SW " << QString::number(a.sw, 'f', 2)
            << " Schuettung " << QString::number(a.schuettung, 'f', 3) << " kg"
            << " | Moduswechsel max. rel. " << QString::number(dWechsel, 'g', 3)
            << " | Aendern+Zurueck " << QString::number(dZurueck, 'g', 3)
            << " | Malz+10% -> SW " << QString::number(mehr.sw, 'f', 2) << (nachbrauen ? " (Nachbrauen: Menge gestiegen)" : "")
            << (swGestiegen ? "" : " (nicht gestiegen!)") << "\n";
    }
    out << (fehler == 0 ? QStringLiteral("Rundlauftest Malz: alle OK\n") : QStringLiteral("Rundlauftest Malz: %1 Fehler\n").arg(fehler));
    return fehler;
}

// ---- Umkehrtest: Wert aendern und exakt zuruecksetzen -> alles wieder wie vorher? ----
static QMap<QString, QVariant> sudSnapshot(Brauhelfer& bh, int sudRow)
{
    QMap<QString, QVariant> s;
    ModelSud* sud = bh.modelSud();
    for (int c = 0; c < sud->columnCount(); ++c)
    {
        const QString n = sud->fieldName(c);
        if (n != QStringLiteral("Gespeichert") && n != QStringLiteral("deleted"))
            s.insert(QStringLiteral("Sud.") + n, sud->data(sudRow, c));
    }
    const QVariant sudId = sud->data(sudRow, ModelSud::ColID);
    const QList<QPair<QString, SqlTableModel*>> kinder = {
        {QStringLiteral("Malz"), bh.modelMalzschuettung()},
        {QStringLiteral("Hopfen"), bh.modelHopfengaben()},
        {QStringLiteral("WZ"), bh.modelWeitereZutatenGaben()},
        {QStringLiteral("Maischplan"), bh.modelMaischplan()}};
    for (const auto& k : kinder)
    {
        SqlTableModel* m = k.second;
        const int colSud = m->fieldIndex(QStringLiteral("SudID"));
        const int colDel = m->fieldIndex(QStringLiteral("deleted"));
        int i = 0;
        for (int r = 0; r < m->rowCount(); ++r)
        {
            if (m->data(r, colSud) != sudId || m->data(r, colDel).toBool())
                continue;
            for (int c = 0; c < m->columnCount(); ++c)
                s.insert(QStringLiteral("%1[%2].%3").arg(k.first).arg(i).arg(m->fieldName(c)), m->data(r, c));
            ++i;
        }
    }
    return s;
}

static QStringList snapshotDiff(const QMap<QString, QVariant>& a, const QMap<QString, QVariant>& b)
{
    QStringList d;
    for (auto it = a.constBegin(); it != a.constEnd(); ++it)
    {
        const QVariant vb = b.value(it.key());
        bool okA, okB;
        const double x = it.value().toDouble(&okA), y = vb.toDouble(&okB);
        bool gleich;
        if (okA && okB && (!std::isfinite(x) || !std::isfinite(y)))
            gleich = (std::isnan(x) && std::isnan(y)) || x == y;
        else if (okA && okB)
            gleich = std::fabs(x - y) <= 1e-9 * std::max(1.0, std::max(std::fabs(x), std::fabs(y)));
        else
            gleich = it.value() == vb;
        if (!gleich)
            d << QStringLiteral("%1: %2 -> %3").arg(it.key(), it.value().toString(), vb.toString());
    }
    return d;
}

// ---- Rundlauftest Wasserberechnung (ext-s10) ----
static QStringList diffOhne(const QMap<QString, QVariant>& a, const QMap<QString, QVariant>& b, const QStringList& ohne)
{
    QMap<QString, QVariant> x = a, y = b;
    for (const QString& k : ohne)
    {
        x.remove(k);
        y.remove(k);
    }
    return snapshotDiff(x, y);
}

static int rundlaufWasser(Brauhelfer& bh, QTextStream& out)
{
    const int bestand = static_cast<int>(Brauhelfer::BerechnungsartWasser::NachgussFolgtMenge);
    const int faktoren = static_cast<int>(Brauhelfer::BerechnungsartWasser::Faktoren);
    const QStringList modusFelder = {QStringLiteral("Sud.berechnungsArtWasser"), QStringLiteral("Sud.FaktorNachguss"), QStringLiteral("Sud.WasserPreset")};
    int fehler = 0;
    ModelSud* sud = bh.modelSud();
    for (int row = 0; row < sud->rowCount(); ++row)
    {
        const QString name = sud->data(row, ModelSud::ColSudname).toString();
        sud->setData(row, ModelSud::ColStatus, static_cast<int>(Brauhelfer::SudStatus::Rezept));
        sud->setData(row, ModelSud::ColberechnungsArtWasser, bestand);
        const double schuet = sud->data(row, ModelSud::Colerg_S_Gesamt).toDouble();
        if (schuet <= 0.0)
            continue;
        Brauhelfer::AnlageTyp typ = static_cast<Brauhelfer::AnlageTyp>(sud->dataAnlage(row, ModelAusruestung::ColTyp).toInt());
        const bool sonder = typ == Brauhelfer::AnlageTyp::GrainfatherG30 || typ == Brauhelfer::AnlageTyp::BrauheldPro30;
        QStringList probleme;
        auto pruefe = [&](bool bedingung, const QString& text) { if (!bedingung) probleme << text; };
        auto nahe = [](double x, double y) { return std::fabs(x - y) <= 1e-9 * std::max(1.0, std::max(std::fabs(x), std::fabs(y))); };

        // Bestand: erwartete Wuerzemenge = Sollmenge (sofern NG nicht auf 0 gekappt)
        const QMap<QString, QVariant> a = sudSnapshot(bh, row);
        const double ng0 = sud->data(row, ModelSud::Colerg_WNachguss).toDouble();
        if (ng0 > 0.0)
            pruefe(nahe(sud->data(row, ModelSud::ColWuerzemengeKochbeginnErwartet).toDouble(), sud->data(row, ModelSud::ColMengeSollKochbeginn).toDouble()),
                   QStringLiteral("Bestand: erwartete Menge != Soll"));

        // 1. Wechsel Bestand -> Faktoren: keine Wertaenderung
        sud->setData(row, ModelSud::ColberechnungsArtWasser, faktoren);
        const QMap<QString, QVariant> b = sudSnapshot(bh, row);
        QStringList d = diffOhne(a, b, modusFelder);
        pruefe(d.isEmpty(), QStringLiteral("Wechsel ->Faktoren aendert: ") + d.mid(0, 3).join(QStringLiteral("; ")));
        // ext-s11b: ohne Abweichung der Wuerzemenge ist die erwartete SW = SW des Rezepts
        if (!sonder && ng0 > 0.0)
            pruefe(std::fabs(sud->data(row, ModelSud::ColSWErwartet).toDouble() - sud->data(row, ModelSud::ColSW).toDouble()) < 1e-6,
                   QStringLiteral("Faktoren ohne Abweichung: erwartete SW %1 != SW %2").arg(sud->data(row, ModelSud::ColSWErwartet).toDouble()).arg(sud->data(row, ModelSud::ColSW).toDouble()));

        if (!sonder)
        {
            // 2. Nachgussfaktor +0,5 -> NG und erwartete Menge steigen um 0,5*S, Sollmenge bleibt; zurueck exakt
            const double fng = sud->data(row, ModelSud::ColFaktorNachguss).toDouble();
            const double erw0 = sud->data(row, ModelSud::ColWuerzemengeKochbeginnErwartet).toDouble();
            const double soll0 = sud->data(row, ModelSud::ColMengeSollKochbeginn).toDouble();
            sud->setData(row, ModelSud::ColFaktorNachguss, fng + 0.5);
            pruefe(std::fabs(sud->data(row, ModelSud::ColWuerzemengeKochbeginnErwartet).toDouble() - (erw0 + 0.5 * schuet)) < 1e-6,
                   QStringLiteral("NG-Faktor +0,5 wirkt nicht auf erwartete Menge"));
            // ext-s11b: mehr Nachguss -> erwartete SW sinkt, Rezept-SW bleibt
            pruefe(sud->data(row, ModelSud::ColSWErwartet).toDouble() < sud->data(row, ModelSud::ColSW).toDouble() - 1e-6,
                   QStringLiteral("NG-Faktor +0,5: erwartete SW nicht gesunken"));
            pruefe(nahe(sud->data(row, ModelSud::ColMengeSollKochbeginn).toDouble(), soll0), QStringLiteral("Sollmenge veraendert"));
            sud->setData(row, ModelSud::ColFaktorNachguss, fng);
            d = diffOhne(b, sudSnapshot(bh, row), {});
            pruefe(d.isEmpty(), QStringLiteral("NG-Faktor zurueck nicht exakt: ") + d.mid(0, 3).join(QStringLiteral("; ")));

            // 3. Presets setzen die Faktoren
            const double fhg = sud->data(row, ModelSud::ColFaktorHauptguss).toDouble();
            const QList<QPair<int, QPair<double, double>>> presets = {{1, {4.0, 3.0}}, {2, {3.0, 4.0}}, {3, {3.5, 3.5}}};
            for (const auto& p : presets)
            {
                sud->setData(row, ModelSud::ColWasserPreset, p.first);
                pruefe(sud->data(row, ModelSud::ColFaktorHauptguss).toDouble() == p.second.first && sud->data(row, ModelSud::ColFaktorNachguss).toDouble() == p.second.second,
                       QStringLiteral("Preset %1 setzt Faktoren falsch").arg(p.first));
                pruefe(nahe(sud->data(row, ModelSud::Colerg_WHauptguss).toDouble(), schuet * p.second.first)
                       && nahe(sud->data(row, ModelSud::Colerg_WNachguss).toDouble(), schuet * p.second.second),
                       QStringLiteral("Preset %1: HG/NG nicht S*Faktor").arg(p.first));
            }
            // Preset "keins" laesst Faktoren stehen
            sud->setData(row, ModelSud::ColWasserPreset, 0);
            pruefe(sud->data(row, ModelSud::ColFaktorHauptguss).toDouble() == 3.5, QStringLiteral("Preset keins aendert Faktoren"));
            sud->setData(row, ModelSud::ColFaktorHauptguss, fhg);
            sud->setData(row, ModelSud::ColFaktorNachguss, fng);
            d = diffOhne(b, sudSnapshot(bh, row), {QStringLiteral("Sud.WasserPreset")});
            pruefe(d.isEmpty(), QStringLiteral("nach Presets nicht zurueck: ") + d.mid(0, 3).join(QStringLiteral("; ")));
        }

        // 4. Wechsel Faktoren -> Bestand: wieder Ausgangszustand
        sud->setData(row, ModelSud::ColberechnungsArtWasser, bestand);
        d = diffOhne(a, sudSnapshot(bh, row), modusFelder);
        pruefe(d.isEmpty(), QStringLiteral("Wechsel ->Bestand aendert: ") + d.mid(0, 3).join(QStringLiteral("; ")));

        // 5. Treberaufnahme der Anlage +0,1 -> NG steigt um 0,1*S (nur Standardanlage); zurueck exakt
        if (!sonder && ng0 > 0.0)
        {
            const QVariant t0 = sud->dataAnlage(row, ModelAusruestung::ColTreberaufnahme);
            sud->setDataAnlage(row, ModelAusruestung::ColTreberaufnahme, sud->treberaufnahme(row) + 0.1);
            pruefe(std::fabs(sud->data(row, ModelSud::Colerg_WNachguss).toDouble() - (ng0 + 0.1 * schuet)) < 1e-6, QStringLiteral("Treberaufnahme wirkt nicht auf NG"));
            sud->setDataAnlage(row, ModelAusruestung::ColTreberaufnahme, t0);
            d = diffOhne(a, sudSnapshot(bh, row), modusFelder);
            pruefe(d.isEmpty(), QStringLiteral("Treberaufnahme zurueck nicht exakt: ") + d.mid(0, 3).join(QStringLiteral("; ")));
        }

        // 6. Rezept nachbrauen (Malz fest + Hopfen fest + Wasser Nachbrauen): Umschalten ohne
        //    Wertaenderung, Menge folgt dem Wasser, Skalieren ueber die Menge, zurueck auf Planen
        double mengeSkaliert = 0.0;
        if (!sonder)
        {
            ModelMalzschuettung* m = bh.modelMalzschuettung();
            const QVariant sudId = sud->data(row, ModelSud::ColID);
            const int colDel = m->fieldIndex(QStringLiteral("deleted"));
            // Ausgangslage stimmig machen (Prozentsumme 100 %), wie in --rundlauf-malz
            double summe = 0.0;
            for (int r = 0; r < m->rowCount(); ++r)
                if (m->data(r, ModelMalzschuettung::ColSudID) == sudId && !m->data(r, colDel).toBool())
                    summe += m->data(r, ModelMalzschuettung::ColProzent).toDouble();
            if (summe > 0.0 && std::fabs(summe - 100.0) > 1e-9)
                for (int r = 0; r < m->rowCount(); ++r)
                    if (m->data(r, ModelMalzschuettung::ColSudID) == sudId && !m->data(r, colDel).toBool())
                        m->setData(r, ModelMalzschuettung::ColProzent, m->data(r, ModelMalzschuettung::ColProzent).toDouble() * 100.0 / summe);
            auto kern = [&]() {
                QMap<QString, QVariant> k;
                for (int c : {ModelSud::ColMenge, ModelSud::ColSW, ModelSud::ColIBU, ModelSud::Colerg_S_Gesamt, ModelSud::Colerg_WHauptguss,
                              ModelSud::Colerg_WNachguss, ModelSud::Colerg_W_Gesamt, ModelSud::Colerg_Farbe, ModelSud::ColFaktorHauptguss})
                    k.insert(sud->fieldName(c), sud->data(row, c));
                const QList<QPair<QString, SqlTableModel*>> kinder = {{QStringLiteral("Malz"), bh.modelMalzschuettung()}, {QStringLiteral("Hopfen"), bh.modelHopfengaben()}};
                for (const auto& kd : kinder)
                {
                    const int cs = kd.second->fieldIndex(QStringLiteral("SudID")), cd = kd.second->fieldIndex(QStringLiteral("deleted")), cm = kd.second->fieldIndex(QStringLiteral("erg_Menge"));
                    int i = 0;
                    for (int r = 0; r < kd.second->rowCount(); ++r)
                        if (kd.second->data(r, cs) == sudId && !kd.second->data(r, cd).toBool())
                            k.insert(QStringLiteral("%1[%2]").arg(kd.first).arg(i++), kd.second->data(r, cm));
                }
                return k;
            };
            auto summeMalz = [&]() {
                double s = 0.0;
                for (int r = 0; r < m->rowCount(); ++r)
                    if (m->data(r, ModelMalzschuettung::ColSudID) == sudId && !m->data(r, colDel).toBool())
                        s += m->data(r, ModelMalzschuettung::Colerg_Menge).toDouble();
                return s;
            };
            // Hopfen "Keine" (Testdaten) hat keine berechnete IBU -> vorher auf Ziel-IBU stellen (wertneutral)
            if (sud->data(row, ModelSud::ColberechnungsArtHopfen).toInt() < 0)
            {
                sud->setData(row, ModelSud::ColberechnungsArtHopfen, static_cast<int>(Brauhelfer::BerechnungsartHopfen::IBUBerechnet));
                sud->setData(row, ModelSud::ColberechnungsArtHopfen, static_cast<int>(Brauhelfer::BerechnungsartHopfen::IBU));
            }
            const QMap<QString, QVariant> p0 = kern();
            sud->setData(row, ModelSud::ColberechnungsArtMalz, static_cast<int>(Brauhelfer::BerechnungsartMalz::MengenFest));
            sud->setData(row, ModelSud::ColberechnungsArtHopfen, static_cast<int>(Brauhelfer::BerechnungsartHopfen::IBUBerechnet));
            sud->setData(row, ModelSud::ColberechnungsArtWasser, static_cast<int>(Brauhelfer::BerechnungsartWasser::Nachbrauen));
            pruefe(sud->istNachbrauen(row), QStringLiteral("Nachbrauen nicht aktiv"));
            const QMap<QString, QVariant> n0 = kern();
            d = snapshotDiff(p0, n0);
            pruefe(d.isEmpty(), QStringLiteral("Wechsel ->Nachbrauen aendert: ") + d.mid(0, 3).join(QStringLiteral("; ")));

            // Nachgussfaktor +0,5 -> Menge steigt, SW sinkt; zurueck exakt
            const double fng = sud->data(row, ModelSud::ColFaktorNachguss).toDouble();
            const double menge0 = sud->data(row, ModelSud::ColMenge).toDouble(), sw0 = sud->data(row, ModelSud::ColSW).toDouble();
            sud->setData(row, ModelSud::ColFaktorNachguss, fng + 0.5);
            const double mengeNG = sud->data(row, ModelSud::ColMenge).toDouble();
            pruefe(mengeNG > menge0 && sud->data(row, ModelSud::ColSW).toDouble() < sw0, QStringLiteral("NG-Faktor +0,5: Menge/SW falsch"));
            pruefe(std::fabs(sud->data(row, ModelSud::ColWuerzemengeKochbeginnErwartet).toDouble() - sud->data(row, ModelSud::ColMengeSollKochbeginn).toDouble()) < 1e-6,
                   QStringLiteral("Nachbrauen: erwartete Menge != Soll"));
            pruefe(std::fabs(sud->data(row, ModelSud::ColSWErwartet).toDouble() - sud->data(row, ModelSud::ColSW).toDouble()) < 1e-6,
                   QStringLiteral("Nachbrauen: erwartete SW != SW"));
            sud->setData(row, ModelSud::ColFaktorNachguss, fng);
            d = snapshotDiff(n0, kern());
            pruefe(d.isEmpty(), QStringLiteral("NG-Faktor zurueck (Nachbrauen) nicht exakt: ") + d.mid(0, 3).join(QStringLiteral("; ")));

            // Rezept skalieren: Menge x1,5 -> Menge exakt wie eingegeben, Faktoren unveraendert; zurueck
            sud->setData(row, ModelSud::ColMenge, menge0 * 1.5);
            mengeSkaliert = sud->data(row, ModelSud::ColMenge).toDouble();
            pruefe(std::fabs(mengeSkaliert - menge0 * 1.5) < 1e-6, QStringLiteral("Skalieren: Menge %1 statt %2").arg(mengeSkaliert).arg(menge0 * 1.5));
            pruefe(sud->data(row, ModelSud::ColFaktorNachguss).toDouble() == fng, QStringLiteral("Skalieren aendert Faktor"));
            pruefe(sud->data(row, ModelSud::Colerg_S_Gesamt).toDouble() > n0.value(QStringLiteral("erg_S_Gesamt")).toDouble(), QStringLiteral("Skalieren: Schuettung nicht gestiegen"));
            sud->setData(row, ModelSud::ColMenge, menge0);
            d = snapshotDiff(n0, kern());
            pruefe(d.isEmpty(), QStringLiteral("Skalieren zurueck nicht exakt: ") + d.mid(0, 3).join(QStringLiteral("; ")));

            // Tippen im Mengenfeld (jede Taste schreibt): Zwischenwerte duerfen das Ziel nicht verfaelschen.
            // Nachbildung der GUI: TabRezept::updateValues setzt bei jedem "modified" auch das
            // fokussierte Mengenfeld; weicht der Modellwert sichtbar ab (Spinbox rundet), schreibt das Feld ihn zurueck.
            // Ausgabe der Abweichung mit KBH_TRACE.
            double anzeige = 0.0;
            int zurueckgeschrieben = 0;
            const QMetaObject::Connection verb = QObject::connect(&bh, &Brauhelfer::modified, [&]() {
                const double mm = sud->data(row, ModelSud::ColMenge).toDouble();
                if (anzeige > 0.0 && std::fabs(mm - anzeige) > 1e-6 && zurueckgeschrieben < 20)
                {
                    if (std::getenv("KBH_TRACE"))
                        out << "  zurueck: Anzeige " << anzeige << " Modell " << QString::number(mm, 'f', 9) << "\n";
                    ++zurueckgeschrieben;
                    anzeige = mm;
                    sud->setData(row, ModelSud::ColMenge, mm);
                }
            });
            for (double v : {3.0, 30.0, 0.0, 3.0, 30.0, 300.0, 30.0, 30.5})
            {
                anzeige = v;
                sud->setData(row, ModelSud::ColMenge, v);
                if (std::getenv("KBH_TRACE"))
                    out << "  tippe " << v << " -> Menge " << QString::number(sud->data(row, ModelSud::ColMenge).toDouble(), 'f', 6)
                        << " S " << QString::number(summeMalz(), 'f', 6) << "\n";
            }
            pruefe(std::fabs(sud->data(row, ModelSud::ColMenge).toDouble() - 30.5) < 1e-6,
                   QStringLiteral("Tippen 30,5: Menge %1").arg(sud->data(row, ModelSud::ColMenge).toDouble()));
            QObject::disconnect(verb);
            anzeige = 0.0;
            pruefe(zurueckgeschrieben == 0, QStringLiteral("Tippen: Mengenfeld schreibt %1x zurueck (Rekursion)").arg(zurueckgeschrieben));
            sud->setData(row, ModelSud::ColMenge, menge0);
            d = snapshotDiff(n0, kern());
            pruefe(d.isEmpty(), QStringLiteral("Tippen zurueck nicht exakt: ") + d.mid(0, 3).join(QStringLiteral("; ")));

            // zurueck auf Planen
            sud->setData(row, ModelSud::ColberechnungsArtWasser, bestand);
            sud->setData(row, ModelSud::ColberechnungsArtMalz, static_cast<int>(Brauhelfer::BerechnungsartMalz::ZielSW));
            sud->setData(row, ModelSud::ColberechnungsArtHopfen, static_cast<int>(Brauhelfer::BerechnungsartHopfen::IBU));
            d = snapshotDiff(n0, kern());
            pruefe(d.isEmpty(), QStringLiteral("Wechsel ->Planen aendert: ") + d.mid(0, 3).join(QStringLiteral("; ")));
        }

        const bool ok = probleme.isEmpty();
        if (!ok)
            ++fehler;
        if (mengeSkaliert > 0.0)
            out << "[Nachbrauen ok, skaliert auf " << QString::number(mengeSkaliert, 'f', 2) << " L] ";
        out << (ok ? "OK    " : "FEHLER") << " Sud '" << name << "'" << (sonder ? " (Sonderanlage)" : "")
            << " S " << QString::number(schuet, 'f', 3) << " kg HG " << QString::number(sud->data(row, ModelSud::Colerg_WHauptguss).toDouble(), 'f', 2)
            << " NG " << QString::number(sud->data(row, ModelSud::Colerg_WNachguss).toDouble(), 'f', 2)
            << " -> NG-Faktor " << QString::number(b.value(QStringLiteral("Sud.FaktorNachguss")).toDouble(), 'f', 3);
        if (!ok)
            out << "\n      " << probleme.join(QStringLiteral("\n      "));
        out << "\n";
    }
    out << (fehler == 0 ? QStringLiteral("Rundlauftest Wasser: alle OK\n") : QStringLiteral("Rundlauftest Wasser: %1 Fehler\n").arg(fehler));
    return fehler;
}

// Rundlauftest Modell "Bittere nach Kochende" (ext-s11): Whirlpool mit Abkuehlkurve.
// Physik-Plausibilitaet von BierCalc::whirlpoolMinuten, dann je Sud (Absetzzeit 30 min) in
// jeder Hopfen-Berechnungsart Bestand -> Whirlpool -> Bestand: Mengen unveraendert, IBU-Anteil
// jeder Kochgabe genau im Verhaeltnis (1-e^(-0,04*(t+W))) / (1-e^(-0,04*(t+0,549*t_iso))),
// IBU = Summe Anteile, Rueckweg exakt. Aussentemperatur +10 K und Deckel erhoehen die IBU.
static int rundlaufNachiso(Brauhelfer& bh, QTextStream& out)
{
    int fehler = 0;
    // Physik: 20 L, Topf 36 cm, 20 °C, offen, 30 min
    {
        QStringList p;
        double t30 = 0.0, t10 = 0.0, tDeckel = 0.0, tWarm = 0.0, tF2 = 0.0;
        const double w30 = BierCalc::whirlpoolMinuten(20, 36, 20, false, 1.0, 0, 30, &t30);
        BierCalc::whirlpoolMinuten(20, 36, 20, false, 1.0, 0, 10, &t10);
        const double wDeckel = BierCalc::whirlpoolMinuten(20, 36, 20, true, 1.0, 0, 30, &tDeckel);
        BierCalc::whirlpoolMinuten(20, 36, 30, false, 1.0, 0, 30, &tWarm);
        BierCalc::whirlpoolMinuten(20, 36, 20, false, 2.0, 0, 30, &tF2);
        const double wTeil = BierCalc::whirlpoolMinuten(20, 36, 20, false, 1.0, 10, 30);
        const double w10 = BierCalc::whirlpoolMinuten(20, 36, 20, false, 1.0, 0, 10);
        if (!(t30 > 20.0 && t30 < t10 && t10 < 100.0)) p << QStringLiteral("Temperatur faellt nicht plausibel");
        if (!(tDeckel > t30)) p << QStringLiteral("Deckel kuehlt nicht langsamer");
        if (!(tWarm > t30)) p << QStringLiteral("Aussentemperatur ohne Wirkung");
        if (!(tF2 < t30)) p << QStringLiteral("Faktor 2 kuehlt nicht schneller");
        if (!(w30 > 0.0 && w30 <= 30.0 * BierCalc::isomerisierungsrate(100.0) + 1e-9)) p << QStringLiteral("wirksame Minuten ausserhalb");
        if (!(wDeckel > w30)) p << QStringLiteral("Deckel: wirksame Minuten nicht hoeher");
        if (std::fabs(w10 + wTeil - w30) > 1e-9) p << QStringLiteral("Teilintegrale addieren sich nicht");
        out << (p.isEmpty() ? "OK    " : "FEHLER") << " Physik 20 L / 36 cm / 20 °C offen: nach 10 min " << QString::number(t10, 'f', 1)
            << " °C, nach 30 min " << QString::number(t30, 'f', 1) << " °C (Deckel " << QString::number(tDeckel, 'f', 1)
            << " °C), wirksam " << QString::number(w30, 'f', 1) << " min (bisher 0,549*30 = "
            << QString::number(30 * BierCalc::isomerisierungsrate(80.0), 'f', 1) << ")\n";
        if (!p.isEmpty())
        {
            ++fehler;
            out << "      " << p.join(QStringLiteral("\n      ")) << "\n";
        }
    }
    ModelSud* sud = bh.modelSud();
    ModelHopfengaben* m = bh.modelHopfengaben();
    const int colDel = m->fieldIndex(QStringLiteral("deleted"));
    const int bestand = static_cast<int>(Brauhelfer::NachisoModell::Bestand);
    const int whirlpool = static_cast<int>(Brauhelfer::NachisoModell::Whirlpool);
    for (int row = 0; row < sud->rowCount(); ++row)
    {
        const QString name = sud->data(row, ModelSud::ColSudname).toString();
        sud->setData(row, ModelSud::ColStatus, static_cast<int>(Brauhelfer::SudStatus::Rezept));
        const QVariant sudId = sud->data(row, ModelSud::ColID);
        QList<int> gaben;
        for (int r = 0; r < m->rowCount(); ++r)
            if (m->data(r, ModelHopfengaben::ColSudID) == sudId && !m->data(r, colDel).toBool())
                gaben.append(r);
        if (gaben.isEmpty())
        {
            out << "--     Sud '" << name << "' ohne Hopfengaben\n";
            continue;
        }
        QStringList probleme;
        auto pruefe = [&](bool bedingung, const QString& text) { if (!bedingung) probleme << text; };
        sud->setData(row, ModelSud::ColNachisoModell, bestand);
        setArt(bh, row, Brauhelfer::BerechnungsartHopfen::IBUBerechnet);
        sud->setData(row, ModelSud::ColNachisomerisierungszeit, 30);
        const double tIso = 30.0;
        double ibuB = 0.0, ibuW = 0.0, wMin = 0.0, tEnde = 0.0;
        for (Brauhelfer::BerechnungsartHopfen art : {Brauhelfer::BerechnungsartHopfen::Gewicht, Brauhelfer::BerechnungsartHopfen::IBU,
                                                     Brauhelfer::BerechnungsartHopfen::IBUBerechnet, Brauhelfer::BerechnungsartHopfen::Keine})
        {
            setArt(bh, row, art);
            const QString a = QString::number(static_cast<int>(art));
            const HopfenStand s0 = hopfenStand(bh, row);
            QList<double> anteil0;
            for (int r : gaben)
                anteil0.append(m->data(r, ModelHopfengaben::ColIBUAnteil).toDouble());
            sud->setData(row, ModelSud::ColNachisoModell, whirlpool);
            const HopfenStand s1 = hopfenStand(bh, row);
            wMin = sud->data(row, ModelSud::ColWhirlpoolWirksameZeit).toDouble();
            tEnde = sud->data(row, ModelSud::ColWhirlpoolEndtemperatur).toDouble();
            HopfenStand n0 = s0, n1 = s1;
            n0.ibu = n1.ibu = 0.0;
            pruefe(maxRelDiff(n0, n1) <= 1e-9, QStringLiteral("Art %1: Mengen veraendert").arg(a));
            double summe = 0.0;
            for (int i = 0; i < gaben.size(); ++i)
            {
                const double anteil1 = m->data(gaben[i], ModelHopfengaben::ColIBUAnteil).toDouble();
                summe += anteil1;
                const double t = m->data(gaben[i], ModelHopfengaben::ColZeit).toDouble();
                if (t >= 0.0 && anteil0[i] > 0.0)
                {
                    const double verh = (1 - exp(-0.04 * (t + wMin))) / (1 - exp(-0.04 * (t + tIso * BierCalc::isomerisierungsrate(80.0))));
                    pruefe(std::fabs(anteil1 / anteil0[i] - verh) <= 1e-9,
                           QStringLiteral("Art %1: Gabe %2 Verhaeltnis %3 statt %4").arg(a).arg(i).arg(anteil1 / anteil0[i]).arg(verh));
                }
            }
            if (art != Brauhelfer::BerechnungsartHopfen::Keine)
                pruefe(std::fabs(s1.ibu - summe) <= 1e-9 * std::max(1.0, summe), QStringLiteral("Art %1: IBU %2 != Summe Anteile %3").arg(a).arg(s1.ibu).arg(summe));
            else
                pruefe(s1.ibu == s0.ibu, QStringLiteral("Art Keine: IBU veraendert"));
            if (art == Brauhelfer::BerechnungsartHopfen::IBUBerechnet)
            {
                ibuB = s0.ibu;
                ibuW = s1.ibu;
                // Aussentemperatur und Deckel wirken; zurueck exakt
                const double ta = sud->data(row, ModelSud::ColAussentemperatur).toDouble();
                sud->setData(row, ModelSud::ColAussentemperatur, ta + 10.0);
                pruefe(sud->data(row, ModelSud::ColIBU).toDouble() > s1.ibu, QStringLiteral("Aussentemperatur +10: IBU nicht gestiegen"));
                sud->setData(row, ModelSud::ColAussentemperatur, ta);
                sud->setData(row, ModelSud::ColWhirlpoolDeckel, 1);
                pruefe(sud->data(row, ModelSud::ColIBU).toDouble() > s1.ibu, QStringLiteral("Deckel: IBU nicht gestiegen"));
                sud->setData(row, ModelSud::ColWhirlpoolDeckel, 0);
                pruefe(maxRelDiff(s1, hopfenStand(bh, row)) <= 1e-9, QStringLiteral("Aussentemperatur/Deckel zurueck nicht exakt"));
            }
            sud->setData(row, ModelSud::ColNachisoModell, bestand);
            pruefe(maxRelDiff(s0, hopfenStand(bh, row)) <= 1e-9, QStringLiteral("Art %1: Rueckweg nicht exakt").arg(a));
        }
        const bool ok = probleme.isEmpty();
        if (!ok)
            ++fehler;
        out << (ok ? "OK    " : "FEHLER") << " Sud '" << name << "' Absetzzeit 30 min: Ende " << QString::number(tEnde, 'f', 1)
            << " °C, wirksam " << QString::number(wMin, 'f', 1) << " min; IBU bisher " << QString::number(ibuB, 'f', 2)
            << " -> Whirlpool " << QString::number(ibuW, 'f', 2) << "\n";
        if (!ok)
            out << "      " << probleme.join(QStringLiteral("\n      ")) << "\n";
    }
    out << (fehler == 0 ? QStringLiteral("Rundlauftest Nachiso: alle OK\n") : QStringLiteral("Rundlauftest Nachiso: %1 Fehler\n").arg(fehler));
    return fehler;
}

static int rundlaufProtokoll(Brauhelfer& bh, QTextStream& out)
{
    // Brauprotokoll (ext-s12): Messwerte schuetzen Ist-Felder vor der Soll-Vorbelegung,
    // Entfernen faellt exakt auf die Vorbelegung zurueck.
    ModelSud* sud = bh.modelSud();
    ModelMesswerte* mw = bh.modelMesswerte();
    const QList<int> istFelder = {ModelSud::ColWuerzemengeKochbeginn, ModelSud::ColWuerzemengeVorHopfenseihen, ModelSud::ColWuerzemengeKochende,
                                  ModelSud::ColWuerzemengeAnstellen, ModelSud::ColJungbiermengeAbfuellen, ModelSud::ColSWKochbeginn,
                                  ModelSud::ColSWKochende, ModelSud::ColSWAnstellen, ModelSud::ColSWJungbier};
    auto istStand = [&](int row) { QList<double> l; for (int c : istFelder) l.append(sud->data(row, c).toDouble()); return l; };
    int fehler = 0;
    for (int row = 0; row < sud->rowCount(); ++row)
    {
        const QString name = sud->data(row, ModelSud::ColSudname).toString();
        const QVariant sudId = sud->data(row, ModelSud::ColID);
        QStringList probleme;
        auto pruefe = [&](bool bedingung, const QString& text) { if (!bedingung) probleme << text; };
        sud->setData(row, ModelSud::ColStatus, static_cast<int>(Brauhelfer::SudStatus::Rezept));
        const double sw = sud->data(row, ModelSud::ColSW).toDouble();
        const double menge = sud->data(row, ModelSud::ColMenge).toDouble();
        // vorhandene Messwerte des Suds (z. B. aus einem App-Test) im Speicher entfernen
        for (int r = mw->rowCount() - 1; r >= 0; --r)
            if (mw->data(r, ModelMesswerte::ColSudID) == sudId && !mw->data(r, ModelMesswerte::ColDeleted).toBool())
                mw->removeRow(r);
        // Ausgangslage stimmig machen: Vorbelegung aller Ist-Felder aus den Sollwerten
        sud->setData(row, ModelSud::ColSW, sw);
        sud->setData(row, ModelSud::ColMenge, menge);
        const QList<double> s0 = istStand(row);
        for (int i = 0; i < istFelder.size(); ++i)
            pruefe(std::fabs(s0[i] - sud->istVorbelegung(row, istFelder[i]).toDouble()) <= 1e-9,
                   QStringLiteral("Vorbelegung Feld %1: %2 statt %3").arg(sud->fieldName(istFelder[i])).arg(s0[i]).arg(sud->istVorbelegung(row, istFelder[i]).toDouble()));
        pruefe(sud->data(row, ModelSud::ColMengeEffektivQuelle).toInt() == static_cast<int>(ModelSud::MengeQuelle::Soll), QStringLiteral("Quelle ohne Messwert nicht Soll"));

        // Messen
        const double vKb = s0[0] + 1.5, swKb = s0[5] - 0.7, vAn = s0[3] - 1.2;
        const double sollKb = sud->data(row, ModelSud::ColMengeSollKochbeginn).toDouble();
        sud->setzeMesswert(row, ModelMesswerte::SchrittKochbeginn, ModelMesswerte::GroesseVolumen, vKb, ModelMesswerte::MethodeMessstab);
        sud->setzeMesswert(row, ModelMesswerte::SchrittKochbeginn, ModelMesswerte::GroesseExtrakt, swKb, ModelMesswerte::MethodeRefraktometer);
        sud->setzeMesswert(row, ModelMesswerte::SchrittAnstellen, ModelMesswerte::GroesseVolumen, vAn);
        sud->setzeMesswert(row, ModelMesswerte::SchrittMaischschritt + 1, ModelMesswerte::GroesseDauerRast, 47.0, ModelMesswerte::MethodeUhr, QString(), 45.0);
        pruefe(sud->data(row, ModelSud::ColWuerzemengeKochbeginn).toDouble() == vKb, QStringLiteral("Sud-Feld Kochbeginn != Messwert"));
        pruefe(sud->data(row, ModelSud::ColSWKochbeginn).toDouble() == swKb, QStringLiteral("Sud-Feld SW Kochbeginn != Messwert"));
        pruefe(sud->data(row, ModelSud::ColWuerzemengeAnstellen).toDouble() == vAn, QStringLiteral("Sud-Feld Anstellen != Messwert"));
        pruefe(std::fabs(sud->data(row, ModelSud::ColWuerzemengeKochende).toDouble() - vKb) <= 1e-9, QStringLiteral("Kochende folgt Messwert Kochbeginn nicht"));
        pruefe(mw->data(mw->zeile(sudId, ModelMesswerte::SchrittKochbeginn, ModelMesswerte::GroesseVolumen), ModelMesswerte::ColSollwert).toDouble() == sollKb,
               QStringLiteral("Sollwert-Snapshot Kochbeginn falsch"));
        pruefe(mw->wert(sudId, ModelMesswerte::SchrittMaischschritt + 1, ModelMesswerte::GroesseDauerRast).toDouble() == 47.0, QStringLiteral("Maischschritt-Dauer nicht gespeichert"));
        pruefe(sud->istGemessen(row, ModelSud::ColWuerzemengeKochbeginn) && !sud->istGemessen(row, ModelSud::ColWuerzemengeKochende), QStringLiteral("istGemessen falsch"));
        pruefe(sud->data(row, ModelSud::ColMengeEffektiv).toDouble() == vAn
               && sud->data(row, ModelSud::ColMengeEffektivQuelle).toInt() == static_cast<int>(ModelSud::MengeQuelle::Gemessen), QStringLiteral("effektive Menge nicht Messwert Anstellen"));

        // Rezept aendern: Messwerte bleiben
        sud->setData(row, ModelSud::ColSW, sw + 0.5);
        sud->setData(row, ModelSud::ColMenge, menge + 2.0);
        sud->setData(row, ModelSud::ColSpeisemenge, sud->data(row, ModelSud::ColSpeisemenge).toDouble() + 0.3);
        pruefe(sud->data(row, ModelSud::ColWuerzemengeKochbeginn).toDouble() == vKb, QStringLiteral("Rezeptaenderung ueberschreibt Messwert Kochbeginn"));
        pruefe(sud->data(row, ModelSud::ColSWKochbeginn).toDouble() == swKb, QStringLiteral("Rezeptaenderung ueberschreibt Messwert SW Kochbeginn"));
        pruefe(sud->data(row, ModelSud::ColWuerzemengeAnstellen).toDouble() == vAn, QStringLiteral("Rezeptaenderung ueberschreibt Messwert Anstellen"));
        sud->setData(row, ModelSud::ColSpeisemenge, sud->data(row, ModelSud::ColSpeisemenge).toDouble() - 0.3);
        sud->setData(row, ModelSud::ColSW, sw);
        sud->setData(row, ModelSud::ColMenge, menge);

        // Entfernen: zurueck auf die Vorbelegung
        sud->setzeMesswert(row, ModelMesswerte::SchrittKochbeginn, ModelMesswerte::GroesseVolumen, QVariant());
        sud->setzeMesswert(row, ModelMesswerte::SchrittKochbeginn, ModelMesswerte::GroesseExtrakt, QVariant());
        sud->setzeMesswert(row, ModelMesswerte::SchrittAnstellen, ModelMesswerte::GroesseVolumen, QVariant());
        sud->setzeMesswert(row, ModelMesswerte::SchrittMaischschritt + 1, ModelMesswerte::GroesseDauerRast, QVariant());
        const QList<double> s1 = istStand(row);
        for (int i = 0; i < istFelder.size(); ++i)
            pruefe(std::fabs(s1[i] - s0[i]) <= 1e-9 * std::max(1.0, std::fabs(s0[i])),
                   QStringLiteral("Rueckweg Feld %1: %2 statt %3").arg(sud->fieldName(istFelder[i])).arg(s1[i]).arg(s0[i]));
        pruefe(mw->zeile(sudId, ModelMesswerte::SchrittKochbeginn, ModelMesswerte::GroesseVolumen) < 0
               && !mw->wert(sudId, ModelMesswerte::SchrittMaischschritt + 1, ModelMesswerte::GroesseDauerRast).isValid(), QStringLiteral("Messwerte nicht entfernt"));
        pruefe(sud->data(row, ModelSud::ColMengeEffektivQuelle).toInt() == static_cast<int>(ModelSud::MengeQuelle::Soll), QStringLiteral("Quelle nach Entfernen nicht Soll"));

        const bool ok = probleme.isEmpty();
        if (!ok)
            ++fehler;
        out << (ok ? "OK    " : "FEHLER") << " Sud '" << name << "'\n";
        if (!ok)
            out << "      " << probleme.join(QStringLiteral("\n      ")) << "\n";
    }
    out << (fehler == 0 ? QStringLiteral("Rundlauftest Protokoll: alle OK\n") : QStringLiteral("Rundlauftest Protokoll: %1 Fehler\n").arg(fehler));
    return fehler;
}

static int umkehrTest(Brauhelfer& bh, QTextStream& out)
{
    struct Feld { int col; const char* name; double delta; int hopfenArt; int malzArt = 0; };
    const QList<Feld> felder = {
        {ModelSud::ColMenge, "Menge (Malz fest)", 2.0, -2, 1},
        {ModelSud::ColSudhausausbeute, "Sudhausausbeute (Malz fest)", 2.0, -2, 1},
        {ModelSud::ColIBU, "IBU (Bittereanteil)", 1.0, 1},
        {ModelSud::ColIBU, "IBU (Gewichtsanteil)", 1.0, 0},
        {ModelSud::ColSW, "SW", 0.5, -2},
        {ModelSud::ColMenge, "Menge", 2.0, -2},
        {ModelSud::ColSudhausausbeute, "Sudhausausbeute", 2.0, -2},
        {ModelSud::ColVerdampfungsrate, "Verdampfungsrate", 1.0, -2},
        {ModelSud::ColKochdauer, "Kochdauer", 10.0, -2},
        {ModelSud::ColNachisomerisierungszeit, "Nachisomerisierungszeit", 5.0, -2},
        {ModelSud::ColFaktorHauptguss, "FaktorHauptguss", 0.5, -2},
        {ModelSud::ColhighGravityFaktor, "highGravityFaktor", 10.0, -2},
        {ModelSud::ColVergaerungsgrad, "Vergaerungsgrad", 2.0, -2},
        {ModelSud::ColCO2, "CO2", 0.5, -2}};
    int fehler = 0;
    for (int row = 0; row < bh.modelSud()->rowCount(); ++row)
    {
        ModelSud* sud = bh.modelSud();
        const QString name = sud->data(row, ModelSud::ColSudname).toString();
        sud->setData(row, ModelSud::ColStatus, static_cast<int>(Brauhelfer::SudStatus::Rezept));
        for (const Feld& f : felder)
        {
            if (f.hopfenArt != -2)
                sud->setData(row, ModelSud::ColberechnungsArtHopfen, f.hopfenArt);
            sud->setData(row, ModelSud::ColberechnungsArtMalz, f.malzArt);
            const double v0 = sud->data(row, f.col).toDouble();
            // 1. Durchgang: "erste Eingabe gleicht an" (inkonsistente Vorlage wird stimmig) - erwartet
            const QMap<QString, QVariant> start = sudSnapshot(bh, row);
            sud->setData(row, f.col, v0 + f.delta);
            sud->setData(row, f.col, v0);
            const QMap<QString, QVariant> vorher = sudSnapshot(bh, row);
            const int angeglichen = snapshotDiff(start, vorher).size();
            // 2. Durchgang: jetzt muss das Aendern/Zuruecksetzen exakt umkehrbar sein
            sud->setData(row, f.col, v0 + f.delta);
            sud->setData(row, f.col, v0);
            const QStringList exakt = snapshotDiff(vorher, sudSnapshot(bh, row));
            if (angeglichen > 0 && exakt.isEmpty())
            {
                if (f.col == ModelSud::ColSW || f.col == ModelSud::ColMenge)
                    out << "BEKANNT (S12): Braudaten mit Sollwerten ueberschrieben  ";
                else
                    out << "erste Eingabe glich an (erwartet), danach umkehrbar  ";
                out << name << " / " << f.name << ": " << angeglichen << " Feld(er)\n";
            }
            // wie in der GUI: Ruecksetzen auf den angezeigten (gerundeten) Wert
            const int dez = (f.col == ModelSud::ColIBU || f.col == ModelSud::ColKochdauer || f.col == ModelSud::ColNachisomerisierungszeit
                             || f.col == ModelSud::ColhighGravityFaktor || f.col == ModelSud::ColVergaerungsgrad) ? 0 : 1;
            const double angezeigt = std::round(v0 * std::pow(10, dez)) / std::pow(10, dez);
            QString hinweis;
            if (angezeigt != v0)
                hinweis = QStringLiteral(" (gespeichert %1, angezeigt %2)").arg(v0, 0, 'g', 12).arg(angezeigt);
            if (!exakt.isEmpty())
            {
                ++fehler;
                out << "NICHT UMKEHRBAR  " << name << " / " << f.name << hinweis << ": " << exakt.size() << " Feld(er)\n";
                for (const QString& z : exakt.mid(0, 8))
                    out << "      " << z << "\n";
            }
            else if (!hinweis.isEmpty())
            {
                out << "ok, aber Anzeige gerundet  " << name << " / " << f.name << hinweis << "\n";
            }
        }
    }
    out << (fehler == 0 ? QStringLiteral("Umkehrtest: alle exakt umkehrbar\n") : QStringLiteral("Umkehrtest: %1 nicht umkehrbar\n").arg(fehler));
    return fehler;
}

static QJsonArray dumpModel(SqlTableModel* model)
{
    QJsonArray rows;
    const int cols = model->columnCount();
    for (int r = 0; r < model->rowCount(); ++r)
    {
        QJsonObject obj;
        for (int c = 0; c < cols; ++c)
        {
            const QString name = model->fieldName(c);
            if (name.isEmpty() || name == QStringLiteral("deleted"))
                continue;
            obj.insert(name, toJson(model->data(r, c)));
        }
        rows.append(obj);
    }
    return rows;
}

// ---- Rundlauftest Farbmalz-Zugabe im Maischplan (ext-s12b) ----
// Je Sud mit mind. 2 Malzen: dunkelstes Malz in einer neuen letzten Maischplan-Zeile "Zuschuetten"
// (8 min) zugeben. Pruefungen: Extrakt/Schuettung unveraendert, Malzanteil der Zeile = Prozent des
// Malzes und Einmaischen um denselben Wert kleiner, Farbe sinkt im Verhaeltnis (1 - f(t)),
// tau sehr klein = volle Farbe (exakt), Kontaktzeit mit Aufheizschritt, Entfernen = exakt wie vorher.
static int rundlaufFarbmalz(Brauhelfer& bh, QTextStream& out)
{
    int fehler = 0;
    ModelSud* sud = bh.modelSud();
    ModelMaischplan* mp = bh.modelMaischplan();
    ModelMalzschuettung* ms = bh.modelMalzschuettung();
    const int colDelMp = mp->fieldIndex(QStringLiteral("deleted"));
    const int colDelMs = ms->fieldIndex(QStringLiteral("deleted"));
    const int zuschuetten = static_cast<int>(Brauhelfer::RastTyp::Zuschuetten);
    const int einmaischen = static_cast<int>(Brauhelfer::RastTyp::Einmaischen);
    for (int row = 0; row < sud->rowCount(); ++row)
    {
        const QString name = sud->data(row, ModelSud::ColSudname).toString();
        sud->setData(row, ModelSud::ColStatus, static_cast<int>(Brauhelfer::SudStatus::Rezept));
        const QVariant sudId = sud->data(row, ModelSud::ColID);
        QString malz;
        double farbeMalz = -1.0, prozent = 0.0;
        int anzahl = 0;
        for (int r = 0; r < ms->rowCount(); ++r)
        {
            if (ms->data(r, ModelMalzschuettung::ColSudID) != sudId || ms->data(r, colDelMs).toBool())
                continue;
            ++anzahl;
            double f = ms->data(r, ModelMalzschuettung::ColFarbe).toDouble();
            if (f > farbeMalz)
            {
                farbeMalz = f;
                malz = ms->data(r, ModelMalzschuettung::ColName).toString().trimmed();
                prozent = ms->data(r, ModelMalzschuettung::ColProzent).toDouble();
            }
        }
        int rowEin = -1;
        double lastT = 0.0;
        for (int r = 0; r < mp->rowCount(); ++r)
        {
            if (mp->data(r, ModelMaischplan::ColSudID) != sudId || mp->data(r, colDelMp).toBool())
                continue;
            if (rowEin < 0 && mp->data(r, ModelMaischplan::ColTyp).toInt() == einmaischen)
                rowEin = r;
            lastT = mp->data(r, ModelMaischplan::ColTempRast).toDouble();
        }
        if (mp->hatMalzZugabe(sudId))
        {
            out << "--     Sud '" << name << "' uebersprungen (hat bereits eine Malz-Zugabe im Maischplan)\n";
            continue;
        }
        if (anzahl < 2 || farbeMalz <= 0.0 || rowEin < 0)
        {
            out << "--     Sud '" << name << "' uebersprungen (weniger als 2 Malze oder kein Einmaischen)\n";
            continue;
        }
        sud->update(row);
        const double farbe0 = sud->data(row, ModelSud::Colerg_Farbe).toDouble();
        const double schuet0 = sud->data(row, ModelSud::Colerg_S_Gesamt).toDouble();
        const double sw0 = sud->data(row, ModelSud::ColSW).toDouble();
        const double ein0 = mp->data(rowEin, ModelMaischplan::ColAnteilMalz).toDouble();
        QStringList p;

        // Zugabe-Zeile anhaengen (wie GUI: Zeile anlegen, dann Malze zuordnen)
        QMap<int, QVariant> v;
        v[ModelMaischplan::ColSudID] = sudId;
        v[ModelMaischplan::ColTyp] = zuschuetten;
        v[ModelMaischplan::ColName] = QStringLiteral("Farbmalz-Zugabe");
        v[ModelMaischplan::ColAnteilWasser] = 0;
        v[ModelMaischplan::ColAnteilMalz] = 0;
        v[ModelMaischplan::ColTempMalz] = 21;
        v[ModelMaischplan::ColTempRast] = lastT;
        v[ModelMaischplan::ColDauerRast] = 8;
        const int rowZu = mp->append(v);
        mp->setData(rowZu, ModelMaischplan::ColDauerRast, 8);   // Art setzt Standarddauer
        const double farbeOhne = sud->data(row, ModelSud::Colerg_Farbe).toDouble();
        if (farbeOhne != farbe0)
            p << QStringLiteral("Zeile ohne Zuordnung aendert Farbe (%1 -> %2)").arg(farbe0).arg(farbeOhne);
        mp->setData(rowZu, ModelMaischplan::ColMalze, malz);

        const double kontakt = mp->kontaktzeit(rowZu);
        const double farbeTau10 = sud->data(row, ModelSud::Colerg_Farbe).toDouble();
        if (std::fabs(kontakt - 8.0) > 1e-12)
            p << QStringLiteral("Kontaktzeit %1 statt 8 min").arg(kontakt);
        if (!(farbeTau10 < farbe0))
            p << QStringLiteral("Farbe sinkt nicht (%1 -> %2)").arg(farbe0).arg(farbeTau10);
        if (sud->data(row, ModelSud::Colerg_S_Gesamt).toDouble() != schuet0 || sud->data(row, ModelSud::ColSW).toDouble() != sw0)
            p << QStringLiteral("Schuettung/SW veraendert");
        const double anteilZu = mp->data(rowZu, ModelMaischplan::ColAnteilMalz).toDouble();
        const double anteilEin = mp->data(rowEin, ModelMaischplan::ColAnteilMalz).toDouble();
        if (std::fabs(anteilZu - prozent) > 1e-9)
            p << QStringLiteral("Malzanteil Zugabe %1 statt %2 %").arg(anteilZu).arg(prozent);
        if (std::fabs(anteilEin - (ein0 - prozent)) > 1e-9)
            p << QStringLiteral("Einmaischen %1 statt %2 %").arg(anteilEin).arg(ein0 - prozent);

        // tau sehr klein -> volle Farbe (exakt); tau sehr gross -> Farbe des Malzes ~0; Verhaeltnis (1 - f)
        bh.setFarbmalzTau(1e-3);
        const double farbeVoll = sud->data(row, ModelSud::Colerg_Farbe).toDouble();
        bh.setFarbmalzTau(1e12);
        const double farbeNull = sud->data(row, ModelSud::Colerg_Farbe).toDouble();
        bh.setFarbmalzTau(10.0);
        if (farbeVoll != farbe0)
            p << QStringLiteral("tau->0: Farbe %1 statt %2").arg(farbeVoll, 0, 'g', 15).arg(farbe0, 0, 'g', 15);
        const double erwartet = (1.0 - BierCalc::farbausbeute(8.0, 10.0));
        const double ist = (farbe0 - farbeTau10) / (farbe0 - farbeNull);
        if (std::fabs(ist - erwartet) > 1e-6)
            p << QStringLiteral("Farbminderung %1 statt %2 von voll").arg(ist).arg(erwartet);
        if (sud->data(row, ModelSud::Colerg_Farbe).toDouble() != farbeTau10)
            p << QStringLiteral("tau zurueck: Farbe nicht wie vorher");

        // weiterer Aufheizschritt danach: +6 K, 5 min -> Kontaktzeit 8 + 6/Rate + 5
        QMap<int, QVariant> v2;
        v2[ModelMaischplan::ColSudID] = sudId;
        v2[ModelMaischplan::ColTyp] = static_cast<int>(Brauhelfer::RastTyp::Aufheizen);
        v2[ModelMaischplan::ColName] = QStringLiteral("Test");
        v2[ModelMaischplan::ColTempRast] = lastT + 6;
        v2[ModelMaischplan::ColDauerRast] = 5;
        const int rowAuf = mp->append(v2);
        mp->setData(rowAuf, ModelMaischplan::ColTempRast, lastT + 6);
        mp->setData(rowAuf, ModelMaischplan::ColDauerRast, 5);
        const double kontakt2 = mp->kontaktzeit(rowZu);
        const double kontakt2Soll = 8.0 + qRound(6.0 / bh.aufheizrate()) + 5.0;
        if (std::fabs(kontakt2 - kontakt2Soll) > 1e-12)
            p << QStringLiteral("Kontaktzeit mit Aufheizen %1 statt %2").arg(kontakt2).arg(kontakt2Soll);
        if (!(sud->data(row, ModelSud::Colerg_Farbe).toDouble() > farbeTau10))
            p << QStringLiteral("laengere Kontaktzeit erhoeht Farbe nicht");
        mp->removeRow(rowAuf);
        if (sud->data(row, ModelSud::Colerg_Farbe).toDouble() != farbeTau10)
            p << QStringLiteral("Aufheizschritt entfernt: Farbe nicht wie vorher");

        // Zuordnung entfernen, Zeile entfernen -> Farbe exakt wie vorher
        mp->setData(rowZu, ModelMaischplan::ColMalze, QString());
        if (sud->data(row, ModelSud::Colerg_Farbe).toDouble() != farbe0)
            p << QStringLiteral("Zuordnung entfernt: Farbe %1 statt %2").arg(sud->data(row, ModelSud::Colerg_Farbe).toDouble(), 0, 'g', 15).arg(farbe0, 0, 'g', 15);
        mp->removeRow(rowZu);
        if (sud->data(row, ModelSud::Colerg_Farbe).toDouble() != farbe0)
            p << QStringLiteral("Zeile entfernt: Farbe nicht wie vorher");

        out << (p.isEmpty() ? "OK    " : "FEHLER") << " " << name << ": " << malz << " (" << farbeMalz << " EBC, "
            << QString::number(prozent, 'f', 1) << " %) 8 min -> Farbe " << QString::number(farbe0, 'f', 2) << " -> "
            << QString::number(farbeTau10, 'f', 2) << " EBC (Ausbeute " << QString::number(BierCalc::farbausbeute(8, 10) * 100, 'f', 0) << " %)\n";
        if (!p.isEmpty())
        {
            ++fehler;
            out << "      " << p.join(QStringLiteral("\n      ")) << "\n";
        }
    }
    out << (fehler == 0 ? "Rundlauftest Farbmalz: alle OK\n" : QStringLiteral("Rundlauftest Farbmalz: %1 Fehler\n").arg(fehler));
    return fehler;
}

// ---- Rundlauftest Abfuellart (ext-s13) ----
static bool gleich(double a, double b)
{
    return std::fabs(a - b) <= 1e-9 * std::max(1.0, std::max(std::fabs(a), std::fabs(b)));
}

static int rundlaufAbfuellart(Brauhelfer& bh, QTextStream& out)
{
    int fehler = 0;
    ModelSud* sud = bh.modelSud();
    const QStringList nurArt = {QStringLiteral("Sud.Abfuellart"), QStringLiteral("Sud.AbfuellartEffektiv")};
    for (int row = 0; row < sud->rowCount(); ++row)
    {
        const QString name = sud->data(row, ModelSud::ColSudname).toString();
        sud->setData(row, ModelSud::ColStatus, static_cast<int>(Brauhelfer::SudStatus::Rezept));
        QStringList p;
        const QVariant artAlt = sud->data(row, ModelSud::ColAbfuellart);
        const QVariant spundenAlt = sud->data(row, ModelSud::ColSpunden);
        const QVariant sgpAlt = sud->data(row, ModelSud::ColSchnellgaerprobeAktiv);
        const QVariant zplAlt = sud->data(row, ModelSud::ColZuckerProLiter);
        const QMap<QString, QVariant> s0 = sudSnapshot(bh, row);
        auto zahl = [&](int col) { return sud->data(row, col).toDouble(); };
        auto setze = [&](int col, const QVariant& v) { sud->setData(row, col, v); };
        const double menge = zahl(ModelSud::ColJungbiermengeAbfuellen);
        const double sw = zahl(ModelSud::ColSWIst);

        // 1) Ableitung wie bisher
        const bool spunden = spundenAlt.toBool();
        const bool speise = zahl(ModelSud::ColSpeisemenge) > 0.0;
        const int erwartet = spunden ? 4 : (speise ? 3 : 1);
        if (artAlt.toInt() == 0 && sud->data(row, ModelSud::ColAbfuellartEffektiv).toInt() != erwartet)
            p << QStringLiteral("abgeleitete Art %1 statt %2").arg(sud->data(row, ModelSud::ColAbfuellartEffektiv).toInt()).arg(erwartet);

        // 2) Auswahl der abgeleiteten Art aendert nichts (beim Spunden ohne Schnellgaerprobe nur der Alkohol);
        //    bei bereits gewaehlter Art (ab ext-s13) erneutes Setzen dieser Art
        const int auswahl = artAlt.toInt() > 0 ? artAlt.toInt() : erwartet;
        setze(ModelSud::ColAbfuellart, auswahl);
        {
            QStringList ohne = nurArt;
            if (auswahl == 4 && artAlt.toInt() == 0 && !sgpAlt.toBool())
                ohne << QStringLiteral("Sud.erg_Alkohol");
            const QStringList d = diffOhne(s0, sudSnapshot(bh, row), ohne);
            if (!d.isEmpty())
                p << QStringLiteral("Auswahl der Art %1 aendert: ").arg(auswahl) + d.join(QStringLiteral("; "));
        }

        // Fuer die folgenden Arten ohne Spunden-Kennzeichen (wie die GUI)
        setze(ModelSud::ColSpunden, false);
        const double vorschlag = zahl(ModelSud::ColZuckerProLiterVorschlag);

        // 3) Zucker gesamt: Speise wird nicht abgezogen
        setze(ModelSud::ColAbfuellart, 1);
        if (!gleich(zahl(ModelSud::ColZuckerAnteil), vorschlag * menge)) p << QStringLiteral("Art 1: Zucker != Vorschlag*Menge");
        if (zahl(ModelSud::ColSpeiseAnteil) != 0.0) p << QStringLiteral("Art 1: Speise != 0");
        {
            const double sre = sud->sreEnde(row); // ext-s21: ohne Schnellgaerprobe geschaetzt
            const double v = zahl(ModelSud::ColVerschneidungAbfuellen);
            const double alc = BierCalc::alkoholVonZucker(vorschlag);
            const double soll = BierCalc::alkohol(sw, sre, alc) / (1 + (alc > 0 ? v : 0.0) / menge);
            if (!gleich(zahl(ModelSud::Colerg_Alkohol), soll)) p << QStringLiteral("Art 1: Alkohol %1 statt %2").arg(zahl(ModelSud::Colerg_Alkohol)).arg(soll);
        }
        // 3a) ext-s21: ohne Schnellgaerprobe wird die Endvergaerung aus dem Vergaerungsgrad geschaetzt;
        //     ein hoeherer Restextrakt im Jungbier ergibt weniger Zucker
        {
            const QVariant sgpVorher = sud->data(row, ModelSud::ColSchnellgaerprobeAktiv);
            const QVariant sreAlt = sud->data(row, ModelSud::ColSWJungbier);
            setze(ModelSud::ColSchnellgaerprobeAktiv, false);
            const double sreErw = zahl(ModelSud::ColSREErwartet);
            setze(ModelSud::ColSWJungbier, sreErw);
            const double z0 = zahl(ModelSud::ColZuckerAnteil);
            const double a0 = zahl(ModelSud::Colerg_Alkohol);
            setze(ModelSud::ColSWJungbier, sreErw + 1.0);
            const double z1 = zahl(ModelSud::ColZuckerAnteil);
            const double a1 = zahl(ModelSud::Colerg_Alkohol);
            if (!gleich(sud->sreEnde(row), sreErw) || !sud->sreEndeGeschaetzt(row))
                p << QStringLiteral("Art 1 ohne Probe: Endvergaerung %1 statt %2").arg(sud->sreEnde(row)).arg(sreErw);
            if (z0 > 0.0 && !(z1 < z0))
                p << QStringLiteral("Art 1 ohne Probe: Restextrakt +1 °P, Zucker %1 nicht kleiner als %2").arg(z1).arg(z0);
            // Endvergaerung gleich, nur weniger Zucker => etwas weniger Alkohol
            if (z0 > 0.0 && !(a1 < a0))
                p << QStringLiteral("Art 1 ohne Probe: Alkohol %1 nicht kleiner als %2").arg(a1).arg(a0);
            // Jungbier weiter vergoren als erwartet => keine negative Restvergaerung
            setze(ModelSud::ColSWJungbier, std::max(0.0, sreErw - 0.5));
            if (!gleich(sud->sreEnde(row), std::max(0.0, sreErw - 0.5)))
                p << QStringLiteral("Art 1 ohne Probe: Endvergaerung nicht auf Jungbier begrenzt");
            setze(ModelSud::ColSWJungbier, sreAlt);
            setze(ModelSud::ColSchnellgaerprobeAktiv, sgpVorher);
        }

        // 4) Zucker je Flasche: ohne festen Wert = Vorschlag, mit festem Wert = fest; keine Verduennung
        setze(ModelSud::ColZuckerProLiter, QVariant());
        setze(ModelSud::ColAbfuellart, 2);
        if (!gleich(zahl(ModelSud::ColZuckerAnteil), vorschlag * menge)) p << QStringLiteral("Art 2 ohne Wert: Zucker != Vorschlag*Menge");
        setze(ModelSud::ColZuckerProLiter, 6.0);
        if (!gleich(zahl(ModelSud::ColZuckerAnteil), 6.0 * menge)) p << QStringLiteral("Art 2: Zucker != 6 g/L * Menge");
        {
            const double soll = BierCalc::alkohol(sw, sud->sreEnde(row), BierCalc::alkoholVonZucker(6.0));
            if (!gleich(zahl(ModelSud::Colerg_Alkohol), soll)) p << QStringLiteral("Art 2: Alkohol %1 statt %2").arg(zahl(ModelSud::Colerg_Alkohol)).arg(soll);
        }
        setze(ModelSud::ColZuckerProLiter, 0.0);
        if (zahl(ModelSud::ColZuckerAnteil) != 0.0) p << QStringLiteral("Art 2 mit 0 g/L: Zucker != 0");

        // 5) Zwangskarbonisierung: kein Zucker, keine Speise, kein Alkoholzuwachs
        setze(ModelSud::ColAbfuellart, 5);
        if (zahl(ModelSud::ColZuckerAnteil) != 0.0 || zahl(ModelSud::ColSpeiseAnteil) != 0.0) p << QStringLiteral("Art 5: Zucker/Speise != 0");
        if (!gleich(zahl(ModelSud::Colerg_Alkohol), BierCalc::alkohol(sw, zahl(ModelSud::ColSREIst)))) p << QStringLiteral("Art 5: Alkohol mit Zuwachs");

        // 6) Spunden: Alkohol = Rezept (erwarteter Vergaerungsgrad), mit Schnellgaerprobe = deren Restextrakt
        setze(ModelSud::ColSpunden, true);
        setze(ModelSud::ColAbfuellart, 4);
        setze(ModelSud::ColSchnellgaerprobeAktiv, false);
        if (zahl(ModelSud::ColZuckerAnteil) != 0.0) p << QStringLiteral("Art 4: Zucker != 0");
        if (!gleich(zahl(ModelSud::Colerg_Alkohol), BierCalc::alkohol(sw, sud->sreEnde(row)))) p << QStringLiteral("Art 4: Alkohol != Rezept");
        setze(ModelSud::ColSchnellgaerprobeAktiv, true);
        if (!gleich(zahl(ModelSud::Colerg_Alkohol), BierCalc::alkohol(sw, zahl(ModelSud::ColSWSchnellgaerprobe)))) p << QStringLiteral("Art 4: Alkohol != Schnellgaerprobe");
        const double alcSpunden = zahl(ModelSud::Colerg_Alkohol);

        // 6b) Spunden mit Zuckerausgleich: Zucker = fehlendes CO2 (Ende = Schnellgaerprobe bzw. Rezept)
        setze(ModelSud::ColAbfuellart, 6);
        for (bool sgp : {true, false})
        {
            setze(ModelSud::ColSchnellgaerprobeAktiv, sgp);
            const double sreEnde = sud->sreEnde(row); // ext-s21: hoechstens Restextrakt Jungbier
            const double sollSre = BierCalc::gruenschlauchzeitpunkt(zahl(ModelSud::ColCO2), sw, sreEnde, zahl(ModelSud::ColTemperaturJungbier));
            const double z = std::round(zahl(ModelSud::ColSWJungbier) * 10.0) >= std::round(sollSre * 10.0) ? 0.0
                           : std::max(0.0, BierCalc::zucker(zahl(ModelSud::ColCO2), sw, sreEnde, zahl(ModelSud::ColSWJungbier), zahl(ModelSud::ColTemperaturJungbier))) * menge;
            if (!gleich(zahl(ModelSud::ColZuckerAnteil), z)) p << QStringLiteral("Art 6: Zucker %1 statt %2").arg(zahl(ModelSud::ColZuckerAnteil)).arg(z);
            const double soll = BierCalc::alkohol(sw, sreEnde, BierCalc::alkoholVonZucker(z / menge));
            if (!gleich(zahl(ModelSud::Colerg_Alkohol), soll)) p << QStringLiteral("Art 6: Alkohol %1 statt %2").arg(zahl(ModelSud::Colerg_Alkohol)).arg(soll);
        }
        // Restextrakt deutlich zu tief (Jungbier endvergoren) => Zucker > 0
        {
            const QVariant sreAlt = sud->data(row, ModelSud::ColSWJungbier);
            setze(ModelSud::ColSWJungbier, zahl(ModelSud::ColSREErwartet));
            if (zahl(ModelSud::ColCO2) > BierCalc::co2(0.0, zahl(ModelSud::ColTemperaturJungbier)) && !(zahl(ModelSud::ColZuckerAnteil) > 0.0))
                p << QStringLiteral("Art 6: endvergoren, aber kein Zucker");
            setze(ModelSud::ColSWJungbier, sreAlt);
        }
        // Restextrakt genau auf dem (gerundeten) Sollwert => kein Zucker
        {
            const QVariant sreAlt = sud->data(row, ModelSud::ColSWJungbier);
            const double sreEnde = zahl(ModelSud::ColSchnellgaerprobeAktiv) != 0.0 ? zahl(ModelSud::ColSWSchnellgaerprobe) : zahl(ModelSud::ColSREErwartet);
            const double sollSre = BierCalc::gruenschlauchzeitpunkt(zahl(ModelSud::ColCO2), sw, sreEnde, zahl(ModelSud::ColTemperaturJungbier));
            setze(ModelSud::ColSWJungbier, std::round(sollSre * 10.0) / 10.0);
            if (zahl(ModelSud::ColZuckerAnteil) != 0.0)
                p << QStringLiteral("Art 6: Restextrakt = Sollwert, trotzdem Zucker %1").arg(zahl(ModelSud::ColZuckerAnteil));
            setze(ModelSud::ColSWJungbier, sreAlt);
        }

        // 3b) Speise reicht nicht (ext-s20): Rest-Zucker = Zucker gesamt - vorhandene Speise * CO2-Potenzial
        //     der Speise (mit dem tatsaechlichen Restextrakt) / 0,468
        {
            const QVariant speiseAlt = sud->data(row, ModelSud::ColSpeisemenge);
            setze(ModelSud::ColSchnellgaerprobeAktiv, sgpAlt);
            setze(ModelSud::ColSpunden, false);
            setze(ModelSud::ColAbfuellart, 3);
            const double noetig = zahl(ModelSud::ColSpeiseNoetig) / 1000.0; // L
            if (std::isfinite(noetig) && noetig > 0.0 && menge > 0.0)
            {
                setze(ModelSud::ColSpeisemenge, noetig / 2.0);
                const double sre = sud->sreEnde(row);
                const double zGes = BierCalc::zucker(zahl(ModelSud::ColCO2), sw, sre, zahl(ModelSud::ColSWJungbier), zahl(ModelSud::ColTemperaturKarbonisierung)) * menge;
                const double soll = zGes - (noetig / 2.0) * BierCalc::co2Vergaerung(sw, BierCalc::toTRE(sw, sre)) / BierCalc::co2Zucker();
                if (!gleich(zahl(ModelSud::ColZuckerAnteil), soll))
                    p << QStringLiteral("Art 3 halbe Speise: Zucker %1 statt %2").arg(zahl(ModelSud::ColZuckerAnteil)).arg(soll);
                if (!gleich(zahl(ModelSud::ColZuckerAnteil), zGes / 2.0))
                    p << QStringLiteral("Art 3 halbe Speise: Zucker %1 nicht die Haelfte von %2").arg(zahl(ModelSud::ColZuckerAnteil)).arg(zGes);
                setze(ModelSud::ColSpeisemenge, speiseAlt);
            }
        }

        // 7) Rueckweg exakt
        setze(ModelSud::ColSchnellgaerprobeAktiv, sgpAlt);
        setze(ModelSud::ColSpunden, spundenAlt);
        setze(ModelSud::ColZuckerProLiter, zplAlt);
        setze(ModelSud::ColAbfuellart, artAlt);
        {
            const QStringList d = snapshotDiff(s0, sudSnapshot(bh, row));
            if (!d.isEmpty())
                p << QStringLiteral("Rueckweg: ") + d.join(QStringLiteral("; "));
        }

        out << (p.isEmpty() ? "OK    " : "FEHLER") << " " << name << ": abgeleitet " << erwartet
            << ", Vorschlag " << QString::number(vorschlag, 'f', 2) << " g/L, Alkohol bisher "
            << QString::number(s0.value(QStringLiteral("Sud.erg_Alkohol")).toDouble(), 'f', 2) << " %, Spunden/Schnellgaerprobe "
            << QString::number(alcSpunden, 'f', 2) << " %\n";
        if (!p.isEmpty())
        {
            ++fehler;
            out << "      " << p.join(QStringLiteral("\n      ")) << "\n";
        }
    }
    out << (fehler == 0 ? "Rundlauftest Abfuellart: alle OK\n" : QStringLiteral("Rundlauftest Abfuellart: %1 Fehler\n").arg(fehler));
    return fehler;
}

static int rundlaufKalibrierung(Brauhelfer& bh, QTextStream& out)
{
    int fehler = 0;
    // Median-Grundfunktion
    if (Kalibrierung::median({3.0, 1.0, 2.0}) != 2.0 || Kalibrierung::median({4.0, 1.0, 3.0, 2.0}) != 2.5 || Kalibrierung::median({}) != 0.0)
    {
        out << "FEHLER Median-Funktion\n";
        ++fehler;
    }
    // Heizleistung <-> Aufheizdauer (ext-s14b) exakt umkehrbar
    {
        const double kW = BierCalc::heizleistung(25.0, 30.0, 42.0);
        if (!gleich(BierCalc::aufheizdauerLeistung(25.0, 30.0, kW), 42.0) || !gleich(kW, 25.0 * BierCalc::cWasser * 30.0 / (42.0 * 60.0)))
        {
            out << "FEHLER Heizleistung/Aufheizdauer\n";
            ++fehler;
        }
    }
    ModelAusruestung* anlagen = bh.modelAusruestung();
    QList<QPair<QString, Kalibrierung::Parameter>> ziele;
    for (int a = 0; a < anlagen->rowCount(); ++a)
        for (Kalibrierung::Parameter par : {Kalibrierung::Ausbeute, Kalibrierung::Verdampfung, Kalibrierung::Treberaufnahme, Kalibrierung::Heizleistung})
            ziele.append({anlagen->data(a, ModelAusruestung::ColName).toString(), par});
    for (int h = 0; h < bh.modelHefe()->rowCount(); ++h)
        ziele.append({bh.modelHefe()->data(h, ModelHefe::ColName).toString(), Kalibrierung::HefeVergaerungsgrad});
    for (const auto& ziel : ziele)
    {
        const QString anlage = ziel.first;
        const Kalibrierung::Parameter par = ziel.second;
        {
            for (Kalibrierung::Methode m : {Kalibrierung::Median, Kalibrierung::Mittelwert})
            {
                for (bool nurGemessen : {false, true})
                {
                    for (int n : {1, 3, 999})
                    {
                        Kalibrierung::Ergebnis e = Kalibrierung::berechne(&bh, anlage, par, m, n, nurGemessen);
                        QStringList p;
                        QVector<double> verwendet;
                        int altbestand = 0;
                        for (const Kalibrierung::Eintrag& x : e.eintraege)
                        {
                            if (x.status == Kalibrierung::Verwendet)
                            {
                                verwendet.append(x.wert);
                                if (!x.gemessen)
                                    ++altbestand;
                                if (nurGemessen && !x.gemessen)
                                    p << QStringLiteral("ungemessener Sud verwendet");
                            }
                        }
                        if (verwendet.size() != e.anzahl) p << QStringLiteral("Anzahl %1 statt %2").arg(e.anzahl).arg(verwendet.size());
                        if (e.anzahl + e.ausreisser > n) p << QStringLiteral("mehr als N Sude");
                        if (altbestand != e.altbestand) p << QStringLiteral("Altbestand falsch");
                        double summe = 0.0;
                        for (double w : verwendet) summe += w;
                        const double mittel = verwendet.isEmpty() ? 0.0 : summe / verwendet.size();
                        const double med = Kalibrierung::median(verwendet);
                        if (!gleich(e.mittelwert, mittel)) p << QStringLiteral("Mittelwert %1 statt %2").arg(e.mittelwert).arg(mittel);
                        if (!gleich(e.median, med)) p << QStringLiteral("Median %1 statt %2").arg(e.median).arg(med);
                        if (!gleich(e.wert, m == Kalibrierung::Mittelwert ? mittel : med)) p << QStringLiteral("Ergebnis passt nicht zur Methode");
                        double pmin, pmax;
                        Kalibrierung::plausibel(par, pmin, pmax);
                        for (double w : verwendet)
                            if (w < pmin || w > pmax) p << QStringLiteral("Wert %1 ausserhalb Plausibilitaet").arg(w);
                        if (!p.isEmpty())
                        {
                            out << "FEHLER " << anlage << " " << Kalibrierung::name(par) << " Methode " << m << " nurGemessen " << nurGemessen << " N " << n << ": " << p.join(QStringLiteral("; ")) << "\n";
                            ++fehler;
                        }
                    }
                }
            }
            Kalibrierung::Ergebnis e = Kalibrierung::berechne(&bh, anlage, par, Kalibrierung::Median, 999, false);
            if (par == Kalibrierung::HefeVergaerungsgrad && e.eintraege.isEmpty())
                continue;
            out << anlage << " " << Kalibrierung::name(par) << ": " << e.wert << " " << Kalibrierung::einheit(par)
                << " (" << e.anzahl << " Sude, " << e.ausreisser << " Ausreisser, " << e.altbestand << " Altbestand)\n";
        }
    }

    // Historie: Eintrag, Umbenennen der Anlage folgt, Entfernen der Anlage entfernt Eintraege
    if (anlagen->rowCount() > 0)
    {
        ModelAusruestungHistorie* hist = bh.modelAusruestungHistorie();
        const QVariant nameAlt = anlagen->data(0, ModelAusruestung::ColName);
        const int r = hist->eintragen(nameAlt.toString(), Kalibrierung::Ausbeute, 60.0, 65.0, 4, Kalibrierung::Median);
        if (r < 0) { out << "FEHLER Historie: Eintrag nicht angelegt\n"; ++fehler; }
        anlagen->setData(0, ModelAusruestung::ColName, QStringLiteral("Kalibriertest"));
        const QString nameNeu = anlagen->data(0, ModelAusruestung::ColName).toString();
        if (r >= 0 && hist->data(r, ModelAusruestungHistorie::ColAnlage).toString() != nameNeu) { out << "FEHLER Historie folgt Umbenennen nicht\n"; ++fehler; }
        anlagen->setData(0, ModelAusruestung::ColName, nameAlt);
        if (r >= 0 && hist->data(r, ModelAusruestungHistorie::ColAnlage) != nameAlt) { out << "FEHLER Historie: Rueckbenennen\n"; ++fehler; }
        if (r >= 0 && !gleich(hist->data(r, ModelAusruestungHistorie::ColWertNeu).toDouble(), 65.0)) { out << "FEHLER Historie: Wert\n"; ++fehler; }
        // Hefe-Eintrag gleichen Namens folgt dem Umbenennen der Anlage nicht
        const int rh = hist->eintragen(nameAlt.toString(), Kalibrierung::HefeVergaerungsgrad, 70.0, 75.0, 2, Kalibrierung::Median);
        anlagen->setData(0, ModelAusruestung::ColName, QStringLiteral("Kalibriertest2"));
        if (rh >= 0 && hist->data(rh, ModelAusruestungHistorie::ColAnlage) != nameAlt) { out << "FEHLER Historie: Hefe-Eintrag mit Anlage umbenannt\n"; ++fehler; }
        anlagen->setData(0, ModelAusruestung::ColName, nameAlt);
    }
    out << (fehler == 0 ? "Kalibrierung: alle OK\n" : "Kalibrierung: FEHLER\n");
    return fehler;
}

// ---- Braumodus (ext-s16) ----
static const QDateTime braustart(QDate(2026, 1, 10), QTime(8, 0));

static void entferneMesswerte(Brauhelfer& bh, const QVariant& sudId)
{
    ModelMesswerte* mw = bh.modelMesswerte();
    for (int r = mw->rowCount() - 1; r >= 0; --r)
        if (mw->data(r, ModelMesswerte::ColSudID) == sudId && !mw->data(r, ModelMesswerte::ColDeleted).toBool())
            mw->removeRow(r);
}

// Schrittliste, Zeitplan und Nebenaufgaben je Sud ausgeben (Start 08:00, Standardeinstellungen)
static int braumodusDump(Brauhelfer& bh, QTextStream& out)
{
    ModelSud* sud = bh.modelSud();
    const Brauablauf::Einstellungen e;
    for (int row = 0; row < sud->rowCount(); ++row)
    {
        const QVariant sudId = sud->data(row, ModelSud::ColID);
        const QList<Brauablauf::Schritt> schritte = Brauablauf::erzeugen(&bh, row, e);
        const QVector<QDateTime> plan = Brauablauf::zeitplan(schritte, &bh, sudId, 0, braustart, braustart);
        const QList<Brauablauf::Nebenaufgabe> neben = Brauablauf::nebenaufgaben(schritte, plan, &bh, row, e);
        out << "== Sud " << sudId.toInt() << " '" << sud->data(row, ModelSud::ColSudname).toString() << "' ("
            << schritte.size() << " Schritte)\n";
        for (int i = 0; i < schritte.size(); ++i)
        {
            const Brauablauf::Schritt& s = schritte[i];
            QStringList soll;
            for (const Brauablauf::Soll& x : s.soll)
                soll << x.text + QStringLiteral(" ") + x.wert;
            QStringList ein;
            for (const Brauablauf::Eingabe& x : s.eingaben)
                ein << QStringLiteral("%1/%2").arg(x.schritt).arg(x.groesse);
            out << QStringLiteral("  %1 %2 %3 %4 %5'%6 [%7] {%8} -> %9\n")
                       .arg(plan[i].toString(QStringLiteral("HH:mm")),
                            Brauablauf::phaseText(s.phase).leftJustified(10),
                            Brauablauf::artText(s.art).left(1),
                            s.titel.leftJustified(34),
                            QString::number(s.planDauer(), 'f', 0),
                            s.fenster ? QStringLiteral(" F") : QString(),
                            soll.join(QStringLiteral("; ")),
                            ein.join(QStringLiteral(" ")),
                            s.knopf);
            for (const Brauablauf::Nebenaufgabe& n : neben)
                if (n.fenster == i)
                    out << QStringLiteral("        + N%1 %2 (%3 min%4%5)\n")
                               .arg(n.k).arg(n.text).arg(n.dauer, 0, 'f', 0)
                               .arg(n.zeitgebunden ? QStringLiteral(", ab ") + n.faellig.toString(QStringLiteral("HH:mm")) : QString(),
                                    n.knapp ? QStringLiteral(", knapp") : QString());
        }
        if (!schritte.isEmpty())
            out << "  Ende " << plan.last().addSecs(qRound64(schritte.last().planDauer() * 60)).toString(QStringLiteral("HH:mm")) << "\n";
        for (const Brauablauf::Ereignis& ev : Brauablauf::ereignisse(schritte, plan, neben, &bh, row))
            out << QStringLiteral("  ! %1 %2 (ab Schritt %3, Code %4)\n")
                       .arg(ev.faellig.toString(QStringLiteral("HH:mm")), ev.text).arg(ev.bezug).arg(ev.schritt);
    }
    return 0;
}

// ext-s18a: Geraete-Stueckliste, Anlagen-Felder, eingesetzte Geraete je Sud (Kopieren/Teilen/Loeschen)
static int zeilenSud(SqlTableModel* m, int colSudId, int colDeleted, const QVariant& sudId)
{
    int n = 0;
    for (int r = 0; r < m->rowCount(); ++r)
        if (m->data(r, colSudId).toInt() == sudId.toInt() && !m->data(r, colDeleted).toBool())
            ++n;
    return n;
}

static int rundlaufGeraete(Brauhelfer& bh, QTextStream& out, bool migriert)
{
    int fehler = 0;
    auto pruefe = [&](bool ok, const QString& text) {
        if (!ok) { out << "FEHLER " << text << "\n"; ++fehler; }
    };
    ModelAusruestung* anlagen = bh.modelAusruestung();
    ModelGeraete* geraete = bh.modelGeraete();
    ModelSudGeraete* sudGeraete = bh.modelSudGeraete();
    pruefe(geraete->columnCount() == ModelGeraete::NumCols, QStringLiteral("Spaltenzahl Geraete"));
    pruefe(sudGeraete->columnCount() == ModelSudGeraete::NumCols, QStringLiteral("Spaltenzahl SudGeraete"));

    // bestehende Anlagen: Standardwerte = bisheriges Verhalten (nur direkt nach der Migration aussagekraeftig)
    for (int a = 0; migriert && a < anlagen->rowCount(); ++a)
    {
        const QString n = anlagen->data(a, ModelAusruestung::ColName).toString();
        pruefe(anlagen->data(a, ModelAusruestung::ColVerfahren).toInt() == 0, n + QStringLiteral(": Verfahren != 0"));
        pruefe(anlagen->data(a, ModelAusruestung::ColKuehlart).toInt() == 0, n + QStringLiteral(": Kuehlart != 0"));
        pruefe(gleich(anlagen->data(a, ModelAusruestung::ColFuellgradGaerung).toDouble(), 80.0), n + QStringLiteral(": Fuellgrad Gaerung != 80"));
        pruefe(gleich(anlagen->data(a, ModelAusruestung::ColFuellgradUmfuellen).toDouble(), 90.0), n + QStringLiteral(": Fuellgrad Umfuellen != 90"));
    }
    for (int r = 0; migriert && r < geraete->rowCount(); ++r)
    {
        pruefe(geraete->data(r, ModelGeraete::ColArt).toInt() == 0, QStringLiteral("bestehendes Geraet: Art != 0"));
        pruefe(geraete->data(r, ModelGeraete::ColAnzahl).toInt() == 1, QStringLiteral("bestehendes Geraet: Anzahl != 1"));
    }

    // neue Anlage mit Standardwerten und Geraeten
    const int a = anlagen->append({{ModelAusruestung::ColName, QStringLiteral("Testanlage S18a")}});
    pruefe(a >= 0, QStringLiteral("Anlage anlegen"));
    if (a < 0)
        return fehler;
    const QVariant anlageId = anlagen->data(a, ModelAusruestung::ColID);
    pruefe(anlagen->data(a, ModelAusruestung::ColVerfahren).toInt() == 0 && gleich(anlagen->data(a, ModelAusruestung::ColFuellgradGaerung).toDouble(), 80.0),
           QStringLiteral("neue Anlage: Standardwerte"));
    anlagen->setData(a, ModelAusruestung::ColVerfahren, static_cast<int>(ModelAusruestung::Verfahren::EinTopfLaeutereinsatz));
    anlagen->setData(a, ModelAusruestung::ColKuehlart, static_cast<int>(ModelAusruestung::Kuehlart::OhneKuehler));
    anlagen->setData(a, ModelAusruestung::ColKurzbeschreibung, QStringLiteral("Topf mit Läuterhexe"));
    pruefe(anlagen->data(a, ModelAusruestung::ColVerfahren).toInt() == 1 && anlagen->data(a, ModelAusruestung::ColKuehlart).toInt() == 3,
           QStringLiteral("Verfahren/Kuehlart setzen"));

    const int gTopf = geraete->append({{ModelGeraete::ColAusruestungAnlagenID, anlageId}, {ModelGeraete::ColBezeichnung, QStringLiteral("Topf 70 L")},
                                       {ModelGeraete::ColArt, static_cast<int>(ModelGeraete::Art::Topf)},
                                       {ModelGeraete::ColDurchmesserOben, 46.0}, {ModelGeraete::ColHoehe, 46.0},
                                       {ModelGeraete::ColMaterial, static_cast<int>(ModelGeraete::Material::Edelstahl)}});
    const int gEimer = geraete->append({{ModelGeraete::ColAusruestungAnlagenID, anlageId}, {ModelGeraete::ColBezeichnung, QStringLiteral("Gäreimer 30 L")},
                                        {ModelGeraete::ColArt, static_cast<int>(ModelGeraete::Art::Behaelter)}, {ModelGeraete::ColAnzahl, 4},
                                        {ModelGeraete::ColVolumen, 30.0}, {ModelGeraete::ColDurchmesserOben, 36.0}, {ModelGeraete::ColDurchmesserUnten, 30.0},
                                        {ModelGeraete::ColHoehe, 34.0}, {ModelGeraete::ColMaterial, static_cast<int>(ModelGeraete::Material::PP)}});
    const int gBrenner = geraete->append({{ModelGeraete::ColAusruestungAnlagenID, anlageId}, {ModelGeraete::ColBezeichnung, QStringLiteral("Gasbrenner")},
                                          {ModelGeraete::ColArt, static_cast<int>(ModelGeraete::Art::HeizungGas)}, {ModelGeraete::ColLeistung, 7.0}});
    pruefe(gTopf >= 0 && gEimer >= 0 && gBrenner >= 0, QStringLiteral("Geraete anlegen"));
    if (gTopf < 0 || gEimer < 0 || gBrenner < 0)
        return fehler;
    // Standard-Einsatz aus der Art, IDs vergeben
    pruefe(geraete->data(gTopf, ModelGeraete::ColEinsatz).toInt() == ModelGeraete::einsatzStandard(static_cast<int>(ModelGeraete::Art::Topf)),
           QStringLiteral("Einsatz Topf = Standard"));
    pruefe(geraete->data(gEimer, ModelGeraete::ColEinsatz).toInt() == (ModelGeraete::EinsatzZwischenbehaelter | ModelGeraete::EinsatzGaerung),
           QStringLiteral("Einsatz Eimer = Zwischenbehaelter + Gaerung"));
    pruefe(geraete->data(gBrenner, ModelGeraete::ColID).toInt() > 0 && geraete->data(gBrenner, ModelGeraete::ColID) != geraete->data(gEimer, ModelGeraete::ColID),
           QStringLiteral("Geraete-IDs eindeutig"));
    // Volumen aus Massen: Zylinder pi r^2 h, Kegelstumpf pi h/3 (R^2+Rr+r^2)
    const double vTopf = M_PI * 23.0 * 23.0 * 46.0 / 1000.0;
    const double vEimer = M_PI * 34.0 / 3.0 * (18.0 * 18.0 + 18.0 * 15.0 + 15.0 * 15.0) / 1000.0;
    pruefe(gleich(geraete->data(gTopf, ModelGeraete::ColVolumenMasse).toDouble(), vTopf), QStringLiteral("Volumen Topf aus Massen"));
    pruefe(gleich(geraete->data(gEimer, ModelGeraete::ColVolumenMasse).toDouble(), vEimer), QStringLiteral("Volumen Eimer (Kegelstumpf)"));
    pruefe(!geraete->data(gBrenner, ModelGeraete::ColVolumenMasse).isValid(), QStringLiteral("Brenner ohne Volumen"));
    pruefe(gleich(ModelGeraete::maxTemperaturStandard(static_cast<int>(ModelGeraete::Material::PP)).toDouble(), 100.0)
           && gleich(ModelGeraete::maxTemperaturStandard(static_cast<int>(ModelGeraete::Material::HDPE)).toDouble(), 80.0)
           && !ModelGeraete::maxTemperaturStandard(static_cast<int>(ModelGeraete::Material::Edelstahl)).isValid(),
           QStringLiteral("Hitzefestigkeit je Material"));
    const QString infoEimer = geraete->data(gEimer, ModelGeraete::ColInfo).toString();
    const QString infoBrenner = geraete->data(gBrenner, ModelGeraete::ColInfo).toString();
    out << "Info Topf:    " << geraete->data(gTopf, ModelGeraete::ColInfo).toString() << "\n";
    out << "Info Eimer:   " << infoEimer << "\n";
    out << "Info Brenner: " << infoBrenner << "\n";
    pruefe(infoEimer.contains(QStringLiteral("30")) && infoEimer.contains(ModelGeraete::materialText(static_cast<int>(ModelGeraete::Material::PP))),
           QStringLiteral("Info Eimer"));
    pruefe(infoBrenner.contains(QStringLiteral("7")), QStringLiteral("Info Brenner"));
    const QString html = geraete->stuecklisteHtml(anlageId);
    pruefe(html.contains(QStringLiteral("Topf 70 L")) && html.contains(QStringLiteral("Gasbrenner")) && html.contains(QStringLiteral(">4<")),
           QStringLiteral("Stueckliste"));

    // eingesetzte Geraete je Sud: Kopieren ohne, Teilen mit, Loeschen entfernt
    ModelSud* sud = bh.modelSud();
    if (sud->rowCount() > 0)
    {
        const int sudId = sud->data(0, ModelSud::ColID).toInt();
        const int vorher = zeilenSud(sudGeraete, ModelSudGeraete::ColSudID, ModelSudGeraete::ColDeleted, sudId);
        sudGeraete->append({{ModelSudGeraete::ColSudID, sudId}, {ModelSudGeraete::ColGeraetID, geraete->data(gTopf, ModelGeraete::ColID)},
                            {ModelSudGeraete::ColEinsatz, ModelGeraete::EinsatzMaischen | ModelGeraete::EinsatzKochen}});
        sudGeraete->append({{ModelSudGeraete::ColSudID, sudId}, {ModelSudGeraete::ColGeraetID, geraete->data(gEimer, ModelGeraete::ColID)},
                            {ModelSudGeraete::ColEinsatz, ModelGeraete::EinsatzGaerung}, {ModelSudGeraete::ColAnzahl, 2}});
        pruefe(zeilenSud(sudGeraete, ModelSudGeraete::ColSudID, ModelSudGeraete::ColDeleted, sudId) == vorher + 2, QStringLiteral("SudGeraete anlegen"));
        const int rKopie = bh.sudKopieren(sudId, QStringLiteral("Kopie S18a"), false);
        const int rTeil = bh.sudKopieren(sudId, QStringLiteral("Teil S18a"), true);
        pruefe(rKopie >= 0 && rTeil >= 0, QStringLiteral("Sud kopieren/teilen"));
        if (rKopie >= 0 && rTeil >= 0)
        {
            const QVariant idKopie = sud->data(rKopie, ModelSud::ColID);
            const QVariant idTeil = sud->data(rTeil, ModelSud::ColID);
            pruefe(zeilenSud(sudGeraete, ModelSudGeraete::ColSudID, ModelSudGeraete::ColDeleted, idKopie) == 0, QStringLiteral("Kopie ohne SudGeraete"));
            pruefe(zeilenSud(sudGeraete, ModelSudGeraete::ColSudID, ModelSudGeraete::ColDeleted, idTeil) == vorher + 2, QStringLiteral("Teilen uebernimmt SudGeraete"));
            sud->removeRows(sud->getRowWithValue(ModelSud::ColID, idTeil));
            pruefe(zeilenSud(sudGeraete, ModelSudGeraete::ColSudID, ModelSudGeraete::ColDeleted, idTeil) == 0, QStringLiteral("Sud loeschen entfernt SudGeraete"));
            sud->removeRows(sud->getRowWithValue(ModelSud::ColID, idKopie));
        }
    }

    // Anlage loeschen entfernt ihre Geraete
    anlagen->removeRows(a);
    int rest = 0;
    for (int r = 0; r < geraete->rowCount(); ++r)
        if (geraete->data(r, ModelGeraete::ColAusruestungAnlagenID).toInt() == anlageId.toInt() && !geraete->data(r, ModelGeraete::ColDeleted).toBool())
            ++rest;
    pruefe(rest == 0, QStringLiteral("Anlage loeschen entfernt Geraete"));

    out << (fehler == 0 ? "Rundlauf Geraete OK\n" : "Rundlauf Geraete mit Fehlern\n");
    return fehler;
}

// Startseite/Brauvorbereitung und Plausibilitaet (ext-s18b): Behaelterzahl, Zuordnung speichern/laden,
// Warnungen, Checkliste, Wertebereiche. Alles im Speicher, am Ende verworfen.
// ---- Rundlauftest Waermemodelle und DMS (ext-s18c) ----
// ext-s19a: Etikettenbogen (Raster, Startposition, Seitenzahl, JSON)
static int rundlaufEtiketten(Brauhelfer& bh, QTextStream& out)
{
    int fehler = 0;
    auto pruefe = [&](bool ok, const QString& text) {
        if (!ok) { out << "FEHLER " << text << "\n"; ++fehler; }
    };
    auto nahe = [](double a, double b) { return std::fabs(a - b) < 1e-9; };
    const QList<Etikettenbogen> liste = Etikettenbogen::mitgeliefert();
    pruefe(!liste.isEmpty(), QStringLiteral("mitgelieferte Boegen"));
    for (const Etikettenbogen& b : liste)
    {
        pruefe(b.gueltig() && b.randRechts() > -0.05 && b.randUnten() > -0.05, QStringLiteral("Bogen passt aufs Papier: ") + b.name);
        out << b.name << ": " << b.beschreibung() << ", Rand rechts " << b.randRechts() << ", unten " << b.randUnten() << "\n";
    }
    const Etikettenbogen b = liste.first();   // A4 70 x 36, 3 x 8
    pruefe(b.proBogen() == 24, QStringLiteral("70x36: 24 je Bogen"));
    pruefe(nahe(b.randOben, 4.5) && nahe(b.randLinks, 0.0) && nahe(b.randUnten(), 4.5) && nahe(b.randRechts(), 0.0), QStringLiteral("70x36: Raender"));
    pruefe(nahe(b.position(0).x(), 0.0) && nahe(b.position(0).y(), 4.5), QStringLiteral("Position Zelle 1"));
    pruefe(nahe(b.position(4).x(), 70.0) && nahe(b.position(4).y(), 40.5), QStringLiteral("Position Zeile 2, Spalte 2"));
    pruefe(nahe(b.position(23).x(), 140.0) && nahe(b.position(23).y(), 256.5), QStringLiteral("Position letzte Zelle"));
    pruefe(b.index(2, 2) == 4 && b.zeile(4) == 2 && b.spalte(4) == 2 && b.index(8, 3) == 23, QStringLiteral("Zeile/Spalte <-> Index"));
    pruefe(b.seiten(20, 0) == 1 && b.seiten(24, 0) == 1 && b.seiten(25, 0) == 2 && b.seiten(20, 22) == 2 && b.seiten(2, 22) == 1 && b.seiten(0, 0) == 0,
           QStringLiteral("Seitenzahl ab Startposition"));
    pruefe(!b.warnungen().isEmpty(), QStringLiteral("Hinweis Rand 0 mm"));
    Etikettenbogen zuGross = b;
    zuGross.spalten = 4;
    pruefe(zuGross.warnungen().size() == 1 && zuGross.randRechts() < 0.0, QStringLiteral("Raster zu breit"));
    Etikettenbogen eigen = b;
    eigen.name = QStringLiteral("Test 70 x 36 mit Abstand");
    eigen.abstandHor = 2.5;
    eigen.randLinks = 2.5;
    eigen.eigen = true;
    const QList<Etikettenbogen> zurueck = Etikettenbogen::ausJson(Etikettenbogen::zuJson({eigen}));
    pruefe(zurueck.size() == 1 && zurueck[0].name == eigen.name && nahe(zurueck[0].abstandHor, 2.5) && zurueck[0].spalten == 3 && zurueck[0].eigen,
           QStringLiteral("JSON hin und zurueck"));
    pruefe(nahe(eigen.position(2).x(), 2.5 + 2 * 72.5), QStringLiteral("Position mit Abstand"));

    // ext-s19b: Etikettvorlage (Katalog, Entwurf, Pruefung) mit kuenstlichem Kontext
    QVariantMap ctx;
    ctx[QStringLiteral("Rezept")] = QVariantMap({{"Name", "Hefeweizen"}, {"Kategorie", "Weizen"}, {"Nummer", 4}, {"Reifezeit", "4"}});
    ctx[QStringLiteral("Sud")] = QVariantMap({{"Alkohol", "5,2"}, {"SW", "12,5"}, {"Bittere", "14"}, {"Farbe", "12"}, {"FarbeRgb", "#e0a040"},
                                              {"CO2", "6,5"}, {"Menge", "20,0"}, {"Braudatum", "01.11.26"}, {"Abfuelldatum", "15.11.26"}});
    ctx[QStringLiteral("Fertig")] = QVariantMap({{"ReifAb", "13.12.26"}, {"Abfuellart", "Speise"}});
    ctx[QStringLiteral("Tags")] = QVariantMap({{"Liste", QVariantMap({{"Brauer", "Christian"}})}, {"ListeGlobal", QVariantMap()}});
    // ext-s19c: Etikett-Platzhalter (Flaschen, MHD, Zutaten, Allergene, Sterne)
    Etikettvorlage::Daten daten;
    daten.malze = {{QStringLiteral("Pilsner Malz"), 40.0}, {QStringLiteral("Weizenmalz hell"), 55.0}, {QStringLiteral("Haferflocken"), 3.0},
                   {QStringLiteral("Buchweizenmalz"), 1.0}, {QStringLiteral("Carawheat"), 1.0}};
    daten.zusaetze = {{QStringLiteral("Koriander"), static_cast<int>(Brauhelfer::ZusatzTyp::Gewuerz)},
                      {QStringLiteral("Calciumchlorid"), static_cast<int>(Brauhelfer::ZusatzTyp::Wasseraufbereiung)},
                      {QStringLiteral("Irish Moss"), static_cast<int>(Brauhelfer::ZusatzTyp::Klaermittel)},
                      {QStringLiteral("Laktose"), static_cast<int>(Brauhelfer::ZusatzTyp::Zucker)},
                      {QStringLiteral("Cascade"), static_cast<int>(Brauhelfer::ZusatzTyp::Hopfen)}};
    daten.zucker = true;
    daten.mengeL = 19.8;
    daten.flascheL = 0.33;
    daten.abfuelldatum = QDate(2026, 11, 30);
    daten.mhdMonate = 6;
    daten.bewertung = 4;
    const QVariantMap etikett = Etikettvorlage::kontext(daten);
    out << "  Zutaten: " << etikett.value("Zutaten").toString() << "\n";
    pruefe(etikett.value("Zutaten").toString()
               == QStringLiteral("Wasser, WEIZENMALZ, GERSTENMALZ, HAFERFLOCKEN, Buchweizenmalz, Koriander, LAKTOSE, Zucker, Hopfen, Hefe"),
           QStringLiteral("Zutatenliste"));
    pruefe(etikett.value("Allergene").toString() == QStringLiteral("Weizen, Gerste, Hafer, Milch"), QStringLiteral("Allergene"));
    pruefe(etikett.value("Flaschen").toString() == QStringLiteral("60") && !etikett.value("Flaschengroesse").toString().isEmpty(), QStringLiteral("Flaschen"));
    pruefe(etikett.value("MHDMonat").toString() == QStringLiteral("05.2027") && !etikett.value("MHD").toString().isEmpty(), QStringLiteral("MHD"));
    pruefe(etikett.value("Sterne").toString() == QString(4, QChar(0x2605)) + QChar(0x2606), QStringLiteral("Sterne"));
    Etikettvorlage::Daten leer;
    pruefe(Etikettvorlage::kontext(leer).isEmpty(), QStringLiteral("ohne Daten keine Etikett-Werte"));
    // ext-s20: Flaschen je Groesse (Spalte Sud.Flaschen)
    const QList<ModelSud::Flasche> fl = ModelSud::flaschenLesen(QStringLiteral("0.5:20; 0.33:12;x;0:3;1,0:2"));
    pruefe(fl.size() == 2 && ModelSud::flaschenText(fl) == QStringLiteral("0.5:20;0.33:12") && ModelSud::flaschenAnzahl(fl) == 32
               && nahe(ModelSud::flaschenLiter(fl), 13.96), QStringLiteral("Flaschen lesen/schreiben"));
    daten.flaschen = {{0.5, 20}, {0.33, 12}};
    daten.flascheL = 0.33;
    const QVariantMap etikett2 = Etikettvorlage::kontext(daten);
    out << "  Flaschen: " << etikett2.value("FlaschenListe").toString() << "\n";
    pruefe(etikett2.value("Flaschen").toString() == QStringLiteral("32") && !etikett2.value("FlaschenListe").toString().isEmpty()
               && etikett2.value("Flaschengroesse").toString().startsWith(QStringLiteral("0")), QStringLiteral("Flaschenliste im Etikett"));
    ctx[QStringLiteral("Etikett")] = etikett2;
    int mitZutaten = 0;
    for (int row = 0; row < bh.modelSud()->rowCount(); ++row)
        mitZutaten += Etikettvorlage::kontext(Etikettvorlage::datenAusSud(&bh, row)).contains(QStringLiteral("Zutaten")) ? 1 : 0;
    out << "  Sude mit Zutatenliste: " << mitZutaten << " von " << bh.modelSud()->rowCount() << "\n";
    QList<Etikettvorlage::Platzhalter> kat = Etikettvorlage::katalog();
    for (const Etikettvorlage::Platzhalter& p : std::as_const(kat))
        pruefe(p.pfad == QStringLiteral("n") || p.pfad == QStringLiteral("N") || Etikettvorlage::wert(ctx, p.pfad).isValid(),
               QStringLiteral("Katalogpfad im Kontext: ") + p.pfad);
    const QList<Etikettvorlage::Platzhalter> tags = Etikettvorlage::eigeneTags(ctx);
    pruefe(tags.size() == 1 && tags[0].pfad == QStringLiteral("Tags.Liste.Brauer") && Etikettvorlage::wert(ctx, tags[0].pfad).toString() == QStringLiteral("Christian"),
           QStringLiteral("eigene Tags"));
    pruefe(!Etikettvorlage::wert(ctx, QStringLiteral("Sud.Gibtsnicht")).isValid(), QStringLiteral("unbekannter Pfad"));
    kat.append(tags);
    const QString svg = Etikettvorlage::svgErzeugen(kat, 70.0, 36.0, 4.0);
    pruefe(svg.contains(QStringLiteral("viewBox=\"0 0 70.00 36.00\"")) && svg.contains(QStringLiteral("width=\"70.00mm\"")), QStringLiteral("Entwurf in mm"));
    pruefe(svg.contains(QStringLiteral("{{Sud.Alkohol}}")) && svg.contains(QStringLiteral("fill=\"{{Sud.FarbeRgb}}\"")) && svg.contains(QStringLiteral("{{n}}"))
               && svg.contains(QStringLiteral("{{Tags.Liste.Brauer}}")), QStringLiteral("Entwurf enthaelt Platzhalter"));
    pruefe(svg.count(QStringLiteral("sodipodi:guide")) == 4 && !svg.contains(QStringLiteral("flowRoot")), QStringLiteral("Entwurf: Fuehrungslinien, kein Fliesstext"));
    const QList<Etikettvorlage::Befund> ok = Etikettvorlage::pruefen(svg, ctx);
    pruefe(ok.isEmpty(), QStringLiteral("Entwurf ohne Befund"));
    for (const Etikettvorlage::Befund& b : ok)
        out << "  Befund Entwurf: " << b.text << "\n";
    auto anzahl = [](const QList<Etikettvorlage::Befund>& l, bool fehlerArt) {
        int n = 0;
        for (const Etikettvorlage::Befund& b : l)
            n += b.fehler == fehlerArt ? 1 : 0;
        return n;
    };
    const QString kaputt = QStringLiteral("<svg viewBox=\"0 0 70 36\" width=\"70mm\"><text><tspan>{{Sud.Alk</tspan><tspan>ohol}}</tspan></text>"
                                          "<text>{{Sud.Alkhol}}</text><flowRoot><flowPara>x</flowPara></flowRoot><flowRoot><flowRegion><rect/></flowRegion><flowPara/></flowRoot>"
                                          "<rect style=\"fill:{{Sud.FarbeRgb}}\" filter=\"url(#f)\"/>"
                                          "<text>{{#Sud.Abfuelldatum}}am {{Sud.Abfuelldatum}}{{/Sud.Abfuelldatum}} {{n}}/{{N}}</text></svg>");
    const QList<Etikettvorlage::Befund> bef = Etikettvorlage::pruefen(kaputt, ctx);
    for (const Etikettvorlage::Befund& b : bef)
        out << "  Befund " << (b.fehler ? "Fehler" : "Hinweis") << ": " << b.text << "\n";
    // Fehler: zerteilt (Anfang + Rest), Fliesstext; Hinweise: unbekannt, Filter, style
    pruefe(anzahl(bef, true) == 3 && anzahl(bef, false) == 3, QStringLiteral("Pruefung findet Fallstricke"));
    out << (fehler == 0 ? "Rundlauf Etiketten OK\n" : "Rundlauf Etiketten FEHLER\n");
    return fehler;
}

static int rundlaufWaerme(Brauhelfer& bh, QTextStream& out)
{
    int fehler = 0;
    auto pruefe = [&](bool ok, const QString& text) {
        if (!ok) { out << "FEHLER " << text << "\n"; ++fehler; }
    };
    auto nahe = [](double w, double soll, double tol) { return std::fabs(w - soll) <= tol; };
    const QLocale loc;
    auto z1 = [&](double v) { return loc.toString(v, 'f', 1); };

    // Abkuehlen: Modellrechnungen des Konzepts (Abschnitt 4.3)
    BierCalc::Gefaess eimer;   // 22,5 L im Kunststoffeimer Ø 34 cm
    eimer.volumen = 22.5; eimer.durchmesser = 34.0; eimer.emissionsgrad = 0.9;
    BierCalc::Gefaess eimerZu = eimer; eimerZu.deckel = true;
    const double tOffen = BierCalc::abkuehlen(76.0, 60.0, eimer, 20.0);
    const double tZu = BierCalc::abkuehlen(76.0, 60.0, eimerZu, 20.0);
    out << "Laeuterwuerze 22,5 L Kunststoff ab 76 °C nach 60 min: offen " << z1(tOffen) << " °C, Deckel " << z1(tZu) << " °C\n";
    pruefe(tOffen < tZu && nahe(tOffen, 60.0, 4.0) && nahe(tZu, 66.0, 4.0), QStringLiteral("Laeuterwuerze im Zwischenbehaelter"));
    const double t2 = BierCalc::abkuehlen(90.0, 120.0, eimerZu, 20.0);
    const double t8 = BierCalc::abkuehlen(90.0, 480.0, eimerZu, 20.0);
    const double t24 = BierCalc::abkuehlen(90.0, 1440.0, eimerZu, 20.0);
    out << "No-Chill 22,5 L ab 90 °C, Deckel: 2 h " << z1(t2) << ", 8 h " << z1(t8) << ", 24 h " << z1(t24) << " °C\n";
    pruefe(nahe(t2, 67.0, 5.0) && nahe(t8, 37.0, 5.0) && nahe(t24, 22.0, 3.0) && t2 > t8 && t8 > t24 && t24 >= 20.0,
           QStringLiteral("No-Chill-Abkuehlkurve"));
    BierCalc::Gefaess topf;    // 45 L, Ø 45 cm, Edelstahl
    topf.volumen = 45.0; topf.durchmesser = 45.0; topf.emissionsgrad = 0.3;
    const double w30 = BierCalc::abkuehlen(100.0, 30.0, topf, 20.0);
    const double w45 = BierCalc::abkuehlen(100.0, 45.0, topf, 20.0);
    BierCalc::Gefaess topfZu = topf; topfZu.deckel = true;
    const double w60z = BierCalc::abkuehlen(100.0, 60.0, topfZu, 20.0);
    out << "Topf 45 L offen: 30 min " << z1(w30) << ", 45 min " << z1(w45) << " °C; Deckel 60 min " << z1(w60z) << " °C\n";
    pruefe(nahe(w30, 85.0, 4.0) && nahe(w45, 80.0, 4.0) && nahe(w60z, 92.0, 4.0), QStringLiteral("Whirlpoolruhe im Topf"));
    // Gleichheit mit dem Whirlpool-Modell aus S11 (gleiche Rechnung)
    double tWp = 0.0;
    BierCalc::whirlpoolMinuten(45.0, 45.0, 20.0, false, 1.0, 0.0, 30.0, &tWp);
    pruefe(std::fabs(tWp - w30) < 0.05, QStringLiteral("abkuehlen = whirlpoolMinuten"));
    const double dauer = BierCalc::abkuehlDauer(100.0, w45, topf, 20.0);
    pruefe(nahe(dauer, 45.0, 0.2), QStringLiteral("abkuehlDauer Umkehrung"));
    pruefe(BierCalc::abkuehlDauer(30.0, 15.0, eimer, 20.0) < 0.0, QStringLiteral("abkuehlDauer unter Aussentemperatur"));
    {
        BierCalc::Gefaess g = eimerZu; g.volumen = 22.8;
        const double d0 = BierCalc::abkuehlDauer(95.0, 20.0, g, 0.0);
        const double d20 = BierCalc::abkuehlDauer(95.0, 21.0, g, 20.0);
        out << "No-Chill 22,8 L 95 -> 20 °C bei 0 °C: " << z1(d0) << " min; 95 -> 21 °C bei 20 °C: " << z1(d20) << " min\n";
        pruefe(d0 > 0.0 && d20 > d0, QStringLiteral("abkuehlDauer No-Chill"));
    }

    // Aufheizen mit Verlusten (4.2)
    BierCalc::Gefaess hg = topf; hg.volumen = 32.0;
    const double ohne = BierCalc::aufheizdauerLeistung(32.0, 40.0, 3.0);
    const double mit = BierCalc::aufheizdauer(20.0, 60.0, 3.0, hg, 20.0);
    out << "Hauptguss 32 L 20->60 °C mit 3 kW: ohne Verluste " << z1(ohne) << " min, mit Verlusten " << z1(mit) << " min\n";
    pruefe(mit > ohne * 0.98 && mit < ohne * 1.3, QStringLiteral("Aufheizen mit Verlusten"));
    BierCalc::Gefaess kochen = topf; kochen.volumen = 51.0; kochen.durchmesser = 46.0;
    const double zumKochen = BierCalc::aufheizdauer(75.0, 99.0, 3.0, kochen, 20.0);
    const double zumKochen2 = BierCalc::aufheizdauer(75.0, 99.0, 5.65, kochen, 20.0);
    out << "Pfannevoll 51 L 75->99 °C: 3 kW " << z1(zumKochen) << " min, 5,65 kW " << z1(zumKochen2) << " min\n";
    pruefe(zumKochen > zumKochen2 && zumKochen2 > 0.0, QStringLiteral("mehr Leistung = schneller"));
    pruefe(BierCalc::aufheizdauer(75.0, 99.0, 0.3, kochen, 20.0) < 0.0, QStringLiteral("zu wenig Leistung erreicht das Kochen nicht"));
    pruefe(BierCalc::aufheizdauer(20.0, 60.0, 3.0, hg, 20.0, 9.0 * BierCalc::cMalz) > mit, QStringLiteral("Malz verlaengert das Aufheizen"));
    const double pK = BierCalc::leistungKochen(4.0, kochen, 20.0);
    out << "Kochen halten 4 L/h: " << loc.toString(pK, 'f', 2) << " kW\n";
    pruefe(pK > 2.5 && pK < 4.0, QStringLiteral("Leistung Kochen"));
    pruefe(nahe(BierCalc::verdampfungBeiLeistung(pK, kochen, 20.0), 4.0, 1e-6), QStringLiteral("Verdampfung bei Leistung = Umkehrung"));
    pruefe(BierCalc::verdampfungBeiLeistung(0.1, kochen, 20.0) == 0.0, QStringLiteral("keine Verdampfung bei wenig Leistung"));

    // DMS (Konzept 8.2): 580 µg/L, Topf 48 L, Bottich 24 L
    BierCalc::DmsEingabe d;
    d.potential = 580.0;
    d.topf.volumen = 48.0; d.topf.durchmesser = 46.0; d.topf.emissionsgrad = 0.3;
    d.behaelter.volumen = 24.0; d.behaelter.durchmesser = 34.0; d.behaelter.emissionsgrad = 0.9; d.behaelter.deckel = true;
    struct Fall { double koch, wp; bool kuehler; double soll; };
    const Fall faelle[] = { {60, 0, false, 96}, {60, 0, true, 36}, {90, 0, false, 55}, {90, 0, true, 21},
                            {90, 15, false, 48}, {90, 30, false, 41}, {75, 15, false, 64} };
    for (const Fall& f : faelle)
    {
        BierCalc::DmsEingabe e = d;
        e.kochdauer = f.koch; e.whirlpool = f.wp; e.kuehler = f.kuehler;
        const BierCalc::DmsErgebnis r = BierCalc::dms(e);
        out << "DMS " << f.koch << " min Kochen, " << f.wp << " min Whirlpool, " << (f.kuehler ? "Kuehler" : "ohne Kuehler")
            << ": " << z1(r.wuerze) << " µg/L (Konzept " << f.soll << "), Bier " << z1(r.bierMin) << "-" << z1(r.bierMax) << "\n";
        pruefe(r.wuerze > f.soll * 0.8 && r.wuerze < f.soll * 1.2, QStringLiteral("DMS-Fall %1/%2").arg(f.koch).arg(f.wp));
    }
    BierCalc::DmsEingabe e60 = d; e60.kochdauer = 60; e60.kuehler = false;
    BierCalc::DmsEingabe e60offen = e60; e60offen.deckelAb = 80.0;
    BierCalc::DmsEingabe e60flau = e60; e60flau.sprudelnd = 0.0;
    pruefe(BierCalc::dms(e60offen).wuerze < BierCalc::dms(e60).wuerze, QStringLiteral("Bottich offen bis 80 °C senkt DMS"));
    pruefe(BierCalc::dms(e60flau).wuerze > BierCalc::dms(e60).wuerze, QStringLiteral("nicht sprudelnd erhoeht DMS"));
    pruefe(nahe(BierCalc::smmMalz(3.0), 4.0, 1e-9) && nahe(BierCalc::smmMalz(7.0), 1.5, 1e-9) && nahe(BierCalc::smmMalz(30.0), 0.5, 1e-9),
           QStringLiteral("SMM aus Malzfarbe"));
    pruefe(nahe(BierCalc::smmRate(90.0) / BierCalc::smmRate(100.0), 1.0 / 3.0, 0.03) &&
           nahe(BierCalc::smmRate(80.0) / BierCalc::smmRate(100.0), 0.1, 0.01), QStringLiteral("SMM-Rate Arrhenius"));

    // Je Sud: Potential, DMS-Schaetzung, effektive Leistung (keine Abstuerze, plausible Werte)
    ModelSud* ms = bh.modelSud();
    for (int row = 0; row < ms->rowCount(); ++row)
    {
        const int a = Brauvorbereitung::anlageZeile(&bh, row);
        const QList<Brauvorbereitung::Zuordnung> z = Brauvorbereitung::zuordnung(&bh, row, a);
        const double pot = Brauvorbereitung::dmsPotential(&bh, row);
        const BierCalc::DmsErgebnis r = Brauvorbereitung::dmsSchaetzung(z, &bh, row, a);
        pruefe(pot >= 0.0 && pot < 3000.0 && r.wuerze >= 0.0 && r.wuerze <= pot + 1e-9,
               QStringLiteral("DMS Sud %1").arg(ms->data(row, ModelSud::ColSudname).toString()));
        const double kW = Brauvorbereitung::leistungEffektiv(z, ModelGeraete::EinsatzKochen);
        out << ms->data(row, ModelSud::ColSudname).toString() << ": DMS-Potential " << z1(pot) << " µg/L, Wuerze " << z1(r.wuerze)
            << ", Ampel " << Brauvorbereitung::dmsAmpel(r) << ", Kochleistung " << loc.toString(kW, 'f', 2) << " kW\n";
        QList<int> halb;
        for (const Brauvorbereitung::Zuordnung& e : z)
            halb << e.anzahl / 2;
        pruefe(Brauvorbereitung::leistungEffektiv(z, ModelGeraete::EinsatzKochen, 1.0, &halb) <= kW + 1e-9, QStringLiteral("Schalter senken Leistung"));
    }
    // Heizquellen-Schalter (Protokoll SchrittHeizquelle + GeraetID)
    for (int row = 0; row < ms->rowCount(); ++row)
    {
        const int a = Brauvorbereitung::anlageZeile(&bh, row);
        const QList<Brauvorbereitung::Zuordnung> z = Brauvorbereitung::zuordnung(&bh, row, a);
        const QList<int> vorschlag = Brauvorbereitung::schalterVorschlag(z, ModelGeraete::EinsatzKochen);
        int quelle = -1;
        for (int i = 0; i < z.size(); ++i)
            if (vorschlag[i] > 1)
                quelle = i;
        if (quelle < 0)
            continue;
        const QVariant sudId = ms->data(row, ModelSud::ColID);
        const QDateTime t0(QDate(2026, 12, 6), QTime(10, 0));
        ModelMesswerte* mw = bh.modelMesswerte();
        const int code = Brauvorbereitung::schalterCode(z[quelle]);
        mw->anhaengen(sudId, code, 1, ModelMesswerte::MethodeUhr, t0, z[quelle].name);
        mw->anhaengen(sudId, code, 0, ModelMesswerte::MethodeUhr, t0.addSecs(600), z[quelle].name);
        const QList<int> vorher = Brauvorbereitung::schalterStand(z, &bh, sudId, t0.addSecs(-1), vorschlag);
        const QList<int> mitte = Brauvorbereitung::schalterStand(z, &bh, sudId, t0.addSecs(300), vorschlag);
        const QList<int> nachher = Brauvorbereitung::schalterStand(z, &bh, sudId, t0.addSecs(900), vorschlag);
        pruefe(vorher == vorschlag && mitte[quelle] == 1 && nachher[quelle] == 0, QStringLiteral("Schalterstand aus dem Protokoll"));
        const double kWAlle = Brauvorbereitung::leistungEffektiv(z, ModelGeraete::EinsatzKochen, 1.0, &vorschlag);
        const double kWMitte = Brauvorbereitung::leistungEffektiv(z, ModelGeraete::EinsatzKochen, 1.0, &mitte);
        pruefe(kWMitte < kWAlle, QStringLiteral("weniger Sieder = weniger Leistung"));
        out << "Schalter: " << Brauvorbereitung::schalterText(z, vorschlag) << " = " << loc.toString(kWAlle, 'f', 2) << " kW; "
            << Brauvorbereitung::schalterText(z, mitte) << " = " << loc.toString(kWMitte, 'f', 2) << " kW\n";
        out << Brauvorbereitung::kochenEmpfehlung(z, &bh, row, a) << "\n";
        break;
    }
    // Faktor K der Heizquellen (Kalibrierung): synthetisches Aufheizen mit 80 % der nominellen Leistung
    for (int row = 0; row < ms->rowCount(); ++row)
    {
        const int a = Brauvorbereitung::anlageZeile(&bh, row);
        if (a < 0)
            continue;
        const QList<Brauvorbereitung::Zuordnung> z = Brauvorbereitung::zuordnung(&bh, row, a);
        const double nominal = Brauvorbereitung::leistungEffektiv(z, ModelGeraete::EinsatzKochen);
        if (nominal <= 0.0)
            continue;
        const QVariant sudId = ms->data(row, ModelSud::ColID);
        ModelMesswerte* mw = bh.modelMesswerte();
        mw->entferne(sudId, ModelMesswerte::SchrittHauptguss, ModelMesswerte::GroesseDauerAufheizen);
        const double v = 50.0;
        const double tA = ms->data(row, ModelSud::ColAussentemperatur).toDouble();
        const double d = BierCalc::aufheizdauer(60.0, 99.5, 0.8 * nominal, Brauvorbereitung::topf(&bh, a, v, false), tA);
        mw->setze(sudId, ModelMesswerte::SchrittKochbeginn, ModelMesswerte::GroesseVolumen, v, ModelMesswerte::MethodeMessstab, QVariant());
        mw->setze(sudId, ModelMesswerte::SchrittKochbeginn, ModelMesswerte::GroesseTemperatur, 60.0, ModelMesswerte::MethodeThermometer, QVariant());
        mw->setze(sudId, ModelMesswerte::SchrittKochen, ModelMesswerte::GroesseDauerAufheizen, d, ModelMesswerte::MethodeUhr, QVariant());
        mw->setze(sudId, ModelMesswerte::SchrittKochen, ModelMesswerte::GroesseBeginnAufheizen,
                  ModelMesswerte::zeitWert(QDateTime(QDate(2026, 12, 1), QTime(12, 0))), ModelMesswerte::MethodeUhr, QVariant());
        bool geschaltet = true;
        const double k = Brauvorbereitung::heizfaktorSud(&bh, row, &geschaltet);
        pruefe(std::fabs(k - 0.8) < 0.01, QStringLiteral("Faktor K aus Aufheizdauer"));
        out << "Faktor K: Aufheizen 60->99,5 °C, " << loc.toString(v, 'f', 0) << " L in " << loc.toString(d, 'f', 1)
            << " min bei nominell " << loc.toString(nominal, 'f', 2) << " kW => K = " << loc.toString(k, 'f', 3)
            << (geschaltet ? " (Schalter protokolliert)" : " (Plan angenommen)") << "\n";
        pruefe(std::fabs(Kalibrierung::heizfaktor(&bh, QStringLiteral("gibt es nicht")) - 1.0) < 1e-12, QStringLiteral("Faktor K ohne Historie = 1"));
        break;
    }
    out << (fehler == 0 ? "Rundlauf Waerme OK\n" : "Rundlauf Waerme FEHLER\n");
    return fehler;
}

static int rundlaufVorbereitung(Brauhelfer& bh, QTextStream& out)
{
    int fehler = 0;
    auto pruefe = [&](bool ok, const QString& text) {
        if (!ok) { out << "FEHLER " << text << "\n"; ++fehler; }
    };

    // Plausibilitaet
    pruefe(!Plausibilitaet::pruefe(Plausibilitaet::aussentemperatur(), 55.0, QStringLiteral("A")).isEmpty(), QStringLiteral("Aussen 55 °C"));
    pruefe(!Plausibilitaet::pruefe(Plausibilitaet::aussentemperatur(), -31.0, QStringLiteral("A")).isEmpty(), QStringLiteral("Aussen -31 °C"));
    pruefe(Plausibilitaet::pruefe(Plausibilitaet::aussentemperatur(), 20.0, QStringLiteral("A")).isEmpty(), QStringLiteral("Aussen 20 °C"));
    pruefe(!Plausibilitaet::pruefe(Plausibilitaet::temperaturHeiss(), 101.0, QStringLiteral("T")).isEmpty(), QStringLiteral("Kessel 101 °C"));
    pruefe(!Plausibilitaet::pruefe(Plausibilitaet::temperaturHeiss(), -1.0, QStringLiteral("T")).isEmpty(), QStringLiteral("Kessel -1 °C"));
    pruefe(Plausibilitaet::pruefe(Plausibilitaet::temperaturHeiss(), 78.0, QStringLiteral("T")).isEmpty(), QStringLiteral("Kessel 78 °C"));
    const Plausibilitaet::Bereich bAussen = Plausibilitaet::messwert(ModelMesswerte::SchrittAussentemperatur, ModelMesswerte::GroesseTemperatur);
    pruefe(gleich(bAussen.min, -30.0) && gleich(bAussen.max, 45.0), QStringLiteral("Messwert Aussentemperatur"));
    pruefe(gleich(Plausibilitaet::messwert(ModelMesswerte::SchrittKuehlen, ModelMesswerte::GroesseTemperatur).max, 40.0), QStringLiteral("Anstelltemperatur max 40"));
    pruefe(gleich(Plausibilitaet::messwert(ModelMesswerte::SchrittMaischschritt + 2, ModelMesswerte::GroesseTemperatur).max, 100.0), QStringLiteral("Rasttemperatur max 100"));
    const Plausibilitaet::Bereich bVol = Plausibilitaet::messwert(ModelMesswerte::SchrittKochbeginn, ModelMesswerte::GroesseVolumen, 76.0);
    pruefe(!Plausibilitaet::pruefe(bVol, 90.0, QStringLiteral("V")).isEmpty(), QStringLiteral("Volumen > Kessel + 10 %"));
    pruefe(Plausibilitaet::pruefe(bVol, 22.0, QStringLiteral("V"), 22.5).isEmpty(), QStringLiteral("Volumen nahe Soll"));
    pruefe(!Plausibilitaet::pruefe(bVol, 2.25, QStringLiteral("V"), 22.5).isEmpty(), QStringLiteral("Volumen Kommafehler"));
    const Plausibilitaet::Bereich bSw = Plausibilitaet::messwert(ModelMesswerte::SchrittAnstellen, ModelMesswerte::GroesseExtrakt);
    pruefe(Plausibilitaet::pruefe(bSw, 12.0, QStringLiteral("SW"), 12.5).isEmpty(), QStringLiteral("SW nahe Soll"));
    pruefe(!Plausibilitaet::pruefe(bSw, 1.2, QStringLiteral("SW"), 12.0).isEmpty(), QStringLiteral("SW Kommafehler"));
    pruefe(Plausibilitaet::sudSpalte(ModelSud::ColAussentemperatur).gueltig() && !Plausibilitaet::sudSpalte(ModelSud::ColID).gueltig(),
           QStringLiteral("Bereiche der Sud-Felder"));
    out << "Beispiel: " << Plausibilitaet::pruefe(Plausibilitaet::aussentemperatur(), 55.0, QStringLiteral("Außentemperatur")) << "\n";

    // Testanlage wie beim Anwender: Ein-Topf mit Laeuterhexe, ohne Kuehler
    ModelAusruestung* anlagen = bh.modelAusruestung();
    ModelGeraete* geraete = bh.modelGeraete();
    ModelSud* sud = bh.modelSud();
    if (sud->rowCount() == 0)
    {
        out << "keine Sude\n";
        return fehler;
    }
    const int a = anlagen->append({{ModelAusruestung::ColName, QStringLiteral("Testanlage S18b")},
                                   {ModelAusruestung::ColVerfahren, static_cast<int>(ModelAusruestung::Verfahren::EinTopfLaeutereinsatz)},
                                   {ModelAusruestung::ColKuehlart, static_cast<int>(ModelAusruestung::Kuehlart::OhneKuehler)}});
    pruefe(a >= 0, QStringLiteral("Anlage anlegen"));
    if (a < 0)
        return fehler;
    const QVariant anlageId = anlagen->data(a, ModelAusruestung::ColID);
    auto geraet = [&](const QString& name, ModelGeraete::Art art, int anzahl, QMap<int, QVariant> werte) {
        werte[ModelGeraete::ColAusruestungAnlagenID] = anlageId;
        werte[ModelGeraete::ColBezeichnung] = name;
        werte[ModelGeraete::ColArt] = static_cast<int>(art);
        werte[ModelGeraete::ColAnzahl] = anzahl;
        if (!werte.contains(ModelGeraete::ColEinsatz))
            werte[ModelGeraete::ColEinsatz] = ModelGeraete::einsatzStandard(static_cast<int>(art));
        return geraete->append(werte);
    };
    geraet(QStringLiteral("Topf 70 L"), ModelGeraete::Art::Topf, 1, {{ModelGeraete::ColVolumen, 70.0}});
    geraet(QStringLiteral("Läuterhexe"), ModelGeraete::Art::Laeutereinsatz, 1, {});
    geraet(QStringLiteral("Gäreimer 30 L"), ModelGeraete::Art::Behaelter, 4,
           {{ModelGeraete::ColVolumen, 30.0}, {ModelGeraete::ColMaxTemperatur, 100.0}, {ModelGeraete::ColReinigung, 10.0}, {ModelGeraete::ColDesinfizieren, 1}});
    const int gHdpe = geraet(QStringLiteral("HDPE-Eimer 20 L"), ModelGeraete::Art::Behaelter, 1,
                             {{ModelGeraete::ColVolumen, 20.0}, {ModelGeraete::ColMaxTemperatur, 70.0}, {ModelGeraete::ColEinsatz, ModelGeraete::EinsatzZwischenbehaelter}});
    geraet(QStringLiteral("Gasbrenner"), ModelGeraete::Art::HeizungGas, 1, {{ModelGeraete::ColLeistung, 7.0}});
    geraet(QStringLiteral("Tauchsieder"), ModelGeraete::Art::Tauchsieder, 2, {{ModelGeraete::ColLeistung, 1.5}});
    pruefe(gHdpe >= 0, QStringLiteral("Geraete anlegen"));

    // Sud dieser Anlage zuordnen (nur im Speicher)
    int sudRow = 0;
    for (int r = 0; r < sud->rowCount(); ++r)
        if (sud->data(r, ModelSud::ColMengeSollAnstellen).toDouble() > 0.0 && sud->data(r, ModelSud::ColMengeSollKochbeginn).toDouble() > 0.0)
        {
            sudRow = r;
            break;
        }
    sud->setData(sudRow, ModelSud::ColAnlage, QStringLiteral("Testanlage S18b"));
    const QVariant sudId = sud->data(sudRow, ModelSud::ColID);
    pruefe(Brauvorbereitung::anlageZeile(&bh, sudRow) == a, QStringLiteral("Anlage des Suds"));
    const double anstellen = sud->data(sudRow, ModelSud::ColMengeSollAnstellen).toDouble();
    const double kochen = sud->data(sudRow, ModelSud::ColMengeSollKochbeginn).toDouble();
    const int nGaerung = static_cast<int>(std::ceil(anstellen / 24.0 - 1e-9));
    out << "Sud: " << sud->data(sudRow, ModelSud::ColSudname).toString() << ", Anstellen " << anstellen << " L, Pfannevoll " << kochen << " L\n";

    bool ausSud = true;
    QList<Brauvorbereitung::Zuordnung> z = Brauvorbereitung::zuordnung(&bh, sudRow, a, &ausSud);
    pruefe(!ausSud, QStringLiteral("ohne SudGeraete: Vorschlag"));
    pruefe(z.size() == 6, QStringLiteral("6 Geraete in der Zuordnung"));
    const Brauvorbereitung::Bedarf g = Brauvorbereitung::bedarfGaerung(z, &bh, sudRow, a);
    const Brauvorbereitung::Bedarf zw = Brauvorbereitung::bedarfZwischen(z, &bh, sudRow, a);
    out << "Gaerung:    " << g.text << " -> " << g.benoetigt << " von " << g.verfuegbar << "\n";
    out << "Laeutern:   " << zw.text << " -> " << zw.benoetigt << " von " << zw.verfuegbar << "\n";
    pruefe(g.benoetigt == nGaerung && g.vorhanden == 4 && g.verfuegbar >= nGaerung, QStringLiteral("Gaerbehaelter = ceil(Anstellmenge / 24 L)"));
    pruefe(zw.relevant, QStringLiteral("Zwischenbehaelter relevant bei Ein-Topf"));
    int nEimer = -1, nHdpe = -1;
    for (const Brauvorbereitung::Zuordnung& e : std::as_const(z))
    {
        if (e.name == QStringLiteral("Gäreimer 30 L"))
            nEimer = e.anzahl;
        if (e.name == QStringLiteral("HDPE-Eimer 20 L"))
            nHdpe = e.anzahl;
    }
    const int nZwEimer = qMin(4, static_cast<int>(std::ceil(kochen / 27.0 - 1e-9)));
    pruefe(nEimer == qMin(4, qMax(nGaerung, nZwEimer)), QStringLiteral("Eimer vorbereiten = max(Gaerung, Zwischen)"));
    out << "Eimer vorbereiten: " << nEimer << ", HDPE: " << nHdpe << "\n";

    QStringList w = Brauvorbereitung::warnungen(z, &bh, sudRow, a, 78.0);
    out << "Warnungen: " << (w.isEmpty() ? QStringLiteral("keine") : w.join(QStringLiteral(" | "))) << "\n";
    // HDPE-Eimer als Zwischenbehaelter erzwingen -> Hitzefestigkeit
    for (Brauvorbereitung::Zuordnung& e : z)
        if (e.name == QStringLiteral("HDPE-Eimer 20 L"))
            e.anzahl = 1;
    w = Brauvorbereitung::warnungen(z, &bh, sudRow, a, 78.0);
    pruefe(w.join(QStringLiteral("|")).contains(QStringLiteral("HDPE-Eimer 20 L ist nur bis 70")), QStringLiteral("Warnung Hitzefestigkeit HDPE"));
    // zu wenig Gaerbehaelter
    QList<Brauvorbereitung::Zuordnung> wenig = z;
    for (Brauvorbereitung::Zuordnung& e : wenig)
        if (e.name == QStringLiteral("Gäreimer 30 L"))
            e.vorhanden = e.anzahl = qMax(0, nGaerung - 1);
    if (nGaerung > 1)
        pruefe(Brauvorbereitung::warnungen(wenig, &bh, sudRow, a, 78.0).join(QStringLiteral("|")).contains(QStringLiteral("Zu wenig Gärbehälter")),
               QStringLiteral("Warnung zu wenig Gaerbehaelter"));

    // weniger eingeplant als noetig, aber genug vorhanden
    QList<Brauvorbereitung::Zuordnung> knapp = z;
    for (Brauvorbereitung::Zuordnung& e : knapp)
        if (e.name == QStringLiteral("Gäreimer 30 L"))
            e.anzahl = 0;
    pruefe(Brauvorbereitung::warnungen(knapp, &bh, sudRow, a, 78.0).join(QStringLiteral("|")).contains(QStringLiteral("eingeplant")),
           QStringLiteral("Warnung zu wenig eingeplant"));

    // Checkliste
    const QList<Brauvorbereitung::Punkt> punkte = Brauvorbereitung::checkliste(z, &bh, sudRow, a);
    QList<int> neben;
    for (const Brauvorbereitung::Punkt& p : punkte)
    {
        out << "  [" << (p.nebenaufgabe >= 0 ? QString::number(p.nebenaufgabe) : QStringLiteral("-")) << "] " << p.text << "\n";
        neben << p.nebenaufgabe;
    }
    pruefe(neben.contains(1) && neben.contains(2) && neben.contains(3) && neben.contains(6) && neben.contains(8), QStringLiteral("Checkliste verknuepft Nebenaufgaben 1/2/3/6/8"));

    // Zuordnung speichern und wieder laden
    z[0].einsatz = ModelGeraete::EinsatzMaischen | ModelGeraete::EinsatzKochen;
    Brauvorbereitung::speichern(z, &bh, sudId);
    const QList<Brauvorbereitung::Zuordnung> z2 = Brauvorbereitung::zuordnung(&bh, sudRow, a, &ausSud);
    pruefe(ausSud, QStringLiteral("Zuordnung aus SudGeraete"));
    bool gleicheZ = z2.size() == z.size();
    for (int i = 0; gleicheZ && i < z.size(); ++i)
        gleicheZ = z2[i].geraetId == z[i].geraetId && z2[i].anzahl == z[i].anzahl && z2[i].einsatz == z[i].einsatz;
    pruefe(gleicheZ, QStringLiteral("Zuordnung Rundlauf"));
    Brauvorbereitung::speichern(z, &bh, sudId);
    pruefe(zeilenSud(bh.modelSudGeraete(), ModelSudGeraete::ColSudID, ModelSudGeraete::ColDeleted, sudId) <= z.size(), QStringLiteral("Speichern ersetzt"));

    // eigene Checklistenpunkte
    ModelMesswerte* mw = bh.modelMesswerte();
    pruefe(Brauvorbereitung::freierPunktCode(&bh, sudId) == ModelMesswerte::SchrittVorbereitung, QStringLiteral("erster freier Punkt-Code"));
    mw->append({{ModelMesswerte::ColSudID, sudId}, {ModelMesswerte::ColSchritt, ModelMesswerte::SchrittVorbereitung},
                {ModelMesswerte::ColGroesse, ModelMesswerte::GroesseBeginn}, {ModelMesswerte::ColWert, 1.0},
                {ModelMesswerte::ColBemerkung, punkte[2].text}});
    pruefe(Brauvorbereitung::punktZeile(&bh, sudId, punkte[2].text) >= 0, QStringLiteral("Punkt abgehakt gefunden"));
    pruefe(Brauvorbereitung::freierPunktCode(&bh, sudId) == ModelMesswerte::SchrittVorbereitung + 1, QStringLiteral("naechster freier Punkt-Code"));

    out << (fehler == 0 ? "Rundlauf Vorbereitung OK\n" : "Rundlauf Vorbereitung mit Fehlern\n");
    return fehler;
}

// Ablauf simulieren: Beginn/Dauer/Eingaben je Schritt schreiben, Fortsetzen nach jedem Schritt pruefen,
// am Ende alles entfernen -> Ist-Felder exakt wie vorher.
static int rundlaufBraumodus(Brauhelfer& bh, QTextStream& out)
{
    ModelSud* sud = bh.modelSud();
    ModelMesswerte* mw = bh.modelMesswerte();
    const QList<int> istFelder = {ModelSud::ColWuerzemengeKochbeginn, ModelSud::ColWuerzemengeVorHopfenseihen, ModelSud::ColWuerzemengeKochende,
                                  ModelSud::ColWuerzemengeAnstellen, ModelSud::ColSWKochbeginn, ModelSud::ColSWKochende, ModelSud::ColSWAnstellen,
                                  ModelSud::Colerg_S_Gesamt, ModelSud::Colerg_WHauptguss, ModelSud::Colerg_WNachguss, ModelSud::ColIBU};
    auto istStand = [&](int row) { QList<double> l; for (int c : istFelder) l.append(sud->data(row, c).toDouble()); return l; };
    const Brauablauf::Einstellungen e;
    int fehler = 0;
    for (int row = 0; row < sud->rowCount(); ++row)
    {
        const QString name = sud->data(row, ModelSud::ColSudname).toString();
        const QVariant sudId = sud->data(row, ModelSud::ColID);
        QStringList probleme;
        auto pruefe = [&](bool bedingung, const QString& text) { if (!bedingung) probleme << text; };
        sud->setData(row, ModelSud::ColStatus, static_cast<int>(Brauhelfer::SudStatus::Rezept));
        entferneMesswerte(bh, sudId);
        const double sw = sud->data(row, ModelSud::ColSW).toDouble();
        const double menge = sud->data(row, ModelSud::ColMenge).toDouble();
        sud->setData(row, ModelSud::ColSW, sw);
        sud->setData(row, ModelSud::ColMenge, menge);
        const QList<double> s0 = istStand(row);

        const QList<Brauablauf::Schritt> schritte = Brauablauf::erzeugen(&bh, row, e);
        Brauablauf::Stand st = Brauablauf::fortsetzen(schritte, &bh, sudId);
        pruefe(!st.hatProtokoll && st.aktuell == 0, QStringLiteral("Start ohne Protokoll nicht bei Schritt 0"));
        QDateTime t = braustart;
        int zwischen = 0;
        for (int i = 0; i < schritte.size(); ++i)
        {
            const Brauablauf::Schritt& s = schritte[i];
            if (s.hatTimer())
            {
                sud->setzeMesswert(row, s.beginnSchritt, s.beginnGroesse, ModelMesswerte::zeitWert(t), ModelMesswerte::MethodeUhr);
                st = Brauablauf::fortsetzen(schritte, &bh, sudId);
                pruefe(st.aktuell == i && st.laeuft && st.beginn == t,
                       QStringLiteral("Schritt %1 '%2' laeuft: Fortsetzen liefert %3 (laeuft %4, seit %5)")
                           .arg(i).arg(s.titel).arg(st.aktuell).arg(st.laeuft).arg(st.beginn.toString(Qt::ISODate)));
            }
            const double dauer = std::max(1.0, s.planDauer());
            t = t.addSecs(qRound64(dauer * 60.0));
            for (const Brauablauf::Eingabe& ein : s.eingaben)
            {
                const double w = ein.soll.isValid() && !ein.soll.isNull() ? ein.soll.toDouble() : 15.0;
                if (ein.zwischenwert)
                {
                    mw->anhaengen(sudId, ein.schritt, w, ein.methode, t, ein.bemerkung);
                    ++zwischen;
                }
                else
                {
                    sud->setzeMesswert(row, ein.schritt, ein.groesse, w, ein.methode);
                }
            }
            if (s.dauerSchritt >= 0)
                sud->setzeMesswert(row, s.dauerSchritt, s.dauerGroesse, static_cast<double>(qRound(dauer)), ModelMesswerte::MethodeUhr);
            if (s.hatTimer() || s.dauerSchritt >= 0 || !s.eingaben.isEmpty())
            {
                st = Brauablauf::fortsetzen(schritte, &bh, sudId);
                const int erwartet = std::min(i + 1, static_cast<int>(schritte.size()) - 1);
                pruefe(st.aktuell == erwartet && !st.laeuft,
                       QStringLiteral("nach Schritt %1 '%2': Fortsetzen liefert %3 statt %4 (laeuft %5)")
                           .arg(i).arg(s.titel).arg(st.aktuell).arg(erwartet).arg(st.laeuft));
            }
        }
        // Erinnerungen (ext-s16b): Zeitpunkte der Gaben aus dem tatsaechlichen Kochbeginn, Quittungen
        {
            const int letzter = static_cast<int>(schritte.size()) - 1;
            const QVector<QDateTime> plan = Brauablauf::zeitplan(schritte, &bh, sudId, letzter, t, t);
            const QList<Brauablauf::Nebenaufgabe> neben = Brauablauf::nebenaufgaben(schritte, plan, &bh, row, e);
            const QList<Brauablauf::Ereignis> evs = Brauablauf::ereignisse(schritte, plan, neben, &bh, row);
            int iKochen = -1;
            for (int i = 0; i < schritte.size(); ++i)
                if (schritte[i].id == QStringLiteral("k.kochen"))
                    iKochen = i;
            const QDateTime kochbeginn = iKochen >= 0 ? Brauablauf::beginn(schritte[iKochen], &bh, sudId) : QDateTime();
            const int kochdauer = sud->data(row, ModelSud::ColKochdauer).toInt();
            ModelHopfengaben* mh = bh.modelHopfengaben();
            int n = 0;
            for (int r = 0; r < mh->rowCount(); ++r)
            {
                if (mh->data(r, ModelHopfengaben::ColSudID) != sudId || mh->data(r, ModelHopfengaben::ColDeleted).toBool())
                    continue;
                const int zeit = mh->data(r, ModelHopfengaben::ColZeit).toInt();
                const bool vwh = mh->data(r, ModelHopfengaben::ColZeitpunkt).toInt() == static_cast<int>(Brauhelfer::HopfenZeitpunkt::Vorderwuerze);
                if (zeit > 0 && !vwh && kochbeginn.isValid())
                {
                    bool gefunden = false;
                    for (const auto& ev : evs)
                        if (ev.schritt == ModelMesswerte::SchrittHopfengabe + n)
                            gefunden = ev.faellig == kochbeginn.addSecs(60 * std::max(0, kochdauer - zeit));
                    pruefe(gefunden, QStringLiteral("Hopfengabe %1: Erinnerung fehlt oder falsche Zeit").arg(n));
                }
                ++n;
            }
            for (int i = 1; i < evs.size(); ++i)
                pruefe(evs[i - 1].faellig <= evs[i].faellig, QStringLiteral("Erinnerungen nicht nach Zeit sortiert"));
            // Kochen frueher beendet (Dauer 10 min): offene Kochgaben spaetestens zum tatsaechlichen Kochende faellig
            if (iKochen >= 0 && kochbeginn.isValid())
            {
                const Brauablauf::Schritt& k = schritte[iKochen];
                const QVariant alt = mw->wert(sudId, k.dauerSchritt, k.dauerGroesse);
                sud->setzeMesswert(row, k.dauerSchritt, k.dauerGroesse, 10.0, ModelMesswerte::MethodeUhr);
                for (const auto& ev : Brauablauf::ereignisse(schritte, plan, neben, &bh, row))
                    if (ev.bezug == iKochen && ev.schritt >= ModelMesswerte::SchrittHopfengabe && ev.schritt < ModelMesswerte::SchrittZutat)
                        pruefe(ev.faellig <= kochbeginn.addSecs(600), QStringLiteral("Hopfengabe nach fruehem Kochende nicht faellig"));
                sud->setzeMesswert(row, k.dauerSchritt, k.dauerGroesse, alt, ModelMesswerte::MethodeUhr);
            }
            const int vorQuittung = Brauablauf::fortsetzen(schritte, &bh, sudId).aktuell;
            for (const auto& ev : evs)
            {
                sud->setzeMesswert(row, ev.schritt, ModelMesswerte::GroesseBeginn, ModelMesswerte::zeitWert(ev.faellig), ModelMesswerte::MethodeUhr);
                pruefe(mw->zeile(sudId, ev.schritt, ModelMesswerte::GroesseBeginn) >= 0, QStringLiteral("Quittung %1 fehlt").arg(ev.schritt));
            }
            st = Brauablauf::fortsetzen(schritte, &bh, sudId);
            pruefe(st.aktuell == vorQuittung, QStringLiteral("Quittungen veraendern das Fortsetzen"));
        }
        // Rast verlaengern: Sollwert der Beginn-Zeile verschiebt den Zeitplan
        for (int i = 0; i + 1 < schritte.size(); ++i)
        {
            if (schritte[i].art != Brauablauf::Art::Countdown)
                continue;
            const Brauablauf::Schritt& c = schritte[i];
            const QDateTime b = Brauablauf::beginn(c, &bh, sudId);
            const QVector<QDateTime> p0 = Brauablauf::zeitplan(schritte, &bh, sudId, i, b, b);
            sud->setzeMesswert(row, c.beginnSchritt, c.beginnGroesse, ModelMesswerte::zeitWert(b), ModelMesswerte::MethodeUhr, QString(), 10.0);
            pruefe(Brauablauf::verlaengerung(c, &bh, sudId) == 10.0, QStringLiteral("Verlaengerung nicht gespeichert"));
            const QVector<QDateTime> p1 = Brauablauf::zeitplan(schritte, &bh, sudId, i, b, b);
            pruefe(p0[i + 1].secsTo(p1[i + 1]) == 600, QStringLiteral("Verlaengerung verschiebt den Zeitplan nicht um 10 min"));
            pruefe(Brauablauf::beginn(c, &bh, sudId) == b, QStringLiteral("Verlaengerung aendert den Beginn"));
            break;
        }
        // Zwischenwerte: mehrere Zeilen je Schritt moeglich und eindeutig auffindbar
        mw->anhaengen(sudId, ModelMesswerte::SchrittHauptguss, 33.0, 0, braustart.addSecs(60));
        mw->anhaengen(sudId, ModelMesswerte::SchrittHauptguss, 44.0, 0, braustart.addSecs(120));
        const QList<int> zw = mw->zwischenwerte(sudId, ModelMesswerte::SchrittHauptguss);
        pruefe(zw.size() >= 2 && mw->data(zw.last(), ModelMesswerte::ColWert).toDouble() >= 0.0, QStringLiteral("Zwischenwerte fehlen"));
        pruefe(mw->zwischenwertZeile(sudId, ModelMesswerte::SchrittHauptguss, braustart.addSecs(120)) >= 0, QStringLiteral("Zwischenwert per Zeitstempel nicht gefunden"));
        // Eindeutigkeit der uebrigen Groessen bleibt erhalten
        pruefe(mw->zeile(sudId, ModelMesswerte::SchrittHauptguss, ModelMesswerte::GroesseVolumen) >= 0, QStringLiteral("Hauptguss-Volumen fehlt"));
        // Schrittliste bleibt mit Messwerten gleich lang (Messwerte aendern nur Sollzeiten)
        pruefe(Brauablauf::erzeugen(&bh, row, e).size() == schritte.size(), QStringLiteral("Schrittliste aendert sich mit Messwerten"));

        // Entfernen ueber setzeMesswert (Sud-Felder zurueck auf Vorbelegung), Rest direkt
        for (int r = mw->rowCount() - 1; r >= 0; --r)
        {
            if (mw->data(r, ModelMesswerte::ColSudID) != sudId || mw->data(r, ModelMesswerte::ColDeleted).toBool())
                continue;
            const int schritt = mw->data(r, ModelMesswerte::ColSchritt).toInt();
            const int groesse = mw->data(r, ModelMesswerte::ColGroesse).toInt();
            if (groesse == ModelMesswerte::GroesseZwischenwert)
                mw->removeRow(r);
            else
                sud->setzeMesswert(row, schritt, groesse, QVariant());
        }
        const QList<double> s1 = istStand(row);
        for (int i = 0; i < istFelder.size(); ++i)
            pruefe(std::fabs(s1[i] - s0[i]) <= 1e-9 * std::max(1.0, std::fabs(s0[i])),
                   QStringLiteral("Rueckweg Feld %1: %2 statt %3").arg(sud->fieldName(istFelder[i])).arg(s1[i]).arg(s0[i]));
        st = Brauablauf::fortsetzen(schritte, &bh, sudId);
        pruefe(!st.hatProtokoll, QStringLiteral("nach Entfernen noch Protokoll"));

        const bool ok = probleme.isEmpty();
        if (!ok)
            ++fehler;
        out << (ok ? "OK    " : "FEHLER") << " Sud '" << name << "' (" << schritte.size() << " Schritte, " << zwischen << " Zwischenwerte)\n";
        if (!ok)
            out << "      " << probleme.join(QStringLiteral("\n      ")) << "\n";
    }
    // ext-s21: Anstellen an einem spaeteren Tag (Anstelltag 1): ohne Anstellen-Schritte und ohne
    // Nebenaufgabe 10, Hinweis im Endschritt; mit Anstellzeitpunkt kommen die Schritte zurueck;
    // Gaerbeginn = Braudatum + Anstelltag bzw. Anstellzeitpunkt
    {
        ModelHefegaben* mhe = bh.modelHefegaben();
        for (int row = 0; row < sud->rowCount(); ++row)
        {
            const QVariant sudId = sud->data(row, ModelSud::ColID);
            const QList<int> anstell = mhe->anstellZeilen(sudId);
            if (anstell.isEmpty() || mhe->anstelltag(sudId) != 0)
                continue;
            QStringList probleme;
            auto pruefe = [&](bool bedingung, const QString& text) { if (!bedingung) probleme << text; };
            auto hat = [](const QList<Brauablauf::Schritt>& l, const QString& id) {
                for (const auto& s : l) if (s.id == id) return true;
                return false;
            };
            const QVariant zugegebenAlt = mhe->data(anstell.first(), ModelHefegaben::ColZugegeben);
            const QDateTime braudatum = sud->data(row, ModelSud::ColBraudatum).toDateTime();
            const QList<Brauablauf::Schritt> normal = Brauablauf::erzeugen(&bh, row, e);
            pruefe(hat(normal, QStringLiteral("a.hefe")) && hat(normal, QStringLiteral("a.verduennen")), QStringLiteral("am Brautag: Anstellen-Schritte fehlen"));
            for (int r : anstell)
                mhe->setData(r, ModelHefegaben::ColZugabeNach, 1);
            for (int r : anstell)
                mhe->setData(r, ModelHefegaben::ColZugegeben, false);
            pruefe(mhe->anstelltag(sudId) == 1 && mhe->anstellZeilen(sudId) == anstell, QStringLiteral("Anstelltag/Anstell-Hefen nach Aenderung falsch"));
            pruefe(sud->anstellenOffen(row), QStringLiteral("Anstellen nicht offen"));
            if (braudatum.isValid())
                pruefe(sud->gaerbeginn(row) == braudatum.addDays(1), QStringLiteral("Gaerbeginn nicht Braudatum + 1"));
            const QList<Brauablauf::Schritt> spaeter = Brauablauf::erzeugen(&bh, row, e);
            pruefe(!hat(spaeter, QStringLiteral("a.verduennen")) && !hat(spaeter, QStringLiteral("a.anstellwuerze")) && !hat(spaeter, QStringLiteral("a.hefe")),
                   QStringLiteral("Anstelltag 1: Anstellen-Schritte noch vorhanden"));
            pruefe(spaeter.size() == normal.size() - 3, QStringLiteral("Anstelltag 1: %1 statt %2 Schritte").arg(spaeter.size()).arg(normal.size() - 3));
            pruefe(!spaeter.isEmpty() && spaeter.last().id == QStringLiteral("ende") && spaeter.last().anweisung.contains(QStringLiteral("Jetzt anstellen")),
                   QStringLiteral("Anstelltag 1: Hinweis im Endschritt fehlt"));
            {
                const QVector<QDateTime> plan = Brauablauf::zeitplan(spaeter, &bh, sudId, 0, braustart, braustart);
                for (const auto& n : Brauablauf::nebenaufgaben(spaeter, plan, &bh, row, e))
                    pruefe(n.k != 10, QStringLiteral("Anstelltag 1: Nebenaufgabe 10 (Hefe) vorhanden"));
            }
            // "Jetzt anstellen": Anstellzeitpunkt => Gaerbeginn, nicht mehr offen, Schritte wieder da
            const QDateTime t = braustart.addDays(1).addSecs(3600);
            sud->setzeMesswert(row, ModelMesswerte::SchrittAnstellen, ModelMesswerte::GroesseBeginn, ModelMesswerte::zeitWert(t), ModelMesswerte::MethodeUhr);
            pruefe(sud->anstellzeitpunkt(row) == t && sud->gaerbeginn(row) == t, QStringLiteral("Anstellzeitpunkt/Gaerbeginn falsch"));
            pruefe(!sud->anstellenOffen(row), QStringLiteral("nach Anstellen noch offen"));
            pruefe(Brauablauf::erzeugen(&bh, row, e).size() == normal.size(), QStringLiteral("mit Anstellzeitpunkt nicht alle Schritte"));
            sud->setzeMesswert(row, ModelMesswerte::SchrittAnstellen, ModelMesswerte::GroesseBeginn, QVariant());
            // zurueck
            for (int r : anstell)
                mhe->setData(r, ModelHefegaben::ColZugabeNach, 0);
            for (int r : anstell)
                mhe->setData(r, ModelHefegaben::ColZugegeben, zugegebenAlt);
            pruefe(mhe->anstelltag(sudId) == 0 && !sud->anstellenOffen(row) && Brauablauf::erzeugen(&bh, row, e).size() == normal.size(),
                   QStringLiteral("Rueckweg Anstelltag"));
            if (!probleme.isEmpty())
                ++fehler;
            out << (probleme.isEmpty() ? "OK    " : "FEHLER") << " Anstelltag 1, Sud '" << sud->data(row, ModelSud::ColSudname).toString()
                << "' (" << normal.size() << " -> " << spaeter.size() << " Schritte)\n";
            if (!probleme.isEmpty())
                out << "      " << probleme.join(QStringLiteral("\n      ")) << "\n";
        }
    }
    // Kuenstlicher Maischplan mit Zubruehen und Dekoktion (in der Testdatenbank nicht vorhanden)
    if (sud->rowCount() > 0)
    {
        QStringList probleme;
        auto pruefe = [&](bool bedingung, const QString& text) { if (!bedingung) probleme << text; };
        // Sud ohne Zuschuetten-Zeile: eine Farbmalz-Zeile am Ende geht in der Laeuterruhe auf und
        // wuerde durch die angehaengten Zeilen zum eigenen Schritt (ext-s21, datenabhaengig)
        ModelMaischplan* mp = bh.modelMaischplan();
        int row = 0;
        for (int r = 0; r < sud->rowCount(); ++r)
        {
            bool zuschuetten = false;
            for (int m = 0; m < mp->rowCount(); ++m)
                if (mp->data(m, ModelMaischplan::ColSudID) == sud->data(r, ModelSud::ColID) && !mp->data(m, ModelMaischplan::ColDeleted).toBool() &&
                    mp->data(m, ModelMaischplan::ColTyp).toInt() == static_cast<int>(Brauhelfer::RastTyp::Zuschuetten))
                    zuschuetten = true;
            if (!zuschuetten)
            {
                row = r;
                break;
            }
        }
        const QVariant sudId = sud->data(row, ModelSud::ColID);
        const QList<Brauablauf::Schritt> schritteVorher = Brauablauf::erzeugen(&bh, row, e);
        const int vorher = schritteVorher.size();
        QStringList idsVorher;
        for (const auto& s : schritteVorher)
            idsVorher << s.id;
        int rZ = mp->append({{ModelMaischplan::ColSudID, sudId}, {ModelMaischplan::ColName, QStringLiteral("Test Zubruehen")}});
        mp->setData(rZ, ModelMaischplan::ColTyp, static_cast<int>(Brauhelfer::RastTyp::Zubruehen));
        int rD = mp->append({{ModelMaischplan::ColSudID, sudId}, {ModelMaischplan::ColName, QStringLiteral("Test Dekoktion")}});
        mp->setData(rD, ModelMaischplan::ColTyp, static_cast<int>(Brauhelfer::RastTyp::Dekoktion));
        mp->setData(rD, ModelMaischplan::ColDauerExtra2, 10);
        mp->setData(rD, ModelMaischplan::ColTempExtra2, 72);
        const QList<Brauablauf::Schritt> schritte = Brauablauf::erzeugen(&bh, row, e);
        QStringList ids;
        for (const auto& s : schritte)
            ids << s.id;
        const QString alle = ids.join(QLatin1Char(' '));
        pruefe(alle.contains(QStringLiteral(".zubruehen")), QStringLiteral("Zubruehen fehlt"));
        for (const QString& teil : {QStringLiteral(".ziehen"), QStringLiteral(".zw.aufheizen"), QStringLiteral(".zw.rast"),
                                    QStringLiteral(".kochen.aufheizen"), QStringLiteral(".kochen"), QStringLiteral(".rueckgabe")})
            pruefe(alle.contains(teil), QStringLiteral("Dekoktion-Teilschritt %1 fehlt").arg(teil));
        pruefe(schritte.size() == vorher + 2 + 7, QStringLiteral("Schrittzahl %1 statt %2 (vorher: %3; nachher: %4)").arg(schritte.size()).arg(vorher + 9).arg(idsVorher.join(QLatin1Char(' ')), alle));
        const QVector<QDateTime> plan = Brauablauf::zeitplan(schritte, &bh, sudId, 0, braustart, braustart);
        bool zubruehWasser = false;
        for (const auto& n : Brauablauf::nebenaufgaben(schritte, plan, &bh, row, e))
        {
            pruefe(n.fenster >= 0 && n.fenster < schritte.size(), QStringLiteral("Nebenaufgabe %1 ohne gueltiges Fenster").arg(n.k));
            if (n.k >= 50 && n.zeitgebunden)
                zubruehWasser = true;
        }
        pruefe(zubruehWasser, QStringLiteral("Nebenaufgabe Zubruehwasser fehlt"));
        out << (probleme.isEmpty() ? "OK    " : "FEHLER") << " kuenstlicher Maischplan (Zubruehen, Dekoktion mit Zwischenrast)\n";
        if (!probleme.isEmpty())
        {
            ++fehler;
            out << "      " << probleme.join(QStringLiteral("\n      ")) << "\n";
        }
    }
    // Farbmalz zur Laeuterruhe: letzte Maischplan-Zeile Zuschuetten mit Malzen ohne Wasser
    {
        QStringList probleme;
        auto pruefe = [&](bool bedingung, const QString& text) { if (!bedingung) probleme << text; };
        int gefunden = 0;
        for (int row = 0; row < sud->rowCount(); ++row)
        {
            const QList<Brauablauf::Schritt> schritte = Brauablauf::erzeugen(&bh, row, e);
            for (int i = 0; i < schritte.size(); ++i)
            {
                const Brauablauf::Schritt& s = schritte[i];
                if (s.zugabeSchritt < 0)
                    continue;
                ++gefunden;
                const int n = s.zugabeSchritt - ModelMesswerte::SchrittMaischschritt;
                pruefe(s.id == QStringLiteral("l.ruhe"), QStringLiteral("Zugabe nicht in der Laeuterruhe"));
                for (const auto& x : schritte)
                    pruefe(!x.id.startsWith(QStringLiteral("m%1.").arg(n)), QStringLiteral("Farbmalz-Zeile noch als Maischschritt %1").arg(x.id));
                pruefe(s.solldauer >= e.laeuterruhe && s.zugabeNach >= 0.0 && s.solldauer - s.zugabeNach > 0.0,
                       QStringLiteral("Dauer %1 / Zugabe nach %2").arg(s.solldauer).arg(s.zugabeNach));
                const QVector<QDateTime> plan = Brauablauf::zeitplan(schritte, &bh, sud->data(row, ModelSud::ColID), 0, braustart, braustart);
                bool ev = false;
                for (const auto& x : Brauablauf::ereignisse(schritte, plan, {}, &bh, row))
                    if (x.schritt == s.zugabeSchritt && x.bezug == i && x.faellig == plan[i].addSecs(qRound64(s.zugabeNach * 60.0)))
                        ev = true;
                pruefe(ev, QStringLiteral("Erinnerung Farbmalz fehlt"));
                Brauablauf::Einstellungen aus = e;
                aus.farbmalzInLaeuterruhe = false;
                bool alsRast = false;
                for (const auto& x : Brauablauf::erzeugen(&bh, row, aus))
                    alsRast = alsRast || x.id == QStringLiteral("m%1.zuschuetten").arg(n);
                pruefe(alsRast, QStringLiteral("abgeschaltet: Farbmalz nicht als Zuschuetten"));
            }
        }
        pruefe(gefunden > 0, QStringLiteral("kein Sud mit Farbmalz zur Laeuterruhe gefunden"));
        out << (probleme.isEmpty() ? "OK    " : "FEHLER") << " Farbmalz in der Laeuterruhe (" << gefunden << " Sude)\n";
        if (!probleme.isEmpty())
        {
            ++fehler;
            out << "      " << probleme.join(QStringLiteral("\n      ")) << "\n";
        }
    }
    // Hopfen-Stueckelung (reine Rechnung)
    {
        QStringList probleme;
        auto nahe = [](double a, double b) { return std::fabs(a - b) < 1e-9; };
        Brauablauf::Hopfenposten b;
        b.menge = 30.0; b.alpha = 5.0; b.ibu = 20.0; b.modus = Brauablauf::StueckelungBitterkeit; b.kochgabe = true; b.alphaRest = 8.0;
        b.chargen = {{20.0, 3.9}};
        Brauablauf::Hopfenposten a;
        a.menge = 40.0; a.alpha = 4.0; a.ibu = 4.0; a.modus = Brauablauf::StueckelungMenge; a.alphaRest = 6.0;
        a.chargen = {{10.0, 2.0}};
        QList<Brauablauf::Hopfenposten> p{b, a};
        // ohne Ausgleich: Bitter 20 g*3,9 + x*8 = 150 -> x = 9; Aroma 30 g Rest, IBU 4*(20+180)/160 = 5
        double d = Brauablauf::stueckeln(p, false);
        if (!nahe(p[0].mengeRest, 9.0) || !nahe(p[0].ibuIst, 20.0))
            probleme << QStringLiteral("Bitter: %1 g, %2 IBU").arg(p[0].mengeRest).arg(p[0].ibuIst);
        if (!nahe(p[1].mengeRest, 30.0) || !nahe(p[1].ibuIst, 5.0) || !nahe(d, 1.0))
            probleme << QStringLiteral("Aroma: %1 g, %2 IBU, Abweichung %3").arg(p[1].mengeRest).arg(p[1].ibuIst).arg(d);
        // mit Ausgleich: Bitter auf 19 IBU -> Alpha-Menge 142,5 -> x = 8,0625; gesamt wie Rezept
        d = Brauablauf::stueckeln(p, true);
        if (!nahe(p[0].mengeRest, 8.0625) || !nahe(d, 0.0))
            probleme << QStringLiteral("Ausgleich: %1 g, Abweichung %2").arg(p[0].mengeRest).arg(d);
        // gleiches Aroma (Oel): Rezept 40 g mit 1,5 ml/100 g; Charge 10 g mit 1,0; Auffuellen 1,0 -> 60 - 10 = 50 g
        {
            Brauablauf::Hopfenposten o;
            o.menge = 40.0; o.alpha = 4.0; o.ibu = 4.0; o.modus = Brauablauf::StueckelungOel;
            o.oelRezept = 1.5; o.oelRest = 1.0; o.alphaRest = 4.0;
            o.chargen = {{10.0, 4.0, 1.0}};
            QList<Brauablauf::Hopfenposten> q{o};
            Brauablauf::stueckeln(q, false);
            if (!nahe(q[0].mengeRest, 50.0) || !nahe(q[0].ibuIst, 6.0))
                probleme << QStringLiteral("Oel: %1 g, %2 IBU").arg(q[0].mengeRest).arg(q[0].ibuIst);
            // ohne Oelangabe wie gleiche Menge
            q[0].oelRezept = 0.0;
            Brauablauf::stueckeln(q, false);
            if (!nahe(q[0].mengeRest, 30.0))
                probleme << QStringLiteral("Oel unbekannt: %1 g statt 30").arg(q[0].mengeRest);
        }
        // zu viel Resthopfen
        p[0].chargen = {{50.0, 5.0}};
        Brauablauf::stueckeln(p, false);
        if (!p[0].zuViel || !nahe(p[0].mengeRest, 0.0))
            probleme << QStringLiteral("zu viel nicht erkannt");
        out << (probleme.isEmpty() ? "OK    " : "FEHLER") << " Hopfen-Stueckelung\n";
        if (!probleme.isEmpty())
        {
            ++fehler;
            out << "      " << probleme.join(QStringLiteral("\n      ")) << "\n";
        }
    }
    out << (fehler == 0 ? "Rundlauftest Braumodus: alle OK\n" : QStringLiteral("Rundlauftest Braumodus: %1 Fehler\n").arg(fehler));
    return fehler;
}

// ---- Rundlauftest S22 (ext-s22) ----
// Sudliste nach Kopieren/Teilen/Import ohne Zusatzzeile (B4), BeerXML-Rundweg (B1 Hopfen in g, B2 Rasttypen,
// B3 keine doppelte Einmaisch-Zeile, V2 Hefeanzahl), kbh-/MMuM-Import, Kalibrierung mit geteiltem Sud (V1).
static QList<int> zeilenVonSud(SqlTableModel* m, int colSudId, const QVariant& sudId)
{
    QList<int> z;
    const int colDeleted = m->fieldIndex(QStringLiteral("deleted"));
    for (int r = 0; r < m->rowCount(); ++r)
        if (m->data(r, colSudId) == sudId && !m->data(r, colDeleted).toBool())
            z.append(r);
    return z;
}

static int rundlaufS22(Brauhelfer& bh, QTextStream& out)
{
    int fehler = 0;
    ModelSud* ms = bh.modelSud();

    // B4: Sudliste (ProxyModelSud, alle Stati) = nicht geloeschte Sude, keine Zeile ohne Namen
    ProxyModelSud liste;
    liste.setSourceModel(ms);
    liste.setFilterStatus(ProxyModelSud::Alle);
    auto pruefeListe = [&](const QString& wann) {
        int erwartet = 0;
        for (int r = 0; r < ms->rowCount(); ++r)
            if (!ms->data(r, ModelSud::ColDeleted).toBool())
                ++erwartet;
        int leer = 0;
        for (int r = 0; r < liste.rowCount(); ++r)
            if (liste.data(liste.index(r, ModelSud::ColSudname)).toString().isEmpty())
                ++leer;
        if (liste.rowCount() != erwartet || leer > 0)
        {
            out << "FEHLER Sudliste " << wann << ": " << liste.rowCount() << " Zeilen, erwartet " << erwartet << ", ohne Namen " << leer << "\n";
            ++fehler;
        }
        else
            out << "OK Sudliste " << wann << ": " << erwartet << " Zeilen\n";
    };
    pruefeListe(QStringLiteral("Start"));
    int quelle = -1;
    for (int r = 0; r < ms->rowCount() && quelle < 0; ++r)
        if (!ms->data(r, ModelSud::ColDeleted).toBool())
            quelle = r;
    const QVariant quelleId = ms->data(quelle, ModelSud::ColID);
    bh.sudKopieren(quelleId.toInt(), QStringLiteral("S22 Kopie"));
    pruefeListe(QStringLiteral("nach Kopieren"));
    bh.sudTeilen(quelleId.toInt(), ms->data(quelle, ModelSud::ColSudname).toString() + QStringLiteral(" I"), QStringLiteral("S22 Teil II"), 0.5);
    pruefeListe(QStringLiteral("nach Teilen"));
    ImportExport::importKbh(&bh, ImportExport::exportKbh(&bh, quelle));
    pruefeListe(QStringLiteral("nach Import kbh"));

    // BeerXML-Rundweg je Sud
    auto rasttypErwartet = [&](int r, bool erste) {
        const auto typ = static_cast<Brauhelfer::RastTyp>(bh.modelMaischplan()->data(r, ModelMaischplan::ColTyp).toInt());
        if (erste)
            return Brauhelfer::RastTyp::Einmaischen;
        switch (typ)
        {
        case Brauhelfer::RastTyp::Einmaischen:
        case Brauhelfer::RastTyp::Zubruehen:
        case Brauhelfer::RastTyp::Zuschuetten:
            return bh.modelMaischplan()->data(r, ModelMaischplan::ColMengeWasser).toDouble() >= 0.05
                    ? Brauhelfer::RastTyp::Zubruehen : Brauhelfer::RastTyp::Aufheizen;
        case Brauhelfer::RastTyp::Dekoktion:
            return Brauhelfer::RastTyp::Dekoktion;
        default:
            return Brauhelfer::RastTyp::Aufheizen;
        }
    };
    const int anzahlSude = ms->rowCount();
    int gepruefte = 0;
    for (int row = 0; row < anzahlSude; ++row)
    {
        if (ms->data(row, ModelSud::ColDeleted).toBool())
            continue;
        const QString name = ms->data(row, ModelSud::ColSudname).toString();
        const QVariant id = ms->data(row, ModelSud::ColID);
        const QByteArray xml = ImportExport::exportBeerXml(&bh, row);
        const int neu = ImportExport::importBeerXml(&bh, xml);
        if (neu < 0)
        {
            out << "FEHLER BeerXML-Import " << name << "\n";
            ++fehler;
            continue;
        }
        const QVariant neuId = ms->data(neu, ModelSud::ColID);
        QStringList f;
        // Hopfen (Kochgaben) in g
        const QList<int> h1 = zeilenVonSud(bh.modelHopfengaben(), ModelHopfengaben::ColSudID, id);
        const QList<int> h2 = zeilenVonSud(bh.modelHopfengaben(), ModelHopfengaben::ColSudID, neuId);
        if (h1.size() != h2.size())
            f << QStringLiteral("Hopfengaben %1 statt %2").arg(h2.size()).arg(h1.size());
        else
            for (int i = 0; i < h1.size(); ++i)
            {
                const double a = bh.modelHopfengaben()->data(h1[i], ModelHopfengaben::Colerg_Menge).toDouble();
                const double b = bh.modelHopfengaben()->data(h2[i], ModelHopfengaben::Colerg_Menge).toDouble();
                if (std::fabs(a - b) > 0.06)
                    f << QStringLiteral("Hopfen %1: %2 g statt %3 g").arg(i + 1).arg(b).arg(a);
            }
        // Maischplan: gleiche Zeilenzahl, Typen wie erwartet
        const QList<int> m1 = zeilenVonSud(bh.modelMaischplan(), ModelMaischplan::ColSudID, id);
        const QList<int> m2 = zeilenVonSud(bh.modelMaischplan(), ModelMaischplan::ColSudID, neuId);
        if (m1.size() != m2.size())
            f << QStringLiteral("Maischplan %1 statt %2 Zeilen").arg(m2.size()).arg(m1.size());
        else
            for (int i = 0; i < m1.size(); ++i)
            {
                const auto soll = rasttypErwartet(m1[i], i == 0);
                const auto ist = static_cast<Brauhelfer::RastTyp>(bh.modelMaischplan()->data(m2[i], ModelMaischplan::ColTyp).toInt());
                if (soll != ist)
                    f << QStringLiteral("Rast %1: Typ %2 statt %3").arg(i + 1).arg(static_cast<int>(ist)).arg(static_cast<int>(soll));
            }
        // Hefe: Anzahl >= 1
        for (int r : zeilenVonSud(bh.modelHefegaben(), ModelHefegaben::ColSudID, neuId))
            if (bh.modelHefegaben()->data(r, ModelHefegaben::ColMenge).toInt() < 1)
                f << QStringLiteral("Hefeanzahl 0");
        if (f.isEmpty())
            ++gepruefte;
        else
        {
            out << "FEHLER BeerXML-Rundweg " << name << ": " << f.join(QStringLiteral("; ")) << "\n";
            ++fehler;
        }
    }
    out << "OK BeerXML-Rundweg: " << gepruefte << " Sude ohne Abweichung\n";
    pruefeListe(QStringLiteral("nach Import BeerXML"));
    ImportExport::importMaischeMalzundMehr(&bh, ImportExport::exportMaischeMalzundMehr(&bh, quelle));
    pruefeListe(QStringLiteral("nach Import MMuM"));

    // B2: BeerXML wie von anderen Programmen (alle Schritte "Infusion", nur der erste mit Wasser)
    {
        const QByteArray fremd =
            "<RECIPES><RECIPE><VERSION>1</VERSION><NAME>S22 Fremd</NAME><BATCH_SIZE>20</BATCH_SIZE><BOIL_TIME>60</BOIL_TIME>"
            "<STYLE><OG_MIN>1.048</OG_MIN><OG_MAX>1.052</OG_MAX></STYLE>"
            "<HOPS><HOP><VERSION>1</VERSION><NAME>Testhopfen</NAME><AMOUNT>0.025</AMOUNT><TIME>60</TIME><ALPHA>5</ALPHA><USE>Boil</USE></HOP></HOPS>"
            "<YEASTS><YEAST><VERSION>1</VERSION><NAME>Unbekannte Hefe</NAME></YEAST></YEASTS>"
            "<MASH><MASH_STEPS>"
            "<MASH_STEP><VERSION>1</VERSION><NAME>Einmaischen</NAME><TYPE>Infusion</TYPE><INFUSE_AMOUNT>15</INFUSE_AMOUNT><STEP_TEMP>57</STEP_TEMP><STEP_TIME>10</STEP_TIME></MASH_STEP>"
            "<MASH_STEP><VERSION>1</VERSION><NAME>Maltoserast</NAME><TYPE>Infusion</TYPE><INFUSE_AMOUNT>0</INFUSE_AMOUNT><STEP_TEMP>63</STEP_TEMP><STEP_TIME>40</STEP_TIME></MASH_STEP>"
            "<MASH_STEP><VERSION>1</VERSION><NAME>Abmaischen</NAME><TYPE>Temperature</TYPE><STEP_TEMP>78</STEP_TEMP><STEP_TIME>5</STEP_TIME></MASH_STEP>"
            "</MASH_STEPS></MASH></RECIPE></RECIPES>";
        const int neu = ImportExport::importBeerXml(&bh, fremd);
        const QVariant neuId = ms->data(neu, ModelSud::ColID);
        const QList<int> m = zeilenVonSud(bh.modelMaischplan(), ModelMaischplan::ColSudID, neuId);
        QList<int> typen;
        for (int r : m)
            typen.append(bh.modelMaischplan()->data(r, ModelMaischplan::ColTyp).toInt());
        const QList<int> hopfen = zeilenVonSud(bh.modelHopfengaben(), ModelHopfengaben::ColSudID, neuId);
        const QList<int> hefe = zeilenVonSud(bh.modelHefegaben(), ModelHefegaben::ColSudID, neuId);
        const bool ok = typen == QList<int>{0, 1, 1}
                && hopfen.size() == 1 && std::fabs(bh.modelHopfengaben()->data(hopfen[0], ModelHopfengaben::Colerg_Menge).toDouble() - 25.0) < 1e-6
                && hefe.size() == 1 && bh.modelHefegaben()->data(hefe[0], ModelHefegaben::ColMenge).toInt() == 1;
        QStringList t;
        for (int x : typen)
            t << QString::number(x);
        out << (ok ? "OK" : "FEHLER") << " BeerXML fremd: Rasttypen " << t.join(QStringLiteral(",")) << ", Hopfen "
            << (hopfen.isEmpty() ? 0.0 : bh.modelHopfengaben()->data(hopfen[0], ModelHopfengaben::Colerg_Menge).toDouble()) << " g, Hefe "
            << (hefe.isEmpty() ? 0 : bh.modelHefegaben()->data(hefe[0], ModelHefegaben::ColMenge).toInt()) << "\n";
        if (!ok)
            ++fehler;
    }

    // V1: geteilter Sud zaehlt in der Kalibrierung einmal
    {
        ModelAusruestung* anlagen = bh.modelAusruestung();
        bool getestet = false;
        for (int a = 0; a < anlagen->rowCount() && !getestet; ++a)
        {
            const QString anlage = anlagen->data(a, ModelAusruestung::ColName).toString();
            const Kalibrierung::Ergebnis vor = Kalibrierung::berechne(&bh, anlage, Kalibrierung::Ausbeute, Kalibrierung::Median, 999, false);
            for (const Kalibrierung::Eintrag& e : vor.eintraege)
            {
                if (e.status != Kalibrierung::Verwendet)
                    continue;
                auto teile = [](const Kalibrierung::Ergebnis& erg) {
                    int n = 0;
                    for (const Kalibrierung::Eintrag& x : erg.eintraege)
                        if (x.status == Kalibrierung::Ignoriert && x.grund.contains(QStringLiteral("geteilten")))
                            ++n;
                    return n;
                };
                bh.sudTeilen(e.sudId.toInt(), e.sudname + QStringLiteral(" I"), e.sudname + QStringLiteral(" II"), 0.5);
                const Kalibrierung::Ergebnis nach = Kalibrierung::berechne(&bh, anlage, Kalibrierung::Ausbeute, Kalibrierung::Median, 999, false);
                // Kopien/Teile aus den Schritten oben zaehlen schon vorher als Teil; das neue Teilen ergibt genau einen mehr
                const int teil = teile(nach) - teile(vor);
                const bool ok = nach.verfuegbar == vor.verfuegbar && teil == 1 && std::fabs(nach.wert - vor.wert) < 1e-9;
                out << (ok ? "OK" : "FEHLER") << " Kalibrierung geteilter Sud \"" << e.sudname << "\" (" << anlage << "): verfuegbar "
                    << vor.verfuegbar << " -> " << nach.verfuegbar << ", als Teil markiert " << teil << ", Wert "
                    << vor.wert << " -> " << nach.wert << "\n";
                if (!ok)
                    ++fehler;
                getestet = true;
                break;
            }
        }
        if (!getestet)
            out << "HINWEIS Kalibrierung: kein verwendeter Sud zum Teilen gefunden\n";
    }
    return fehler;
}

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QTextStream err(stderr);

    const QStringList args = app.arguments();
    if (args.size() < 3)
    {
        err << "Aufruf: kbh-dump <datenbank.sqlite> <ausgabe.json> [--no-recalc] [--save]\n";
        return 2;
    }
    const QString dbIn = args.at(1);
    const QString jsonOut = args.at(2);
    const bool recalc = !args.contains(QStringLiteral("--no-recalc"));
    const bool save = args.contains(QStringLiteral("--save"));

    QTemporaryDir tmp;
    QString dbCopy = dbIn;
    if (!save)
    {
        dbCopy = tmp.filePath(QStringLiteral("kbh-dump.sqlite"));
        if (!tmp.isValid() || !QFile::copy(dbIn, dbCopy))
        {
            err << "Datenbank kann nicht kopiert werden: " << dbIn << "\n";
            return 1;
        }
        QFile::setPermissions(dbCopy, QFile::ReadOwner | QFile::WriteOwner);
    }

    int rc = 0;
    {
        Brauhelfer bh(dbCopy);
        if (!bh.connectDatabase())
        {
            err << "Verbindung fehlgeschlagen.\n";
            return 1;
        }
        const bool migriert = bh.databaseVersion() < bh.databaseVersionSupported() && args.contains(QStringLiteral("--migrate"));
        if (migriert)
        {
            // Migration wie in der App (main.cpp), hier auf der Kopie bzw. bei --save auf der Datei selbst
            err << "Migriere Datenbank " << bh.databaseVersion() << " -> " << bh.databaseVersionSupported() << "\n";
            if (!bh.updateDatabase())
            {
                err << "Migration fehlgeschlagen.\n";
                return 1;
            }
        }
        if (bh.databaseVersion() != bh.databaseVersionSupported())
        {
            err << "Datenbankversion " << bh.databaseVersion() << " != unterstuetzt "
                << bh.databaseVersionSupported() << " (--migrate verwenden oder in der App aktualisieren).\n";
            return 1;
        }

        // Export ins Format 2009 (ext-s17): Kopie der (migrierten) Datenbank nach <ausgabe>
        if (args.contains(QStringLiteral("--export2009")) && !save)
        {
            QTextStream out(stdout);
            QString fehler;
            const QStringList verluste = DatenbankExport::verluste(dbCopy, &fehler);
            out << "Verluste beim Export:\n";
            for (const QString& v : verluste)
                out << "  - " << v << "\n";
            const bool ok = DatenbankExport::version2009(dbCopy, jsonOut, &fehler);
            out << (ok ? QStringLiteral("Export 2009 OK: %1\n").arg(jsonOut) : QStringLiteral("Export 2009 FEHLER: %1\n").arg(fehler));
            out.flush();
            bh.disconnectDatabase();
            return ok ? 0 : 3;
        }

        // Spaltenpruefung (Q_ASSERT in Database::setTables greift im Release-Build nicht)
        {
            const QList<QPair<SqlTableModel*, int>> pruefung = {
                {bh.modelSud(), ModelSud::NumCols},
                {bh.modelAusruestung(), ModelAusruestung::NumCols},
                {bh.modelMesswerte(), ModelMesswerte::NumCols},
                {bh.modelGeraete(), ModelGeraete::NumCols},
                {bh.modelSudGeraete(), ModelSudGeraete::NumCols}};
            for (const auto& p : pruefung)
            {
                if (p.first->columnCount() != p.second)
                {
                    err << "Spaltenanzahl passt nicht zum Enum: " << p.first->tableName() << " "
                        << p.first->columnCount() << " != " << p.second << "\n";
                    return 1;
                }
            }
        }

        if (args.contains(QStringLiteral("--rundlauf-malz")) && !save)
        {
            QTextStream out(stdout);
            int fehler = rundlaufMalz(bh, out);
            out.flush();
            bh.discard();
            bh.disconnectDatabase();
            return fehler == 0 ? 0 : 3;
        }

        if (args.contains(QStringLiteral("--rundlauf-wasser")) && !save)
        {
            QTextStream out(stdout);
            int fehler = rundlaufWasser(bh, out);
            out.flush();
            bh.discard();
            bh.disconnectDatabase();
            return fehler == 0 ? 0 : 3;
        }

        if (args.contains(QStringLiteral("--rundlauf-nachiso")) && !save)
        {
            QTextStream out(stdout);
            int fehler = rundlaufNachiso(bh, out);
            out.flush();
            bh.discard();
            bh.disconnectDatabase();
            return fehler == 0 ? 0 : 3;
        }

        if (args.contains(QStringLiteral("--rundlauf-s22")) && !save)
        {
            QTextStream out(stdout);
            int fehler = rundlaufS22(bh, out);
            out.flush();
            bh.discard();
            bh.disconnectDatabase();
            return fehler == 0 ? 0 : 3;
        }

        if (args.contains(QStringLiteral("--rundlauf-farbmalz")) && !save)
        {
            QTextStream out(stdout);
            int fehler = rundlaufFarbmalz(bh, out);
            out.flush();
            bh.discard();
            bh.disconnectDatabase();
            return fehler == 0 ? 0 : 3;
        }

        if (args.contains(QStringLiteral("--rundlauf-kalibrierung")) && !save)
        {
            QTextStream out(stdout);
            int fehler = rundlaufKalibrierung(bh, out);
            out.flush();
            bh.discard();
            bh.disconnectDatabase();
            return fehler == 0 ? 0 : 3;
        }

        if (args.contains(QStringLiteral("--rundlauf-etiketten")))
        {
            QTextStream out(stdout);
            int fehler = rundlaufEtiketten(bh, out);
            out.flush();
            bh.discard();
            bh.disconnectDatabase();
            return fehler == 0 ? 0 : 3;
        }

        if (args.contains(QStringLiteral("--rundlauf-waerme")) && !save)
        {
            QTextStream out(stdout);
            int fehler = rundlaufWaerme(bh, out);
            out.flush();
            bh.discard();
            bh.disconnectDatabase();
            return fehler == 0 ? 0 : 3;
        }

        if (args.contains(QStringLiteral("--rundlauf-vorbereitung")) && !save)
        {
            QTextStream out(stdout);
            int fehler = rundlaufVorbereitung(bh, out);
            out.flush();
            bh.discard();
            bh.disconnectDatabase();
            return fehler == 0 ? 0 : 3;
        }

        if (args.contains(QStringLiteral("--rundlauf-geraete")) && !save)
        {
            QTextStream out(stdout);
            int fehler = rundlaufGeraete(bh, out, migriert);
            out.flush();
            bh.discard();
            bh.disconnectDatabase();
            return fehler == 0 ? 0 : 3;
        }

        if (args.contains(QStringLiteral("--rundlauf-abfuellart")) && !save)
        {
            QTextStream out(stdout);
            int fehler = rundlaufAbfuellart(bh, out);
            out.flush();
            bh.discard();
            bh.disconnectDatabase();
            return fehler == 0 ? 0 : 3;
        }

        if (args.contains(QStringLiteral("--rundlauf-protokoll")) && !save)
        {
            QTextStream out(stdout);
            int fehler = rundlaufProtokoll(bh, out);
            out.flush();
            bh.discard();
            bh.disconnectDatabase();
            return fehler == 0 ? 0 : 3;
        }

        if (args.contains(QStringLiteral("--braumodus")) && !save)
        {
            QFile f(jsonOut);
            if (!f.open(QIODevice::WriteOnly | QIODevice::Text))
            {
                err << "Ausgabe nicht schreibbar: " << jsonOut << "\n";
                return 1;
            }
            QTextStream out(&f);
            out.setEncoding(QStringConverter::Utf8);
            if (args.contains(QStringLiteral("--anlage-standard")))
            {
                ModelAusruestung* ma = bh.modelAusruestung();
                for (int a = 0; a < ma->rowCount(); ++a)
                {
                    ma->setData(a, ModelAusruestung::ColVerfahren, 0);
                    ma->setData(a, ModelAusruestung::ColKuehlart, 0);
                }
            }
            braumodusDump(bh, out);
            out.flush();
            bh.discard();
            bh.disconnectDatabase();
            return 0;
        }

        if (args.contains(QStringLiteral("--rundlauf-braumodus")) && !save)
        {
            QTextStream out(stdout);
            int fehler = rundlaufBraumodus(bh, out);
            out.flush();
            bh.discard();
            bh.disconnectDatabase();
            return fehler == 0 ? 0 : 3;
        }

        if (args.contains(QStringLiteral("--umkehrtest")) && !save)
        {
            QTextStream out(stdout);
            int fehler = umkehrTest(bh, out);
            out.flush();
            bh.discard();
            bh.disconnectDatabase();
            return fehler == 0 ? 0 : 3;
        }

        if (args.contains(QStringLiteral("--rundlauf-hopfen")))
        {
            if (save)
            {
                err << "--rundlauf-hopfen nicht zusammen mit --save.\n";
                return 2;
            }
            QTextStream out(stdout);
            int fehler = rundlaufHopfen(bh, out);
            out << (fehler == 0 ? "Rundlauftest Hopfen: alle OK\n" : QStringLiteral("Rundlauftest Hopfen: %1 Fehler\n").arg(fehler));
            out.flush();
            bh.discard();
            bh.disconnectDatabase();
            return fehler == 0 ? 0 : 3;
        }

        if (recalc)
        {
            for (int row = 0; row < bh.modelSud()->rowCount(); ++row)
                bh.modelSud()->update(row);
        }

        const QList<QPair<QString, SqlTableModel*>> models = {
            {QStringLiteral("Sud"), bh.modelSud()},
            {QStringLiteral("Malzschuettung"), bh.modelMalzschuettung()},
            {QStringLiteral("Hopfengaben"), bh.modelHopfengaben()},
            {QStringLiteral("Hefegaben"), bh.modelHefegaben()},
            {QStringLiteral("WeitereZutatenGaben"), bh.modelWeitereZutatenGaben()},
            {QStringLiteral("Maischplan"), bh.modelMaischplan()},
            {QStringLiteral("Wasseraufbereitung"), bh.modelWasseraufbereitung()},
            {QStringLiteral("Schnellgaerverlauf"), bh.modelSchnellgaerverlauf()},
            {QStringLiteral("Hauptgaerverlauf"), bh.modelHauptgaerverlauf()},
            {QStringLiteral("Nachgaerverlauf"), bh.modelNachgaerverlauf()},
            {QStringLiteral("Ausruestung"), bh.modelAusruestung()},
            {QStringLiteral("Malz"), bh.modelMalz()},
            {QStringLiteral("Hopfen"), bh.modelHopfen()},
            {QStringLiteral("Hefe"), bh.modelHefe()},
            {QStringLiteral("WeitereZutaten"), bh.modelWeitereZutaten()},
            {QStringLiteral("Wasser"), bh.modelWasser()},
            {QStringLiteral("Messwerte"), bh.modelMesswerte()},
            {QStringLiteral("Geraete"), bh.modelGeraete()},
            {QStringLiteral("SudGeraete"), bh.modelSudGeraete()},
        };

        QJsonObject root;
        root.insert(QStringLiteral("_databaseVersion"), bh.databaseVersion());
        root.insert(QStringLiteral("_recalc"), recalc);
        for (const auto& m : models)
            root.insert(m.first, dumpModel(m.second));

        QFile out(jsonOut);
        if (out.open(QIODevice::WriteOnly | QIODevice::Truncate))
        {
            out.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
        }
        else
        {
            err << "Ausgabe kann nicht geschrieben werden: " << jsonOut << "\n";
            rc = 1;
        }

        if (save)
        {
            if (!bh.save() && bh.isDirty())
            {
                err << "Speichern fehlgeschlagen.\n";
                rc = 1;
            }
        }
        else
        {
            bh.discard();
        }
        bh.disconnectDatabase();
    }
    return rc;
}
