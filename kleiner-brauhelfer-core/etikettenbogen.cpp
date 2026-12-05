#include "etikettenbogen.h"
#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <cmath>

static QString tr(const char *s)
{
    return QCoreApplication::translate("Etikettenbogen", s);
}

QPointF Etikettenbogen::position(int index) const
{
    return QPointF(randLinks + (spalte(index) - 1) * (breite + abstandHor),
                   randOben + (zeile(index) - 1) * (hoehe + abstandVert));
}

int Etikettenbogen::index(int zeile, int spalte) const
{
    if (spalten <= 0)
        return 0;
    return (qMax(1, zeile) - 1) * spalten + (qBound(1, spalte, spalten) - 1);
}

int Etikettenbogen::zeile(int index) const
{
    return spalten > 0 ? index / spalten + 1 : 1;
}

int Etikettenbogen::spalte(int index) const
{
    return spalten > 0 ? index % spalten + 1 : 1;
}

double Etikettenbogen::randRechts() const
{
    return papierBreite - randLinks - spalten * breite - qMax(0, spalten - 1) * abstandHor;
}

double Etikettenbogen::randUnten() const
{
    return papierHoehe - randOben - zeilen * hoehe - qMax(0, zeilen - 1) * abstandVert;
}

bool Etikettenbogen::gueltig() const
{
    return breite > 0.0 && hoehe > 0.0 && spalten > 0 && zeilen > 0 && papierBreite > 0.0 && papierHoehe > 0.0;
}

QStringList Etikettenbogen::warnungen(double mindestRand) const
{
    QStringList w;
    const QLocale loc;
    if (!gueltig())
    {
        w << tr("Etikettgröße, Spalten und Zeilen müssen größer als 0 sein.");
        return w;
    }
    const double toleranz = 0.05;
    if (randRechts() < -toleranz)
        w << tr("Das Raster ist %1 mm breiter als das Papier.").arg(loc.toString(-randRechts(), 'f', 1));
    if (randUnten() < -toleranz)
        w << tr("Das Raster ist %1 mm höher als das Papier.").arg(loc.toString(-randUnten(), 'f', 1));
    const double minimal = std::min({randOben, randLinks, randRechts(), randUnten()});
    if (minimal < mindestRand && w.isEmpty())
        w << tr("Etiketten reichen bis %1 mm an die Papierkante. Drucker drucken meist erst ab 3–5 mm vom Rand: "
                "wichtige Inhalte mit ≥ %2 mm Abstand zum Etikettenrand gestalten.")
                 .arg(loc.toString(std::max(0.0, minimal), 'f', 1), loc.toString(mindestRand, 'f', 0));
    return w;
}

int Etikettenbogen::seiten(int anzahl, int start) const
{
    const int n = proBogen();
    if (anzahl <= 0 || n <= 0)
        return 0;
    start = qBound(0, start, n - 1);
    const int ersteSeite = n - start;
    if (anzahl <= ersteSeite)
        return 1;
    return 1 + (anzahl - ersteSeite + n - 1) / n;
}

QString Etikettenbogen::beschreibung() const
{
    const QLocale loc;
    auto mm = [&](double v) { return loc.toString(v, 'f', std::fabs(v - std::round(v)) < 1e-6 ? 0 : 1); };
    QString papier = (std::fabs(papierBreite - 210.0) < 0.5 && std::fabs(papierHoehe - 297.0) < 0.5)
                         ? QStringLiteral("A4")
                         : QStringLiteral("%1 × %2 mm").arg(mm(papierBreite), mm(papierHoehe));
    return QStringLiteral("%1 · %2 × %3 mm · %4 × %5 = %6")
        .arg(papier, mm(breite), mm(hoehe))
        .arg(spalten).arg(zeilen).arg(proBogen());
}

QList<Etikettenbogen> Etikettenbogen::mitgeliefert()
{
    // A4 hoch, Raster ohne Zwischenabstand, Restfläche gleichmäßig oben/unten
    auto a4 = [](double b, double h, int s, int z) {
        Etikettenbogen e;
        e.breite = b;
        e.hoehe = h;
        e.spalten = s;
        e.zeilen = z;
        e.randLinks = std::max(0.0, (210.0 - s * b) / 2.0);
        e.randOben = std::max(0.0, (297.0 - z * h) / 2.0);
        e.name = QStringLiteral("A4 %1 × %2 mm (%3 × %4)")
                     .arg(QLocale().toString(b, 'f', std::fabs(b - std::round(b)) < 1e-6 ? 0 : 1),
                          QLocale().toString(h, 'f', std::fabs(h - std::round(h)) < 1e-6 ? 0 : 1))
                     .arg(s).arg(z);
        return e;
    };
    return {a4(70.0, 36.0, 3, 8), a4(70.0, 37.0, 3, 8), a4(70.0, 42.3, 3, 7), a4(105.0, 37.0, 2, 8),
            a4(105.0, 48.0, 2, 6), a4(105.0, 74.0, 2, 4), a4(210.0, 297.0, 1, 1)};
}

QList<Etikettenbogen> Etikettenbogen::ausJson(const QString &json)
{
    QList<Etikettenbogen> liste;
    const QJsonArray arr = QJsonDocument::fromJson(json.toUtf8()).array();
    for (const QJsonValue &v : arr)
    {
        const QJsonObject o = v.toObject();
        Etikettenbogen e;
        e.name = o.value(QStringLiteral("name")).toString();
        e.papierBreite = o.value(QStringLiteral("papierBreite")).toDouble(210.0);
        e.papierHoehe = o.value(QStringLiteral("papierHoehe")).toDouble(297.0);
        e.breite = o.value(QStringLiteral("breite")).toDouble();
        e.hoehe = o.value(QStringLiteral("hoehe")).toDouble();
        e.spalten = o.value(QStringLiteral("spalten")).toInt();
        e.zeilen = o.value(QStringLiteral("zeilen")).toInt();
        e.randOben = o.value(QStringLiteral("randOben")).toDouble();
        e.randLinks = o.value(QStringLiteral("randLinks")).toDouble();
        e.abstandHor = o.value(QStringLiteral("abstandHor")).toDouble();
        e.abstandVert = o.value(QStringLiteral("abstandVert")).toDouble();
        e.eigen = true;
        if (!e.name.isEmpty())
            liste.append(e);
    }
    return liste;
}

QString Etikettenbogen::zuJson(const QList<Etikettenbogen> &liste)
{
    QJsonArray arr;
    for (const Etikettenbogen &e : liste)
    {
        QJsonObject o;
        o.insert(QStringLiteral("name"), e.name);
        o.insert(QStringLiteral("papierBreite"), e.papierBreite);
        o.insert(QStringLiteral("papierHoehe"), e.papierHoehe);
        o.insert(QStringLiteral("breite"), e.breite);
        o.insert(QStringLiteral("hoehe"), e.hoehe);
        o.insert(QStringLiteral("spalten"), e.spalten);
        o.insert(QStringLiteral("zeilen"), e.zeilen);
        o.insert(QStringLiteral("randOben"), e.randOben);
        o.insert(QStringLiteral("randLinks"), e.randLinks);
        o.insert(QStringLiteral("abstandHor"), e.abstandHor);
        o.insert(QStringLiteral("abstandVert"), e.abstandVert);
        arr.append(o);
    }
    return QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Compact));
}
