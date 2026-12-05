#include "datenbankexport.h"
#include <QFile>
#include <QFileInfo>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace
{

// Eigene Verbindung (nicht "kbh"), wird am Ende wieder entfernt
class Verbindung
{
public:
    Verbindung(const QString &name, const QString &pfad, bool lesend) :
        mName(name)
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), mName);
        db.setDatabaseName(pfad);
        if (lesend)
            db.setConnectOptions(QStringLiteral("QSQLITE_OPEN_READONLY"));
        mOk = db.open();
        if (!mOk)
            mFehler = db.lastError().text();
    }
    ~Verbindung()
    {
        {
            QSqlDatabase db = QSqlDatabase::database(mName, false);
            if (db.isOpen())
                db.close();
        }
        QSqlDatabase::removeDatabase(mName);
    }
    QSqlDatabase db() const { return QSqlDatabase::database(mName, false); }
    bool ok() const { return mOk; }
    QString fehler() const { return mFehler; }

private:
    QString mName;
    bool mOk;
    QString mFehler;
};

bool hatTabelle(const QSqlDatabase &db, const QString &tabelle)
{
    QSqlQuery q(db);
    q.prepare(QStringLiteral("SELECT name FROM sqlite_master WHERE type='table' AND name=?"));
    q.addBindValue(tabelle);
    return q.exec() && q.next();
}

bool hatSpalte(const QSqlDatabase &db, const QString &tabelle, const QString &spalte)
{
    QSqlQuery q(db);
    if (!q.exec(QStringLiteral("PRAGMA table_info(%1)").arg(tabelle)))
        return false;
    while (q.next())
        if (q.value(1).toString().compare(spalte, Qt::CaseInsensitive) == 0)
            return true;
    return false;
}

int anzahl(const QSqlDatabase &db, const QString &sql)
{
    QSqlQuery q(db);
    if (!q.exec(sql) || !q.next())
        return 0;
    return q.value(0).toInt();
}

int version(const QSqlDatabase &db)
{
    QSqlQuery q(db);
    if (!q.exec(QStringLiteral("SELECT db_Version FROM Global")) || !q.next())
        return -1;
    return q.value(0).toInt();
}

} // namespace

QList<QPair<QString, QString>> DatenbankExport::neueSpalten()
{
    return {
        // 2010
        {QStringLiteral("Sud"), QStringLiteral("berechnungsArtMalz")},
        {QStringLiteral("Sud"), QStringLiteral("berechnungsArtWasser")},
        {QStringLiteral("Sud"), QStringLiteral("WasserPreset")},
        {QStringLiteral("Sud"), QStringLiteral("FaktorNachguss")},
        {QStringLiteral("Sud"), QStringLiteral("NachisoModell")},
        {QStringLiteral("Sud"), QStringLiteral("Abfuellart")},
        {QStringLiteral("Sud"), QStringLiteral("ZuckerProLiter")},
        {QStringLiteral("Ausruestung"), QStringLiteral("Treberaufnahme")},
        // 2011
        {QStringLiteral("Sud"), QStringLiteral("Aussentemperatur")},
        {QStringLiteral("Sud"), QStringLiteral("WhirlpoolDeckel")},
        {QStringLiteral("Ausruestung"), QStringLiteral("WhirlpoolFaktor")},
        // 2012
        {QStringLiteral("Maischplan"), QStringLiteral("Malze")},
        // 2013
        {QStringLiteral("Ausruestung"), QStringLiteral("Heizleistung")},
        {QStringLiteral("Hefe"), QStringLiteral("VergaerungsgradEigen")},
        // 2014
        {QStringLiteral("Geraete"), QStringLiteral("Art")},
        {QStringLiteral("Geraete"), QStringLiteral("Anzahl")},
        {QStringLiteral("Geraete"), QStringLiteral("Volumen")},
        {QStringLiteral("Geraete"), QStringLiteral("DurchmesserOben")},
        {QStringLiteral("Geraete"), QStringLiteral("DurchmesserUnten")},
        {QStringLiteral("Geraete"), QStringLiteral("Hoehe")},
        {QStringLiteral("Geraete"), QStringLiteral("Material")},
        {QStringLiteral("Geraete"), QStringLiteral("MaxTemperatur")},
        {QStringLiteral("Geraete"), QStringLiteral("Leistung")},
        {QStringLiteral("Geraete"), QStringLiteral("Wirkungsgrad")},
        {QStringLiteral("Geraete"), QStringLiteral("Einsatz")},
        {QStringLiteral("Geraete"), QStringLiteral("Reinigung")},
        {QStringLiteral("Geraete"), QStringLiteral("Desinfizieren")},
        {QStringLiteral("Geraete"), QStringLiteral("Beschreibung")},
        {QStringLiteral("Ausruestung"), QStringLiteral("Verfahren")},
        {QStringLiteral("Ausruestung"), QStringLiteral("Kuehlart")},
        {QStringLiteral("Ausruestung"), QStringLiteral("FuellgradGaerung")},
        {QStringLiteral("Ausruestung"), QStringLiteral("FuellgradUmfuellen")},
        {QStringLiteral("Ausruestung"), QStringLiteral("Kurzbeschreibung")},
        // 2015
        {QStringLiteral("Sud"), QStringLiteral("Flaschen")}};
}

QStringList DatenbankExport::neueTabellen()
{
    return {QStringLiteral("Messwerte"), QStringLiteral("AusruestungHistorie"), QStringLiteral("SudGeraete")};
}

QStringList DatenbankExport::verluste(const QString &quelle, QString *fehler)
{
    QStringList liste;
    Verbindung v(QStringLiteral("kbh-export-pruefung"), quelle, true);
    if (!v.ok())
    {
        if (fehler)
            *fehler = v.fehler();
        return liste;
    }
    const QSqlDatabase db = v.db();
    auto zeile = [&](int n, const QString &text) {
        if (n > 0)
            liste << text.arg(n);
    };
    auto spalte = [&](const QString &tabelle, const QString &sp, const QString &bedingung, const QString &text) {
        if (hatSpalte(db, tabelle, sp))
            zeile(anzahl(db, QStringLiteral("SELECT COUNT(*) FROM %1 WHERE %2").arg(tabelle, bedingung)), text);
    };
    if (hatTabelle(db, QStringLiteral("Messwerte")))
        zeile(anzahl(db, QStringLiteral("SELECT COUNT(*) FROM Messwerte")),
              tr("Messwerte aus Brauprotokoll und Braumodus: %1 (die Werte in den Braudaten bleiben)"));
    if (hatTabelle(db, QStringLiteral("AusruestungHistorie")))
        zeile(anzahl(db, QStringLiteral("SELECT COUNT(*) FROM AusruestungHistorie")), tr("Einträge im Kalibrierverlauf der Anlagen: %1"));
    if (hatTabelle(db, QStringLiteral("SudGeraete")))
        zeile(anzahl(db, QStringLiteral("SELECT COUNT(*) FROM SudGeraete")), tr("Zuordnungen der am Brautag eingesetzten Geräte: %1"));
    zeile(anzahl(db, QStringLiteral("SELECT COUNT(*) FROM Sud WHERE berechnungsArtHopfen=2")),
          tr("Sude mit Hopfen-Berechnung „Mengen fest, IBU berechnet“: %1 → „Keine“ (Mengen und IBU bleiben als feste Werte)"));
    spalte(QStringLiteral("Sud"), QStringLiteral("berechnungsArtMalz"), QStringLiteral("berechnungsArtMalz<>0"),
           tr("Sude mit Malz-Berechnung „Mengen fest“: %1"));
    spalte(QStringLiteral("Sud"), QStringLiteral("berechnungsArtWasser"), QStringLiteral("berechnungsArtWasser<>0"),
           tr("Sude mit Wasser-Berechnung über Faktoren bzw. „Rezept nachbrauen“: %1 (Nachguss-Faktor, Voreinstellung)"));
    spalte(QStringLiteral("Sud"), QStringLiteral("NachisoModell"), QStringLiteral("NachisoModell<>0"),
           tr("Sude mit Modell „Whirlpool mit Abkühlkurve“: %1 (inkl. Außentemperatur und Deckel)"));
    spalte(QStringLiteral("Sud"), QStringLiteral("Abfuellart"), QStringLiteral("Abfuellart<>0"),
           tr("Sude mit gewählter Abfüllart bzw. Zucker je Liter: %1"));
    spalte(QStringLiteral("Sud"), QStringLiteral("Aussentemperatur"), QStringLiteral("Aussentemperatur IS NOT NULL AND NachisoModell=0"),
           tr("Sude mit Außentemperatur: %1"));
    spalte(QStringLiteral("Maischplan"), QStringLiteral("Malze"), QStringLiteral("Malze IS NOT NULL AND Malze<>''"),
           tr("Maischplan-Zeilen mit zugeordneten Malzen: %1 (Farbmalz-Zugabe; der Malzanteil der Zeile bleibt)"));
    spalte(QStringLiteral("Ausruestung"), QStringLiteral("Treberaufnahme"), QStringLiteral("ABS(Treberaufnahme-0.96)>1e-9"),
           tr("Anlagen mit eigener Treberaufnahme: %1 (das Original rechnet mit 0,96 L/kg)"));
    spalte(QStringLiteral("Ausruestung"), QStringLiteral("WhirlpoolFaktor"), QStringLiteral("ABS(WhirlpoolFaktor-1)>1e-9"),
           tr("Anlagen mit kalibriertem Abkühlfaktor: %1"));
    spalte(QStringLiteral("Ausruestung"), QStringLiteral("Heizleistung"), QStringLiteral("Heizleistung IS NOT NULL"),
           tr("Anlagen mit Heizleistung: %1"));
    spalte(QStringLiteral("Hefe"), QStringLiteral("VergaerungsgradEigen"), QStringLiteral("VergaerungsgradEigen IS NOT NULL"),
           tr("Hefen mit eigenem Vergärungsgrad: %1"));
    spalte(QStringLiteral("Geraete"), QStringLiteral("Art"), QStringLiteral("Art<>0 OR Anzahl<>1 OR Volumen IS NOT NULL OR Leistung IS NOT NULL OR Einsatz<>0 "
                                                                            "OR Material IS NOT NULL OR (Beschreibung IS NOT NULL AND Beschreibung<>'')"),
           tr("Geräte mit Angaben zu Art, Anzahl, Maßen, Material, Leistung oder Einsatz: %1 (die Bezeichnung bleibt)"));
    spalte(QStringLiteral("Ausruestung"), QStringLiteral("Verfahren"), QStringLiteral("Verfahren<>0 OR Kuehlart<>0 OR ABS(FuellgradGaerung-80)>1e-9 "
                                                                                    "OR ABS(FuellgradUmfuellen-90)>1e-9 OR (Kurzbeschreibung IS NOT NULL AND Kurzbeschreibung<>'')"),
           tr("Anlagen mit Verfahren, Kühlart, Füllgraden oder Kurzbeschreibung: %1"));
    spalte(QStringLiteral("Sud"), QStringLiteral("Flaschen"), QStringLiteral("Flaschen IS NOT NULL AND Flaschen<>''"),
           tr("Sude mit abgefüllten Flaschen je Größe: %1"));
    return liste;
}

bool DatenbankExport::version2009(const QString &quelle, const QString &ziel, QString *fehler)
{
    auto fehlschlag = [&](const QString &text) {
        if (fehler)
            *fehler = text;
        return false;
    };
    if (QFileInfo(quelle).canonicalFilePath() == QFileInfo(ziel).canonicalFilePath() && QFileInfo::exists(ziel))
        return fehlschlag(tr("Ziel und Quelle sind dieselbe Datei."));
    if (QFile::exists(ziel) && !QFile::remove(ziel))
        return fehlschlag(tr("Zieldatei kann nicht überschrieben werden: %1").arg(ziel));
    if (!QFile::copy(quelle, ziel))
        return fehlschlag(tr("Datenbank kann nicht kopiert werden: %1").arg(ziel));
    QFile::setPermissions(ziel, QFile::ReadOwner | QFile::WriteOwner);

    QString text;
    {
        Verbindung v(QStringLiteral("kbh-export"), ziel, false);
        if (!v.ok())
        {
            text = v.fehler();
        }
        else
        {
            QSqlDatabase db = v.db();
            const int ver = version(db);
            if (ver < 2010)
            {
                text = tr("Die Datenbank hat bereits Version %1.").arg(ver);
            }
            else
            {
                QStringList befehle;
                if (hatSpalte(db, QStringLiteral("Sud"), QStringLiteral("berechnungsArtHopfen")))
                    befehle << QStringLiteral("UPDATE Sud SET berechnungsArtHopfen=-1 WHERE berechnungsArtHopfen=2");
                for (const QString &t : neueTabellen())
                    befehle << QStringLiteral("DROP TABLE IF EXISTS %1").arg(t);
                const auto spalten = neueSpalten();
                for (int i = spalten.size() - 1; i >= 0; --i)
                    if (hatSpalte(db, spalten[i].first, spalten[i].second))
                        befehle << QStringLiteral("ALTER TABLE %1 DROP COLUMN %2").arg(spalten[i].first, spalten[i].second);
                befehle << QStringLiteral("UPDATE Global SET db_Version=2009");
                db.transaction();
                for (const QString &sql : befehle)
                {
                    QSqlQuery q(db);
                    if (!q.exec(sql))
                    {
                        text = tr("Fehler bei „%1“: %2").arg(sql, q.lastError().text());
                        break;
                    }
                }
                if (text.isEmpty())
                {
                    if (!db.commit())
                        text = db.lastError().text();
                }
                else
                {
                    db.rollback();
                }
                if (text.isEmpty())
                {
                    QSqlQuery q(db);
                    q.exec(QStringLiteral("VACUUM"));
                    if (version(db) != 2009)
                        text = tr("Versionsnummer wurde nicht gesetzt.");
                }
            }
        }
    }
    if (!text.isEmpty())
    {
        QFile::remove(ziel);
        return fehlschlag(text);
    }
    return true;
}
