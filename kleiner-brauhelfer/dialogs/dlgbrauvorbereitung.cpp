#include "dlgbrauvorbereitung.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QLocale>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>
#include <cmath>
#include "brauhelfer.h"
#include "sudobject.h"
#include "commands/undostack.h"
#include "commands/setmesswertcommand.h"
#include "commands/setmodeldatacommand.h"
#include "dialogs/dlgstueckliste.h"

extern Brauhelfer* bh;

namespace
{
enum Spalte { SpGeraet, SpArt, SpVorhanden, SpEinsetzen, SpEinsatz0 };

QString zahl(double w, int dez)
{
    return QLocale().toString(w, 'f', dez);
}

QString uhr(const QDateTime &dt)
{
    return dt.isValid() ? QLocale().toString(dt.time(), QStringLiteral("hh:mm")) : QStringLiteral("–");
}
}

DlgBrauvorbereitung::DlgBrauvorbereitung(SudObject *sud, const QList<Brauablauf::Schritt> &schritte, const Brauablauf::Einstellungen &e,
                                         bool gesperrt, bool anlageWaehlbar, QWidget *parent) :
    QDialog(parent),
    mSud(sud),
    mSchritte(schritte),
    mEinstellungen(e),
    mGesperrt(gesperrt),
    mAnlageWaehlbar(anlageWaehlbar && !gesperrt),
    mAnlageGeaendert(false),
    mAufbau(false),
    mAnlageRow(-1)
{
    setWindowTitle(tr("Brautag vorbereiten – %1").arg(mSud->getSudname()));
    resize(1000, 720);
    QVBoxLayout *layout = new QVBoxLayout(this);
    mTabs = new QTabWidget(this);
    mTabs->addTab(seiteUebersicht(), tr("Übersicht"));
    mTabs->addTab(seiteGeraete(), tr("Geräte je Brauschritt"));
    mTabs->addTab(seiteCheckliste(), tr("Checkliste vor Schritt 1"));
    layout->addWidget(mTabs, 1);
    mLblWarnungen = new QLabel(this);
    mLblWarnungen->setWordWrap(true);
    mLblWarnungen->setTextFormat(Qt::RichText);
    layout->addWidget(mLblWarnungen);
    QDialogButtonBox *buttons = new QDialogButtonBox(this);
    if (mGesperrt)
    {
        buttons->addButton(QDialogButtonBox::Close);
    }
    else
    {
        QPushButton *beginnen = buttons->addButton(tr("Übernehmen und Brautag beginnen"), QDialogButtonBox::AcceptRole);
        beginnen->setDefault(true);
        buttons->addButton(tr("Schließen ohne Übernehmen"), QDialogButtonBox::RejectRole);
    }
    connect(buttons, &QDialogButtonBox::accepted, this, &DlgBrauvorbereitung::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &DlgBrauvorbereitung::reject);
    layout->addWidget(buttons);
    aufbauen();
}

QWidget *DlgBrauvorbereitung::seiteUebersicht()
{
    QScrollArea *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    QWidget *w = new QWidget();
    QVBoxLayout *l = new QVBoxLayout(w);
    QHBoxLayout *kopf = new QHBoxLayout();
    kopf->addWidget(new QLabel(tr("Brauanlage:"), w));
    mCbAnlage = new QComboBox(w);
    mCbAnlage->setMinimumWidth(260);
    mCbAnlage->setEnabled(mAnlageWaehlbar);
    mCbAnlage->setToolTip(mAnlageWaehlbar ? tr("Die Brauanlage dieses Suds; eine Änderung rechnet das Rezept mit den Werten der Anlage neu.")
                                          : tr("Nach Beginn des Brautags (oder bei gebrautem Sud) nicht mehr änderbar."));
    connect(mCbAnlage, &QComboBox::currentIndexChanged, this, &DlgBrauvorbereitung::anlageGewaehlt);
    kopf->addWidget(mCbAnlage);
    mBtnStueckliste = new QPushButton(tr("Stückliste…"), w);
    mBtnStueckliste->setAutoDefault(false);
    connect(mBtnStueckliste, &QPushButton::clicked, this, [this]() {
        if (mAnlageRow >= 0)
        {
            DlgStueckliste dlg(mAnlageRow, this);
            dlg.exec();
        }
    });
    kopf->addWidget(mBtnStueckliste);
    kopf->addStretch(1);
    l->addLayout(kopf);
    mLblAnlage = new QLabel(w);
    mLblAnlage->setWordWrap(true);
    l->addWidget(mLblAnlage);
    mLblRezept = new QLabel(w);
    mLblRezept->setTextFormat(Qt::RichText);
    mLblRezept->setWordWrap(true);
    l->addWidget(mLblRezept);
    mLblZeitplan = new QLabel(w);
    mLblZeitplan->setTextFormat(Qt::RichText);
    mLblZeitplan->setWordWrap(true);
    l->addWidget(mLblZeitplan);
    mLblBedarf = new QLabel(w);
    mLblBedarf->setTextFormat(Qt::RichText);
    mLblBedarf->setWordWrap(true);
    l->addWidget(mLblBedarf);
    // ext-s18c: DMS (Konzept 8.2/8.3)
    mLblDms = new QLabel(w);
    mLblDms->setTextFormat(Qt::RichText);
    mLblDms->setWordWrap(true);
    l->addWidget(mLblDms);
    mDeckelZeile = new QWidget(w);
    QHBoxLayout *deckel = new QHBoxLayout(mDeckelZeile);
    deckel->setContentsMargins(0, 0, 0, 0);
    deckel->addWidget(new QLabel(tr("Behälter nach dem Ausschlagen:"), mDeckelZeile));
    mCbDeckel = new QComboBox(mDeckelZeile);
    mCbDeckel->addItem(tr("sofort zu (Standard)"));
    mCbDeckel->addItem(tr("offen bis"));
    mCbDeckel->setToolTip(tr("Standard ist „sofort zu“: Infektionsgefahr wiegt schwerer als DMS. "
                             "Offen lassen treibt DMS aus, solange die Würze heiß ist."));
    deckel->addWidget(mCbDeckel);
    mSbDeckel = new QSpinBox(mDeckelZeile);
    mSbDeckel->setRange(60, 99);
    mSbDeckel->setValue(80);
    mSbDeckel->setSuffix(QStringLiteral(" °C"));
    deckel->addWidget(mSbDeckel);
    deckel->addStretch(1);
    connect(mCbDeckel, &QComboBox::currentIndexChanged, this, &DlgBrauvorbereitung::deckelGeaendert);
    connect(mSbDeckel, &QSpinBox::editingFinished, this, &DlgBrauvorbereitung::deckelGeaendert);
    l->addWidget(mDeckelZeile);
    l->addStretch(1);
    scroll->setWidget(w);
    return scroll;
}

QWidget *DlgBrauvorbereitung::seiteGeraete()
{
    QWidget *w = new QWidget(this);
    QVBoxLayout *l = new QVBoxLayout(w);
    QLabel *hilfe = new QLabel(tr("Vorschlag aus dem Standard-Einsatz der Geräte (Ausrüstung). Haken je Brauschritt und die Anzahl sind für diesen Brautag änderbar. "
                                  "Die Zahl der Behälter wird aus Anstell- bzw. Läuterwürze und den Füllgraden der Anlage vorgeschlagen."), w);
    hilfe->setWordWrap(true);
    l->addWidget(hilfe);
    mTabelle = new QTableWidget(w);
    QStringList kopf{tr("Gerät"), tr("Art"), tr("Vorhanden"), tr("Einsetzen")};
    for (int i = 0; i < ModelGeraete::AnzahlEinsatz; ++i)
        kopf << ModelGeraete::einsatzText(1 << i);
    mTabelle->setColumnCount(kopf.size());
    mTabelle->setHorizontalHeaderLabels(kopf);
    mTabelle->verticalHeader()->hide();
    mTabelle->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    mTabelle->horizontalHeader()->setSectionResizeMode(SpGeraet, QHeaderView::Stretch);
    mTabelle->setSelectionMode(QAbstractItemView::NoSelection);
    connect(mTabelle, &QTableWidget::itemChanged, this, [this](QTableWidgetItem *item) {
        if (mAufbau || !item || item->column() < SpEinsatz0)
            return;
        const int i = item->row();
        const int bit = 1 << (item->column() - SpEinsatz0);
        if (item->checkState() == Qt::Checked)
            mZuordnung[i].einsatz |= bit;
        else
            mZuordnung[i].einsatz &= ~bit;
        if (mZuordnung[i].einsatz != 0 && mZuordnung[i].anzahl == 0)
        {
            mZuordnung[i].anzahl = mZuordnung[i].vorhanden;
            if (QSpinBox *sb = qobject_cast<QSpinBox*>(mTabelle->cellWidget(i, SpEinsetzen)))
            {
                mAufbau = true;
                sb->setValue(mZuordnung[i].anzahl);
                mAufbau = false;
            }
        }
        auswertungAktualisieren();
        checklisteAufbauen();
    });
    l->addWidget(mTabelle, 1);
    mLblBedarfGeraete = new QLabel(w);
    mLblBedarfGeraete->setTextFormat(Qt::RichText);
    mLblBedarfGeraete->setWordWrap(true);
    l->addWidget(mLblBedarfGeraete);
    QHBoxLayout *knoepfe = new QHBoxLayout();
    QPushButton *btnVorschlag = new QPushButton(tr("Vorschlag wiederherstellen"), w);
    btnVorschlag->setAutoDefault(false);
    btnVorschlag->setEnabled(!mGesperrt);
    connect(btnVorschlag, &QPushButton::clicked, this, [this]() {
        mZuordnung = Brauvorbereitung::vorschlag(bh, mSud->row(), mAnlageRow);
        tabelleAufbauen();
        auswertungAktualisieren();
        checklisteAufbauen();
    });
    knoepfe->addWidget(btnVorschlag);
    QPushButton *btnBedarf = new QPushButton(tr("Behälterzahl nach Bedarf"), w);
    btnBedarf->setAutoDefault(false);
    btnBedarf->setEnabled(!mGesperrt);
    btnBedarf->setToolTip(tr("Anzahl der Gär- und Zwischenbehälter aus Würzemenge und Füllgrad neu vorschlagen"));
    connect(btnBedarf, &QPushButton::clicked, this, [this]() {
        Brauvorbereitung::behaelterAnpassen(mZuordnung, bh, mSud->row(), mAnlageRow);
        tabelleAufbauen();
        auswertungAktualisieren();
        checklisteAufbauen();
    });
    knoepfe->addWidget(btnBedarf);
    knoepfe->addStretch(1);
    l->addLayout(knoepfe);
    return w;
}

QWidget *DlgBrauvorbereitung::seiteCheckliste()
{
    QWidget *w = new QWidget(this);
    QVBoxLayout *l = new QVBoxLayout(w);
    QLabel *hilfe = new QLabel(tr("Abhaken, was erledigt ist. Die Haken werden sofort im Brauprotokoll vermerkt; "
                                  "erledigte Punkte erscheinen im Braumodus nicht mehr als Nebenaufgabe."), w);
    hilfe->setWordWrap(true);
    l->addWidget(hilfe);
    mListe = new QListWidget(w);
    QFont f = mListe->font();
    f.setPointSizeF(f.pointSizeF() * 1.25);
    mListe->setFont(f);
    mListe->setSpacing(3);
    connect(mListe, &QListWidget::itemChanged, this, &DlgBrauvorbereitung::punktGeaendert);
    l->addWidget(mListe, 1);
    return w;
}

void DlgBrauvorbereitung::aufbauen()
{
    mAufbau = true;
    mAnlageRow = Brauvorbereitung::anlageZeile(bh, mSud->row());
    mCbAnlage->clear();
    ModelAusruestung *ma = bh->modelAusruestung();
    for (int r = 0; r < ma->rowCount(); ++r)
    {
        if (ma->data(r, ModelAusruestung::ColDeleted).toBool())
            continue;
        mCbAnlage->addItem(ma->data(r, ModelAusruestung::ColName).toString(), r);
        if (r == mAnlageRow)
            mCbAnlage->setCurrentIndex(mCbAnlage->count() - 1);
    }
    if (mAnlageRow < 0)
        mCbAnlage->setCurrentIndex(-1);
    mAufbau = false;
    mZuordnung = Brauvorbereitung::zuordnung(bh, mSud->row(), mAnlageRow);
    uebersichtAufbauen();
    tabelleAufbauen();
    auswertungAktualisieren();
    checklisteAufbauen();
}

void DlgBrauvorbereitung::anlageGewaehlt(int index)
{
    if (mAufbau || index < 0 || mGesperrt)
        return;
    const QString name = mCbAnlage->itemText(index);
    if (name == mSud->getValue(ModelSud::ColAnlage).toString())
        return;
    gUndoStack->push(new SetModelDataCommand(bh->modelSud(), mSud->row(), ModelSud::ColAnlage, name));
    mAnlageGeaendert = true;
    // Ablauf (Sollmengen, Zeiten) haengt an der Anlage
    mSchritte = Brauablauf::erzeugen(bh, mSud->row(), mEinstellungen);
    aufbauen();
}

void DlgBrauvorbereitung::uebersichtAufbauen()
{
    ModelAusruestung *ma = bh->modelAusruestung();
    mBtnStueckliste->setEnabled(mAnlageRow >= 0);
    if (mAnlageRow >= 0)
    {
        QString t = ma->data(mAnlageRow, ModelAusruestung::ColKurzbeschreibung).toString().trimmed();
        if (!t.isEmpty())
            t += QStringLiteral("\n");
        t += tr("Verfahren: %1 · Kühlung: %2")
                 .arg(ModelAusruestung::verfahrenText(ma->data(mAnlageRow, ModelAusruestung::ColVerfahren).toInt()),
                      ModelAusruestung::kuehlartText(ma->data(mAnlageRow, ModelAusruestung::ColKuehlart).toInt()));
        mLblAnlage->setText(t);
    }
    else
    {
        mLblAnlage->setText(tr("Keine Brauanlage gewählt."));
    }

    // Rezeptkennzahlen
    auto v = [this](int col) { return mSud->getValue(col).toDouble(); };
    auto zeile = [](const QString &name, const QString &wert) {
        return QStringLiteral("<tr><td style='padding-right:16px;'>%1</td><td><b>%2</b></td></tr>").arg(name.toHtmlEscaped(), wert);
    };
    QString einmaischen;
    ProxyModel *mp = mSud->modelMaischplan();
    if (mp->rowCount() > 0 && static_cast<Brauhelfer::RastTyp>(mp->data(0, ModelMaischplan::ColTyp).toInt()) == Brauhelfer::RastTyp::Einmaischen)
    {
        const double menge = mp->data(0, ModelMaischplan::ColMengeWasser).toDouble();
        const double temp = mp->data(0, ModelMaischplan::ColTempWasser).toDouble();
        const QString t = zahl(temp, qFuzzyCompare(temp, std::round(temp)) ? 0 : 1);
        // eigene Menge nur, wenn nicht der ganze Hauptguss zum Einmaischen dient
        einmaischen = qAbs(menge - v(ModelSud::Colerg_WHauptguss)) < 0.05
                ? tr("Einmaischen bei %1 °C").arg(t)
                : tr("davon %1 L bei %2 °C einmaischen").arg(zahl(menge, 1), t);
    }
    QString s = QStringLiteral("<h3>%1</h3><table>").arg(tr("Rezept"));
    s += zeile(tr("Anstellmenge"), zahl(v(ModelSud::ColMengeSollAnstellen), 1) + QStringLiteral(" L"));
    s += zeile(tr("Stammwürze"), zahl(v(ModelSud::ColSW), 1) + QStringLiteral(" °P"));
    s += zeile(tr("Bittere / Farbe"), zahl(v(ModelSud::ColIBU), 0) + QStringLiteral(" IBU · ") + zahl(v(ModelSud::Colerg_Farbe), 0) + QStringLiteral(" EBC"));
    s += zeile(tr("Schüttung"), zahl(v(ModelSud::Colerg_S_Gesamt), 2) + QStringLiteral(" kg"));
    s += zeile(tr("Hauptguss"), zahl(v(ModelSud::Colerg_WHauptguss), 1) + QStringLiteral(" L") +
                                    (einmaischen.isEmpty() ? QString() : QStringLiteral(", ") + einmaischen.toHtmlEscaped()));
    s += zeile(tr("Nachguss"), zahl(v(ModelSud::Colerg_WNachguss), 1) + QStringLiteral(" L, ") + zahl(mEinstellungen.nachgussTemperatur, 0) + QStringLiteral(" °C"));
    s += zeile(tr("Pfannevollwürze"), zahl(v(ModelSud::ColMengeSollKochbeginn), 1) + QStringLiteral(" L"));
    s += zeile(tr("Kochdauer"), zahl(v(ModelSud::ColKochdauer), 0) + QStringLiteral(" min"));
    QStringList hopfen;
    ProxyModel *mh = mSud->modelHopfengaben();
    for (int r = 0; r < mh->rowCount(); ++r)
    {
        const auto zp = static_cast<Brauhelfer::HopfenZeitpunkt>(mh->data(r, ModelHopfengaben::ColZeitpunkt).toInt());
        QString wann;
        if (zp == Brauhelfer::HopfenZeitpunkt::Vorderwuerze)
            wann = tr("Vorderwürze");
        else if (zp == Brauhelfer::HopfenZeitpunkt::Ausschlagen)
            wann = tr("Ausschlagen/Whirlpool");
        else
            wann = tr("%1 min").arg(zahl(mh->data(r, ModelHopfengaben::ColZeit).toDouble(), 0));
        hopfen << QStringLiteral("%1 %2 g (%3)").arg(mh->data(r, ModelHopfengaben::ColName).toString().toHtmlEscaped(),
                                                    zahl(mh->data(r, ModelHopfengaben::Colerg_Menge).toDouble(), 1), wann);
    }
    if (!hopfen.isEmpty())
        s += zeile(tr("Hopfen"), hopfen.join(QStringLiteral("<br/>")));
    QStringList hefe;
    ProxyModel *mhe = mSud->modelHefegaben();
    for (int r = 0; r < mhe->rowCount(); ++r)
        hefe << QStringLiteral("%1 × %2").arg(mhe->data(r, ModelHefegaben::ColMenge).toInt()).arg(mhe->data(r, ModelHefegaben::ColName).toString().toHtmlEscaped());
    if (!hefe.isEmpty())
        s += zeile(tr("Hefe"), hefe.join(QStringLiteral("<br/>")));
    s += QStringLiteral("</table>");
    mLblRezept->setText(s);

    // Zeitplan ab jetzt
    QString z = QStringLiteral("<h3>%1</h3>").arg(tr("Zeitplan bei Beginn jetzt"));
    if (!mSchritte.isEmpty())
    {
        const QDateTime now = QDateTime::currentDateTime();
        const QVector<QDateTime> plan = Brauablauf::zeitplan(mSchritte, bh, mSud->id(), 0, now, now);
        auto beginnVon = [&](const QString &id) {
            for (int i = 0; i < mSchritte.size() && i < plan.size(); ++i)
                if (mSchritte[i].id == id)
                    return plan[i];
            return QDateTime();
        };
        QDateTime ende;
        if (!plan.isEmpty())
            ende = plan.last().addSecs(qRound64(mSchritte.last().planDauer() * 60.0));
        z += QStringLiteral("<table>");
        z += zeile(tr("Beginn"), uhr(now));
        z += zeile(tr("Läutern ab"), uhr(beginnVon(QStringLiteral("l.laeutern"))));
        z += zeile(tr("Kochen ab"), uhr(beginnVon(QStringLiteral("k.kochen"))));
        z += zeile(tr("Kühlen ab"), uhr(beginnVon(QStringLiteral("u.kuehlen"))));
        z += zeile(tr("Ende (geschätzt)"), ende.isValid() ? (ende.date() != now.date() ? tr("morgen %1").arg(uhr(ende)) : uhr(ende)) : QStringLiteral("–"));
        z += QStringLiteral("</table>");
        if (mAnlageRow >= 0 && ma->data(mAnlageRow, ModelAusruestung::ColKuehlart).toInt() == static_cast<int>(ModelAusruestung::Kuehlart::OhneKuehler))
            z += QStringLiteral("<p>") + tr("Ohne Kühler kühlt die Würze im geschlossenen Behälter ab; angestellt wird meist am Folgetag.") + QStringLiteral("</p>");
    }
    mLblZeitplan->setText(z);
}

void DlgBrauvorbereitung::tabelleAufbauen()
{
    mAufbau = true;
    mTabelle->setRowCount(mZuordnung.size());
    for (int i = 0; i < mZuordnung.size(); ++i)
    {
        const Brauvorbereitung::Zuordnung &z = mZuordnung[i];
        auto text = [](const QString &t) {
            QTableWidgetItem *it = new QTableWidgetItem(t);
            it->setFlags(Qt::ItemIsEnabled);
            return it;
        };
        mTabelle->setItem(i, SpGeraet, text(z.name));
        mTabelle->setItem(i, SpArt, text(ModelGeraete::artText(z.art)));
        QTableWidgetItem *vorh = text(QString::number(z.vorhanden));
        vorh->setTextAlignment(Qt::AlignCenter);
        mTabelle->setItem(i, SpVorhanden, vorh);
        QSpinBox *sb = new QSpinBox(mTabelle);
        sb->setRange(0, z.vorhanden);
        sb->setValue(z.anzahl);
        sb->setAlignment(Qt::AlignCenter);
        sb->setEnabled(!mGesperrt);
        sb->setSpecialValueText(tr("nicht"));
        connect(sb, &QSpinBox::valueChanged, this, [this, i](int n) {
            if (mAufbau || i >= mZuordnung.size())
                return;
            mZuordnung[i].anzahl = n;
            auswertungAktualisieren();
            checklisteAufbauen();
        });
        mTabelle->setCellWidget(i, SpEinsetzen, sb);
        for (int b = 0; b < ModelGeraete::AnzahlEinsatz; ++b)
        {
            QTableWidgetItem *it = new QTableWidgetItem();
            it->setFlags(mGesperrt ? Qt::ItemIsEnabled : (Qt::ItemIsEnabled | Qt::ItemIsUserCheckable));
            it->setCheckState((z.einsatz & (1 << b)) ? Qt::Checked : Qt::Unchecked);
            mTabelle->setItem(i, SpEinsatz0 + b, it);
        }
    }
    mAufbau = false;
}

void DlgBrauvorbereitung::auswertungAktualisieren()
{
    const Brauvorbereitung::Bedarf g = Brauvorbereitung::bedarfGaerung(mZuordnung, bh, mSud->row(), mAnlageRow);
    const Brauvorbereitung::Bedarf zw = Brauvorbereitung::bedarfZwischen(mZuordnung, bh, mSud->row(), mAnlageRow);
    QString b = QStringLiteral("<h3>%1</h3><p>").arg(tr("Behälter"));
    b += tr("Gärung: %1").arg(g.text.toHtmlEscaped());
    if (zw.relevant)
        b += QStringLiteral("<br/>") + tr("Läuterwürze: %1").arg(zw.text.toHtmlEscaped());
    b += QStringLiteral("</p>");
    mLblBedarf->setText(b);
    mLblBedarfGeraete->setText(b);
    dmsAktualisieren();
    const QStringList w = Brauvorbereitung::warnungen(mZuordnung, bh, mSud->row(), mAnlageRow, mEinstellungen.nachgussTemperatur);
    if (w.isEmpty())
    {
        mLblWarnungen->setText(QStringLiteral("<span style='color:#2a7d2a;'>✔ ") + tr("Keine Auffälligkeiten.") + QStringLiteral("</span>"));
    }
    else
    {
        QStringList teile;
        for (const QString &t : w)
            teile << t.toHtmlEscaped();
        mLblWarnungen->setText(QStringLiteral("<span style='color:#c00000;'>⚠ ") + teile.join(QStringLiteral("<br/>⚠ ")) + QStringLiteral("</span>"));
    }
}

void DlgBrauvorbereitung::checklisteAufbauen()
{
    mAufbau = true;
    mPunkte = Brauvorbereitung::checkliste(mZuordnung, bh, mSud->row(), mAnlageRow);
    mListe->clear();
    ModelMesswerte *mw = bh->modelMesswerte();
    for (const Brauvorbereitung::Punkt &p : std::as_const(mPunkte))
    {
        QListWidgetItem *it = new QListWidgetItem(p.text, mListe);
        it->setFlags(mGesperrt ? Qt::ItemIsEnabled : (Qt::ItemIsEnabled | Qt::ItemIsUserCheckable));
        const bool erledigt = p.nebenaufgabe >= 0
                ? mw->zeile(mSud->id(), ModelMesswerte::SchrittNebenaufgabe + p.nebenaufgabe, ModelMesswerte::GroesseBeginn) >= 0
                : Brauvorbereitung::punktZeile(bh, mSud->id(), p.text) >= 0;
        it->setCheckState(erledigt ? Qt::Checked : Qt::Unchecked);
        if (p.nebenaufgabe >= 0)
            it->setToolTip(tr("Entspricht der Nebenaufgabe „%1“ im Braumodus.").arg(Brauablauf::nebenaufgabeText(p.nebenaufgabe)));
    }
    mAufbau = false;
}

void DlgBrauvorbereitung::punktGeaendert(QListWidgetItem *item)
{
    if (mAufbau || mGesperrt || !item)
        return;
    const int i = mListe->row(item);
    if (i < 0 || i >= mPunkte.size())
        return;
    const Brauvorbereitung::Punkt &p = mPunkte[i];
    const bool an = item->checkState() == Qt::Checked;
    const QVariant jetzt = ModelMesswerte::zeitWert(QDateTime::currentDateTime());
    if (p.nebenaufgabe >= 0)
    {
        gUndoStack->push(new SetMesswertCommand(bh, mSud->row(), ModelMesswerte::SchrittNebenaufgabe + p.nebenaufgabe, ModelMesswerte::GroesseBeginn,
                                                an ? jetzt : QVariant(), ModelMesswerte::MethodeUhr));
        return;
    }
    const int zeile = Brauvorbereitung::punktZeile(bh, mSud->id(), p.text);
    if (an && zeile < 0)
    {
        const int code = Brauvorbereitung::freierPunktCode(bh, mSud->id());
        if (code >= 0)
            gUndoStack->push(new SetMesswertCommand(bh, mSud->row(), code, ModelMesswerte::GroesseBeginn, jetzt, ModelMesswerte::MethodeUhr, p.text));
    }
    else if (!an && zeile >= 0)
    {
        const int code = bh->modelMesswerte()->data(zeile, ModelMesswerte::ColSchritt).toInt();
        gUndoStack->push(new SetMesswertCommand(bh, mSud->row(), code, ModelMesswerte::GroesseBeginn, QVariant(), ModelMesswerte::MethodeUhr));
    }
}

void DlgBrauvorbereitung::accept()
{
    if (!mGesperrt && mAnlageRow >= 0)
        Brauvorbereitung::speichern(mZuordnung, bh, mSud->id());
    QDialog::accept();
}

void DlgBrauvorbereitung::dmsAktualisieren()
{
    const int kuehlart = mAnlageRow < 0 ? 0 : bh->modelAusruestung()->data(mAnlageRow, ModelAusruestung::ColKuehlart).toInt();
    const bool ohneKuehler = kuehlart == static_cast<int>(ModelAusruestung::Kuehlart::OhneKuehler);
    const double deckel = Brauvorbereitung::deckelAb(bh, mSud->id());
    const bool aufbau = mAufbau;
    mAufbau = true;
    mDeckelZeile->setVisible(ohneKuehler);
    mCbDeckel->setCurrentIndex(std::isnan(deckel) ? 0 : 1);
    if (!std::isnan(deckel))
        mSbDeckel->setValue(qRound(deckel));
    mSbDeckel->setEnabled(!std::isnan(deckel) && !mGesperrt);
    mCbDeckel->setEnabled(!mGesperrt);
    mAufbau = aufbau;
    if (mAnlageRow < 0 || Brauvorbereitung::dmsPotential(bh, mSud->row()) <= 0.0)
    {
        mLblDms->clear();
        return;
    }
    int ampel = 0;
    QStringList vorschlaege;
    const QString text = Brauvorbereitung::dmsText(mZuordnung, bh, mSud->row(), mAnlageRow, &ampel, &vorschlaege);
    const QString farbe = ampel == 0 ? QStringLiteral("#2a7d2a") : (ampel == 1 ? QStringLiteral("#d09000") : QStringLiteral("#c00000"));
    QString s = QStringLiteral("<h3>%1</h3><p><span style='color:%2; font-size:16pt;'>●</span> %3</p>")
                    .arg(tr("DMS (Schätzung)"), farbe, text.toHtmlEscaped());
    if (!vorschlaege.isEmpty())
    {
        s += QStringLiteral("<p>%1</p><ul>").arg(tr("Möglichkeiten:"));
        for (const QString &v : vorschlaege)
            s += QStringLiteral("<li>") + v.toHtmlEscaped() + QStringLiteral("</li>");
        s += QStringLiteral("</ul>");
    }
    s += QStringLiteral("<p><small>%1</small></p>").arg(tr("Größenordnung aus Malzfarbe, Kochzeit, Whirlpool und Abkühlung; Annahmen ungeprüft. "
                                                          "Die Gärung treibt 30–60 % aus."));
    mLblDms->setText(s);
}

void DlgBrauvorbereitung::deckelGeaendert()
{
    if (mAufbau || mGesperrt)
        return;
    const bool offen = mCbDeckel->currentIndex() == 1;
    mSbDeckel->setEnabled(offen);
    const QVariant wert = offen ? QVariant(static_cast<double>(mSbDeckel->value())) : QVariant();
    const double alt = Brauvorbereitung::deckelAb(bh, mSud->id());
    if ((!offen && std::isnan(alt)) || (offen && !std::isnan(alt) && qFuzzyCompare(alt, wert.toDouble())))
        return;
    gUndoStack->push(new SetMesswertCommand(bh, mSud->row(), ModelMesswerte::SchrittKuehlen, ModelMesswerte::GroesseDeckelAb, wert,
                                            ModelMesswerte::MethodeGeschaetzt, offen ? tr("Behälter offen bis") : QString()));
    dmsAktualisieren();
}
