#include "dlganstellen.h"
#include <QDateTimeEdit>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QFormLayout>
#include <QLabel>
#include <QLocale>
#include <QVBoxLayout>
#include "biercalc.h"
#include "brauhelfer.h"
#include "settings.h"
#include "sudobject.h"
#include "plausibel.h"
#include "widgets/doublespinbox.h"
#include "dialogs/dlgrohstoffeabziehen.h"
#include "commands/undostack.h"
#include "commands/setmesswertcommand.h"
#include "commands/setmodeldatacommand.h"
#include "commands/addrowcommand.h"

extern Settings* gSettings;

DlgAnstellen::DlgAnstellen(SudObject *sud, QWidget *parent) :
    QDialog(parent),
    mSud(sud)
{
    setWindowTitle(tr("Jetzt anstellen"));
    QVBoxLayout *vl = new QVBoxLayout(this);

    // Anstell-Hefen
    ModelHefegaben *mh = mSud->bh()->modelHefegaben();
    QStringList hefen;
    for (int r : mh->anstellZeilen(mSud->id()))
        hefen << QStringLiteral("%1 × %2").arg(mh->data(r, ModelHefegaben::ColMenge).toInt()).arg(mh->data(r, ModelHefegaben::ColName).toString());
    QLabel *lbl = new QLabel(hefen.isEmpty() ? tr("Keine Hefe im Rezept eingetragen.") : tr("Hefe zugeben: %1").arg(hefen.join(QStringLiteral(", "))), this);
    lbl->setWordWrap(true);
    vl->addWidget(lbl);

    QFormLayout *fl = new QFormLayout();
    mZeitpunkt = new QDateTimeEdit(QDateTime::currentDateTime(), this);
    mZeitpunkt->setCalendarPopup(true);
    const QDateTime braudatum = mSud->getBraudatum();
    if (braudatum.isValid())
        mZeitpunkt->setMinimumDateTime(braudatum);
    fl->addRow(tr("Zeitpunkt"), mZeitpunkt);

    mMenge = new DoubleSpinBox(this);
    mMenge->setDecimals(1);
    mMenge->setRange(0.0, 9999.0);
    mMenge->setSuffix(QStringLiteral(" ") + tr("L"));
    const double v = mSud->getWuerzemengeAnstellen();
    mMenge->setValue(v > 0.0 ? v : mSud->getMengeSollAnstellen());
    mMenge->setPlausibel(Plausibilitaet::messwert(ModelMesswerte::SchrittAnstellen, ModelMesswerte::GroesseVolumen, Plausibel::maxVolumen(mSud)), tr("Würzemenge"));
    fl->addRow(tr("Würzemenge im Gärbehälter"), mMenge);

    mSw = new DoubleSpinBox(this);
    mSw->setDecimals(1);
    mSw->setRange(0.0, 40.0);
    mSw->setSuffix(QStringLiteral(" °P"));
    const double sw = mSud->getSWAnstellen();
    mSw->setValue(sw > 0.0 ? sw : mSud->getSWSollAnstellen());
    mSw->setPlausibel(Plausibilitaet::messwert(ModelMesswerte::SchrittAnstellen, ModelMesswerte::GroesseExtrakt), tr("Stammwürze"));
    fl->addRow(tr("Stammwürze"), mSw);
    vl->addLayout(fl);

    mLblVerduennung = new QLabel(this);
    mLblVerduennung->setWordWrap(true);
    vl->addWidget(mLblVerduennung);

    QLabel *info = new QLabel(tr("Die Gärung zählt ab diesem Zeitpunkt. Die ersten Einträge im Gärverlauf werden mit der Stammwürze angelegt."), this);
    info->setWordWrap(true);
    vl->addWidget(info);

    QDialogButtonBox *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    bb->button(QDialogButtonBox::Ok)->setText(tr("Anstellen"));
    connect(bb, &QDialogButtonBox::accepted, this, &DlgAnstellen::accept);
    connect(bb, &QDialogButtonBox::rejected, this, &DlgAnstellen::reject);
    vl->addWidget(bb);

    connect(mMenge, &QDoubleSpinBox::valueChanged, this, &DlgAnstellen::aktualisieren);
    connect(mSw, &QDoubleSpinBox::valueChanged, this, &DlgAnstellen::aktualisieren);
    aktualisieren();
}

void DlgAnstellen::aktualisieren()
{
    // wie Braumodus-Schritt "Verduennen": Wasser bis zur Soll-Stammwuerze
    const double swSoll = mSud->getSWSollAnstellen();
    const double wasser = BierCalc::verschneidung(mSw->value(), swSoll, 0.0, mMenge->value());
    if (wasser > 0.05)
        mLblVerduennung->setText(tr("Zum Verdünnen auf %1 °P: %2 L abgekochtes Wasser zugeben, danach Menge und Stammwürze neu eintragen.")
                                 .arg(QLocale().toString(swSoll, 'f', 1), QLocale().toString(wasser, 'f', 1)));
    else
        mLblVerduennung->setText(tr("Keine Verdünnung nötig (Soll %1 °P).").arg(QLocale().toString(swSoll, 'f', 1)));
}

QDateTime DlgAnstellen::zeitpunkt() const
{
    return mZeitpunkt->dateTime();
}

double DlgAnstellen::menge() const
{
    return mMenge->value();
}

double DlgAnstellen::stammwuerze() const
{
    return mSw->value();
}

void DlgAnstellen::accept()
{
    const Plausibilitaet::Bereich bV = Plausibilitaet::messwert(ModelMesswerte::SchrittAnstellen, ModelMesswerte::GroesseVolumen, Plausibel::maxVolumen(mSud));
    const Plausibilitaet::Bereich bS = Plausibilitaet::messwert(ModelMesswerte::SchrittAnstellen, ModelMesswerte::GroesseExtrakt);
    if (!Plausibel::bestaetigen(this, bV, menge(), tr("Würzemenge"), mSud->getMengeSollAnstellen()))
        return;
    if (!Plausibel::bestaetigen(this, bS, stammwuerze(), tr("Stammwürze"), mSud->getSWSollAnstellen()))
        return;
    QDialog::accept();
}

void DlgAnstellen::anstellen(QWidget *parent, SudObject *sud, const QDateTime &zeitpunkt, double menge, double sw)
{
    Brauhelfer *bh = sud->bh();
    ModelHefegaben *mh = bh->modelHefegaben();
    const QList<int> hefen = mh->anstellZeilen(sud->id());
    gUndoStack->beginMacro(QStringLiteral("macro"));
    gUndoStack->push(new SetMesswertCommand(bh, sud->row(), ModelMesswerte::SchrittAnstellen, ModelMesswerte::GroesseVolumen, menge, ModelMesswerte::MethodeMessstab));
    gUndoStack->push(new SetMesswertCommand(bh, sud->row(), ModelMesswerte::SchrittAnstellen, ModelMesswerte::GroesseExtrakt, sw, ModelMesswerte::MethodeEingabe));
    gUndoStack->push(new SetMesswertCommand(bh, sud->row(), ModelMesswerte::SchrittAnstellen, ModelMesswerte::GroesseBeginn,
                                            ModelMesswerte::zeitWert(zeitpunkt), ModelMesswerte::MethodeUhr));
    for (int r : hefen)
    {
        gUndoStack->push(new SetModelDataCommand(mh, r, ModelHefegaben::ColZugabeDatum, zeitpunkt));
        gUndoStack->push(new SetModelDataCommand(mh, r, ModelHefegaben::ColZugegeben, true));
    }
    // erste Gaerverlauf-Eintraege (wie "Sud gebraut" bei Anstellen am Brautag);
    // ext-s22: im selben Rueckgaengig-Schritt wie das Anstellen
    if (sud->modelSchnellgaerverlauf()->rowCount() == 0)
        gUndoStack->push(new AddRowCommand(bh->modelSchnellgaerverlauf(), {{ModelSchnellgaerverlauf::ColSudID, sud->id()},
                                                                           {ModelSchnellgaerverlauf::ColZeitstempel, zeitpunkt},
                                                                           {ModelSchnellgaerverlauf::ColRestextrakt, sw}}));
    if (sud->modelHauptgaerverlauf()->rowCount() == 0)
        gUndoStack->push(new AddRowCommand(bh->modelHauptgaerverlauf(), {{ModelHauptgaerverlauf::ColSudID, sud->id()},
                                                                         {ModelHauptgaerverlauf::ColZeitstempel, zeitpunkt},
                                                                         {ModelHauptgaerverlauf::ColRestextrakt, sw}}));
    gUndoStack->endMacro();

    if (gSettings->isModuleEnabled(Settings::ModuleLagerverwaltung))
    {
        for (int r : hefen)
        {
            DlgRohstoffeAbziehen dlg(sud, true, Brauhelfer::RohstoffTyp::Hefe,
                                     mh->data(r, ModelHefegaben::ColName).toString(),
                                     mh->data(r, ModelHefegaben::ColMenge).toDouble(), parent);
            dlg.exec();
        }
    }
}
