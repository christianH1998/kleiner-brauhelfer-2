#include "tabbraudaten.h"
#include "ui_tabbraudaten.h"
#include <QMessageBox>
#include <qmath.h>
#include "brauhelfer.h"
#include "biercalc.h"
#include "settings.h"
#include "dialogs/dlgrestextrakt.h"
#include "dialogs/dlgvolumen.h"
#include "dialogs/dlgrohstoffeabziehen.h"
#include "widgets/widgetdecorator.h"
#include "commands/undostack.h"
#include "commands/setmesswertcommand.h"
#include "hefeanstellen.h"
#include "widgets/combobox.h"
#include "widgets/pushbutton.h"
#include "widgets/spinbox.h"
#include <QHBoxLayout>
#include <QLabel>

extern Settings* gSettings;

// Brauprotokoll (ext-s12): Eingabe als Messwert (schuetzt das Ist-Feld vor der Soll-Vorbelegung)
static void pushMesswert(SudObject *sud, int schritt, int groesse, double wert, int methode)
{
    gUndoStack->push(new SetMesswertCommand(sud->bh(), sud->row(), schritt, groesse, wert, methode));
}

TabBraudaten::TabBraudaten(QWidget *parent) :
    QWidget(parent),
    ui(new Ui::TabBraudaten),
    mSud(nullptr)
{
    ui->setupUi(this);
}

TabBraudaten::~TabBraudaten()
{
    delete ui;
}

void TabBraudaten::setup(SudObject *sud)
{
    mSud = sud;

    ui->tbSWKochbeginn->setColumn(mSud, ModelSud::ColSWKochbeginn);
    ui->tbWuerzemengeKochbeginn->setColumn(mSud, ModelSud::ColWuerzemengeKochbeginn);
    ui->tbWuerzemengeVorHopfenseihen->setColumn(mSud, ModelSud::ColWuerzemengeVorHopfenseihen);
    ui->tbWuerzemengeKochende->setColumn(mSud, ModelSud::ColWuerzemengeKochende);
    ui->tbSWKochende->setColumn(mSud, ModelSud::ColSWKochende);
    ui->tbSWAnstellen->setColumn(mSud, ModelSud::ColSWAnstellen);
    ui->tbVerduennung->setColumn(mSud, ModelSud::ColVerduennungAnstellen);
    ui->tbWuerzemengeAnstellen->setColumn(mSud, ModelSud::ColWuerzemengeAnstellen);
    ui->tbSpeisemenge->setColumn(mSud, ModelSud::ColSpeisemenge);
    ui->tbWuerzemengeAnstellenTotal->setColumn(mSud, ModelSud::ColWuerzemengeAnstellenTotal);
    ui->tbMengeSollKochbeginn20->setColumn(mSud, ModelSud::ColMengeSollKochbeginn);
    ui->tbSWSollKochbeginn->setColumn(mSud, ModelSud::ColSWSollKochbeginn);
    ui->tbSWSollKochbeginnMitWz->setColumn(mSud, ModelSud::ColSWSollKochbeginnMitWz);
    ui->tbMengeSollKochende20->setColumn(mSud, ModelSud::ColMengeSollKochende);
    ui->tbSWSollKochende->setColumn(mSud, ModelSud::ColSWSollKochende);
    ui->tbVerdampfung->setColumn(mSud, ModelSud::ColVerdampfungsrateIst);
    ui->tbAusbeute->setColumn(mSud, ModelSud::Colerg_Sudhausausbeute);
    ui->tbAusbeuteEffektiv->setColumn(mSud, ModelSud::Colerg_EffektiveAusbeute);
    ui->tbVerdampfungRezept->setColumn(mSud, ModelSud::ColVerdampfungsrate);
    ui->tbAusbeuteRezept->setColumn(mSud, ModelSud::ColSudhausausbeute);
    // Begriffe Ausbeute eindeutig (ext-s04)
    ui->tbAusbeute->setToolTip(tr("<p><b>Klassische Sudhausausbeute</b>: bezogen auf die heiße Würze am Kochende "
                                  "(Würzemenge vor dem Hopfenseihen und Stammwürze Kochende). Entspricht der "
                                  "Sudhausausbeute der Fachliteratur.</p>") + ui->tbAusbeute->toolTip());
    ui->tbAusbeuteEffektiv->setToolTip(tr("<p><b>Effektive Ausbeute</b>: bezogen auf die Würze im Gärbehälter "
                                          "(Anstellwürze). Das ist dieselbe Größe wie der Planungswert "
                                          "„Sudhausausbeute“ im Rezept (darunter) und wird für die Kalibrierung der "
                                          "Anlage verwendet.</p>") + ui->tbAusbeuteEffektiv->toolTip());
    ui->tbAusbeuteRezept->setToolTip(tr("<p>Planungswert aus dem Rezept (effektive Ausbeute).</p>") + ui->tbAusbeuteRezept->toolTip());
    ui->tbSWAnstellenSoll->setColumn(mSud, ModelSud::ColSWSollAnstellen);
    ui->tbMengeHefestarter->setColumn(mSud, ModelSud::ColMengeHefestarter);
    ui->tbSWHefestarter->setColumn(mSud, ModelSud::ColSWHefestarter);
    ui->tbKosten->setColumn(mSud, ModelSud::Colerg_Preis);
    ui->tbNebenkosten->setColumn(mSud, ModelSud::ColKostenWasserStrom);
    ui->lblNebenkostenEinheit->setText(QLocale().currencySymbol());
    ui->lblKostenEinheit->setText(QLocale().currencySymbol() + "/L");
    ui->lblDurchschnittWarnung->setPalette(gSettings->paletteErrorLabel);

    // Ist-Felder: Eingaben gelten als Messwert (ext-s12)
    ui->tbSWKochbeginn->setMesswert(ModelMesswerte::SchrittKochbeginn, ModelMesswerte::GroesseExtrakt);
    ui->tbWuerzemengeKochbeginn->setMesswert(ModelMesswerte::SchrittKochbeginn, ModelMesswerte::GroesseVolumen);
    ui->tbWuerzemengeVorHopfenseihen->setMesswert(ModelMesswerte::SchrittVorHopfenseihen, ModelMesswerte::GroesseVolumen);
    ui->tbWuerzemengeKochende->setMesswert(ModelMesswerte::SchrittKochende, ModelMesswerte::GroesseVolumen);
    ui->tbSWKochende->setMesswert(ModelMesswerte::SchrittKochende, ModelMesswerte::GroesseExtrakt);
    ui->tbSWAnstellen->setMesswert(ModelMesswerte::SchrittAnstellen, ModelMesswerte::GroesseExtrakt);
    ui->tbWuerzemengeAnstellen->setMesswert(ModelMesswerte::SchrittAnstellen, ModelMesswerte::GroesseVolumen);
    ui->tbWuerzemengeAnstellenTotal->setMesswert(ModelMesswerte::SchrittAnstellen, ModelMesswerte::GroesseVolumen);

    ui->wdgBemerkung->setSudObject(mSud);
    ui->wdgBemerkung->setPlaceholderText(tr("Bemerkung Braudaten"));

    gSettings->beginGroup(staticMetaObject.className());

    ui->splitter->setSizes({100, 400});
    mDefaultSplitterState = ui->splitter->saveState();
    ui->splitter->restoreState(gSettings->value("splitterState").toByteArray());

    ui->splitterCharts->setSizes({300, 300, 100});
    mDefaultSplitterChartsState = ui->splitterCharts->saveState();
    ui->splitterCharts->restoreState(gSettings->value("splitterChartsState").toByteArray());

    gSettings->endGroup();

    connect(mSud->bh(), &Brauhelfer::modified, this, &TabBraudaten::updateValues);
    connect(mSud->bh(), &Brauhelfer::discarded, this, &TabBraudaten::sudLoaded);
    connect(mSud, &SudObject::loadedChanged, this, &TabBraudaten::sudLoaded);
    connect(mSud, &SudObject::dataChanged, this, &TabBraudaten::sudDataChanged);

    connect(ui->wdgBemerkung, &WdgBemerkung::changed, this, [this](const QString& html){gUndoStack->push(new SetModelDataCommand(mSud->bh()->modelSud(), mSud->row(), ModelSud::ColBemerkungBrauen, html));});

    WidgetDecorator::addDecorator(findChildren<QWidget*>());

    setupHefe();
}

void TabBraudaten::setupHefe()
{
    // ext-s21: Zeile "Hefe" (Art, Hefe aus den Rohstoffen, Anzahl) und Zeile "Anstellen" (Anstelltag)
    QHBoxLayout *hl = new QHBoxLayout(ui->wdgHefe);
    hl->setContentsMargins(0, 0, 0, 0);
    mCbHefeArt = new ComboBox(ui->wdgHefe);
    mCbHefeArt->addItem(tr("Trockenhefe"));
    mCbHefeArt->addItem(tr("Flüssighefe"));
    mCbHefeArt->setNurAuswahlliste(true);
    mCbHefeArt->setToolTip(tr("Art der Hefe. Ergibt sich aus der gewählten Hefe; ein Wechsel öffnet die Auswahl der Hefen dieser Art. "
                              "Bei Trockenhefe entfällt der Hefestarter."));
    hl->addWidget(mCbHefeArt);
    mBtnHefe = new PushButton(ui->wdgHefe);
    mBtnHefe->setToolTip(tr("Hefe aus den Rohstoffen wählen. Es ist dieselbe Hefe wie im Reiter Rezept (Hefegaben)."));
    hl->addWidget(mBtnHefe, 1);
    hl->addWidget(new QLabel(tr("Anzahl"), ui->wdgHefe));
    mTbHefeAnzahl = new SpinBox(ui->wdgHefe);
    mTbHefeAnzahl->setRange(1, 99);
    hl->addWidget(mTbHefeAnzahl);
    mLblHefeEmpfohlen = new QLabel(ui->wdgHefe);
    hl->addWidget(mLblHefeEmpfohlen);
    mLblHefeWeitere = new QLabel(tr("weitere Hefen im Reiter Rezept"), ui->wdgHefe);
    hl->addWidget(mLblHefeWeitere);
    connect(mCbHefeArt, &QComboBox::activated, this, &TabBraudaten::hefeArtGewaehlt);
    connect(mBtnHefe, &QPushButton::clicked, this, [this]() {
        HefeAnstellen::hefeWaehlen(this, mSud, mCbHefeArt->currentIndex() == 0 ? Brauhelfer::HefeTyp::Trocken : Brauhelfer::HefeTyp::Fluessig);
        updateHefe();
    });
    connect(mTbHefeAnzahl, &QSpinBox::valueChanged, this, [this](int value) {
        if (mTbHefeAnzahl->hasFocus())
            HefeAnstellen::setAnzahl(mSud, value);
    });

    hl = new QHBoxLayout(ui->wdgAnstelltag);
    hl->setContentsMargins(0, 0, 0, 0);
    mCbAnstellen = new ComboBox(ui->wdgAnstelltag);
    mCbAnstellen->addItem(tr("am Brautag"));
    mCbAnstellen->addItem(tr("später"));
    mCbAnstellen->setNurAuswahlliste(true);
    mCbAnstellen->setToolTip(tr("Hefe am Brautag oder an einem späteren Tag zugeben (z. B. nach dem Abkühlen über Nacht). "
                                "Später: Der Braumodus endet ohne Anstellen; angestellt wird im Reiter Gärverlauf mit „Jetzt anstellen…“. "
                                "Die Gärung zählt ab dem Anstellzeitpunkt."));
    hl->addWidget(mCbAnstellen);
    mTbAnstelltag = new SpinBox(ui->wdgAnstelltag);
    mTbAnstelltag->setRange(1, 30);
    hl->addWidget(mTbAnstelltag);
    mLblAnstelltagEinheit = new QLabel(tr("Tage nach dem Brautag"), ui->wdgAnstelltag);
    hl->addWidget(mLblAnstelltagEinheit);
    mLblAnstelldatum = new QLabel(ui->wdgAnstelltag);
    hl->addWidget(mLblAnstelldatum, 1);
    connect(mCbAnstellen, &QComboBox::activated, this, [this](int index) {
        HefeAnstellen::setAnstelltag(mSud, index == 0 ? 0 : qMax(1, mTbAnstelltag->value()));
        updateHefe();
    });
    connect(mTbAnstelltag, &QSpinBox::valueChanged, this, [this](int value) {
        anstelltagEinheitSetzen();
        if (mTbAnstelltag->hasFocus())
            HefeAnstellen::setAnstelltag(mSud, value);
    });
}

void TabBraudaten::anstelltagEinheitSetzen()
{
    // ext-s22: "1 Tag" / "n Tage"
    mLblAnstelltagEinheit->setText(mTbAnstelltag->value() == 1 ? tr("Tag nach dem Brautag") : tr("Tage nach dem Brautag"));
}

void TabBraudaten::hefeArtGewaehlt(int index)
{
    const Brauhelfer::HefeTyp neu = index == 0 ? Brauhelfer::HefeTyp::Trocken : Brauhelfer::HefeTyp::Fluessig;
    const bool hatHefe = !HefeAnstellen::zeilen(mSud).isEmpty();
    if (!hatHefe || HefeAnstellen::art(mSud) != neu)
        HefeAnstellen::hefeWaehlen(this, mSud, neu);
    updateHefe(); // bei Abbruch springt die Art zurueck
}

void TabBraudaten::updateHefe()
{
    if (!mCbHefeArt)
        return;
    const bool gebraut = mSud->getStatus() != static_cast<int>(Brauhelfer::SudStatus::Rezept) && !gSettings->ForceEnabled;
    ModelHefegaben *mh = mSud->bh()->modelHefegaben();
    const QList<int> z = HefeAnstellen::zeilen(mSud);
    const bool hatHefe = !z.isEmpty();
    const QString name = hatHefe ? mh->data(z.first(), ModelHefegaben::ColName).toString() : QString();
    const bool trocken = hatHefe && HefeAnstellen::art(mSud) == Brauhelfer::HefeTyp::Trocken;

    if (!mCbHefeArt->hasFocus() || !mCbHefeArt->view()->isVisible())
        mCbHefeArt->setCurrentIndex(trocken ? 0 : 1);
    mBtnHefe->setText(hatHefe ? name : tr("Hefe wählen…"));
    mBtnHefe->setError(hatHefe && mSud->bh()->modelHefe()->getRowWithValue(ModelHefe::ColName, name) < 0);
    if (!mTbHefeAnzahl->hasFocus())
        mTbHefeAnzahl->setValue(hatHefe ? qMax(1, mh->data(z.first(), ModelHefegaben::ColMenge).toInt()) : 1);
    const int empfohlen = hatHefe ? HefeAnstellen::empfohleneAnzahl(mSud, name) : 0;
    mLblHefeEmpfohlen->setText(tr("empfohlen %1").arg(empfohlen));
    mLblHefeEmpfohlen->setVisible(empfohlen > 0);
    mLblHefeWeitere->setVisible(z.size() > 1);
    mTbHefeAnzahl->setVisible(hatHefe);
    mCbHefeArt->setEnabled(!gebraut);
    mBtnHefe->setEnabled(!gebraut);
    mTbHefeAnzahl->setEnabled(!gebraut);

    // Trockenhefe: kein Hefestarter; ein vorhandener Wert (Bestandsdaten) bleibt sichtbar, weil er
    // in die Gesamtwürzemenge eingeht
    const bool starterAusblenden = trocken && qAbs(mSud->getMengeHefestarter()) <= 0.005;
    for (QWidget *wdg : {static_cast<QWidget*>(ui->label_39), static_cast<QWidget*>(ui->tbMengeHefestarter),
                         static_cast<QWidget*>(ui->lblSpeisemengeNoetigEinheit_2), static_cast<QWidget*>(ui->wdgHefestarter)})
        wdg->setVisible(!starterAusblenden);

    // Anstelltag
    const int tag = mh->anstelltag(mSud->id());
    if (!mCbAnstellen->hasFocus() || !mCbAnstellen->view()->isVisible())
        mCbAnstellen->setCurrentIndex(tag > 0 ? 1 : 0);
    if (!mTbAnstelltag->hasFocus())
        mTbAnstelltag->setValue(qMax(1, tag));
    mTbAnstelltag->setVisible(tag > 0);
    mLblAnstelltagEinheit->setVisible(tag > 0);
    anstelltagEinheitSetzen();
    mCbAnstellen->setEnabled(!gebraut && hatHefe);
    mTbAnstelltag->setEnabled(!gebraut && hatHefe);
    const QDateTime angestellt = mSud->bh()->modelSud()->anstellzeitpunkt(mSud->row());
    const QDateTime braudatum = mSud->getBraudatum();
    if (angestellt.isValid())
        mLblAnstelldatum->setText(tr("angestellt am %1").arg(QLocale().toString(angestellt, QLocale::ShortFormat)));
    else if (tag > 0 && braudatum.isValid())
        mLblAnstelldatum->setText(tr("am %1").arg(QLocale().toString(braudatum.date().addDays(tag), QLocale::ShortFormat)));
    else
        mLblAnstelldatum->clear();
}

void TabBraudaten::saveSettings()
{
    gSettings->beginGroup(staticMetaObject.className());
    gSettings->setValue("splitterState", ui->splitter->saveState());
    gSettings->setValue("splitterChartsState", ui->splitterCharts->saveState());
    gSettings->endGroup();
}

void TabBraudaten::restoreView()
{
    ui->splitter->restoreState(mDefaultSplitterState);
    ui->splitterCharts->restoreState(mDefaultSplitterChartsState);
}

void TabBraudaten::modulesChanged(Settings::Modules modules)
{
    if (modules.testFlag(Settings::ModuleAusruestung))
    {
        gSettings->setVisibleModule(Settings::ModuleAusruestung,
                         {ui->cbDurchschnittIgnorieren,
                         ui->lblDurchschnittIgnorieren,
                         ui->lblDurchschnittWarnung,
                         ui->lineDurchschnittIgnorieren,
                         ui->wdgMengeSollcmVonOben,
                         ui->wdgMengeSollcmVomBoden,
                         ui->wdgMengeSollEndecmVonOben,
                         ui->wdgMengeSollEndecmVomBoden});
    }
    if (modules.testFlag(Settings::ModuleSpeise))
    {
        gSettings->setVisibleModule(Settings::ModuleSpeise,
                         {ui->tbSpeisemenge,
                          ui->lblSpeisemenge,
                          ui->lblSpeisemengeEinheit,
                          ui->wdgSpeisemengeNoetig,
                          ui->btnSpeisemengeNoetig,
                          ui->tbWuerzemengeAnstellenTotal,
                          ui->lblWuerzemengeAnstellenTotal,
                          ui->lblWuerzemengeAnstellenTotalEinheit,
                          ui->btnWuerzemengeAnstellenTotal,
                          ui->lineWuerzemengeAnstellenTotal,
                          ui->lineWuerzemengeAnstellenTotal2});
    }
    if (modules.testFlag(Settings::ModulePreiskalkulation))
    {
        gSettings->setVisibleModule(Settings::ModulePreiskalkulation,
                         {ui->tbKosten,
                          ui->lblKosten,
                          ui->lblKostenEinheit,
                          ui->tbNebenkosten,
                          ui->lblNebenkosten,
                          ui->lblNebenkostenEinheit,
                          ui->lblNebenkostenSpacer,
                          ui->lineKosten,
                          ui->lineKosten2});
    }
    if (mSud->isLoaded())
    {
        checkEnabled();
        updateValues();
    }
}

void TabBraudaten::sudLoaded()
{
    checkEnabled();
    updateValues();
    ui->tbSpeiseSRE->setValue(mSud->getSRESoll());
    ui->wdgBemerkung->setHtml(mSud->getBemerkungBrauen());
}

void TabBraudaten::sudDataChanged(const QModelIndex& index)
{
    switch (index.column())
    {
    case ModelSud::ColStatus:
        checkEnabled();
        break;
    case ModelSud::ColSW:
    case ModelSud::ColVergaerungsgrad:
        ui->tbSpeiseSRE->setValue(mSud->getSRESoll());
        break;
    case ModelSud::ColBemerkungBrauen:
        ui->wdgBemerkung->setHtml(mSud->getBemerkungBrauen());
        break;
    }
}

void TabBraudaten::showEvent(QShowEvent *event)
{
    Q_UNUSED(event)
    updateValues();
}

void TabBraudaten::changeEvent(QEvent* event)
{
    switch(event->type())
    {
    case QEvent::LanguageChange:
        ui->retranslateUi(this);
        break;
    default:
        break;
    }
    QWidget::changeEvent(event);
}

void TabBraudaten::checkEnabled()
{
    Brauhelfer::SudStatus status = static_cast<Brauhelfer::SudStatus>(mSud->getStatus());
    bool gebraut = status != Brauhelfer::SudStatus::Rezept && !gSettings->ForceEnabled;
    ui->tbBraudatum->setDisabled(gebraut);
    ui->tbBraudatumZeit->setDisabled(gebraut);
    ui->btnBraudatumHeute->setVisible(!gebraut);
    ui->btnBraudatumClear->setVisible(!gebraut);
    ui->tbSWKochbeginn->setDisabled(gebraut);
    ui->btnSWKochbeginn->setVisible(!gebraut);
    ui->tbWuerzemengeKochbeginn->setDisabled(gebraut);
    ui->btnWuerzemengeKochbeginn->setVisible(!gebraut);
    ui->tbWuerzemengeVorHopfenseihen->setDisabled(gebraut);
    ui->btnWuerzemengeVorHopfenseihen->setVisible(!gebraut);
    ui->tbWuerzemengeKochende->setDisabled(gebraut);
    ui->btnWuerzemengeKochende->setVisible(!gebraut);
    ui->tbSWKochende->setDisabled(gebraut);
    ui->btnSWKochende->setVisible(!gebraut);
    ui->tbSWAnstellen->setDisabled(gebraut);
    ui->btnSWAnstellen->setVisible(!gebraut);
    ui->btnWuerzemengeAnstellen->setVisible(!gebraut);
    ui->btnWuerzemengeAnstellenTotal->setVisible(!gebraut && gSettings->isModuleEnabled(Settings::ModuleSpeise));
    ui->tbWuerzemengeAnstellenTotal->setDisabled(gebraut);
    ui->btnSpeisemengeNoetig->setVisible(!gebraut && gSettings->isModuleEnabled(Settings::ModuleSpeise));
    if (gSettings->isModuleEnabled(Settings::ModuleAusruestung))
    {
        ui->wdgMengeSollcmVonOben->setVisible(!gebraut);
        ui->wdgMengeSollcmVomBoden->setVisible(!gebraut);
        ui->wdgMengeSollEndecmVonOben->setVisible(!gebraut);
        ui->wdgMengeSollEndecmVomBoden->setVisible(!gebraut);
    }
    ui->tbSpeisemenge->setDisabled(gebraut);
    ui->tbVerduennung->setDisabled(gebraut);
    ui->tbWuerzemengeAnstellen->setDisabled(gebraut);
    ui->tbNebenkosten->setDisabled(gebraut);
    ui->btnSudGebraut->setEnabled(!gebraut);
    ui->btnSudGebrautReset->setEnabled(status == Brauhelfer::SudStatus::Gebraut);
    ui->tbTempKochbeginn->setDisabled(gebraut);
    ui->tbTempKochende->setDisabled(gebraut);
    ui->tbSpeiseSRE->setDisabled(gebraut);
    ui->tbSpeiseT->setDisabled(gebraut);
    ui->tbMengeHefestarter->setDisabled(gebraut);
    ui->tbSWHefestarter->setDisabled(gebraut);
    ui->tbSWHefestarterBrix->setDisabled(gebraut);
    ui->tbWasserVerschneidungSW->setDisabled(gebraut);
    ui->tbWasserVerschneidungBrix->setDisabled(gebraut);
}

void TabBraudaten::updateValues()
{
    if (!isVisible())
        return;

    for (auto& wdg : findChildren<DoubleSpinBoxSud*>())
        wdg->updateValue();

    double value;

    Brauhelfer::SudStatus status = static_cast<Brauhelfer::SudStatus>(mSud->getStatus());

    QDateTime dt = mSud->getBraudatum();
    ui->tbBraudatum->setDate(dt.isValid() ? dt.date() : QDate(2000,1,1));
    ui->tbBraudatumZeit->setTime(dt.isValid() ? dt.time() : QTime(0,0));

    ui->tbHopfenseihenVerlust->setValue(mSud->getWuerzemengeVorHopfenseihen() - mSud->getWuerzemengeKochende());

    if (!ui->tbSWHefestarterBrix->hasFocus())
        ui->tbSWHefestarterBrix->setValue(BierCalc::platoToBrix(mSud->getSWHefestarter()));
    if (!ui->tbWasserVerschneidungBrix->hasFocus())
        ui->tbWasserVerschneidungBrix->setValue(BierCalc::platoToBrix(ui->tbWasserVerschneidungSW->value()));
    value = BierCalc::verschneidung(mSud->getSWAnstellen(),
                                    mSud->getSWSollAnstellen(),
                                    ui->tbWasserVerschneidungSW->value(),
                                    mSud->getWuerzemengeAnstellenTotal());
    ui->tbWasserVerschneidung->setValue(value);
    ui->btnVerduennung->setVisible(status == Brauhelfer::SudStatus::Rezept && value > 0);

    // ModuleSpeise
    if (gSettings->isModuleEnabled(Settings::ModuleSpeise))
    {
        value = BierCalc::speise(mSud->getCO2(),
                                 mSud->getSWAnstellen(),
                                 ui->tbSpeiseSRE->value(),
                                 ui->tbSpeiseSRE->value(),
                                 ui->tbSpeiseT->value());
        ui->tbSpeisemengeNoetig->setValue(value * mSud->getWuerzemengeAnstellenTotal()/(1+value));
        ui->btnSpeisemengeNoetig->setVisible(status == Brauhelfer::SudStatus::Rezept && qAbs(ui->tbSpeisemenge->value() - ui->tbSpeisemengeNoetig->value()) > 0.25);
    }

    double mengeSollKochbeginn100 = BierCalc::volumenWasser(20.0, ui->tbTempKochbeginn->value(), mSud->getMengeSollKochbeginn());
    ui->tbMengeSollKochbeginn100->setValue(mengeSollKochbeginn100);
    double mengeSollKochende100 = BierCalc::volumenWasser(20.0, ui->tbTempKochende->value(), mSud->getMengeSollKochende());
    ui->tbMengeSollKochende100->setValue(mengeSollKochende100);

    // ModuleAusruestung
    ui->cbDurchschnittIgnorieren->setChecked(mSud->getAusbeuteIgnorieren());
    if (ui->cbDurchschnittIgnorieren->isChecked() || !gSettings->isModuleEnabled(Settings::ModuleAusruestung))
    {
        ui->lblDurchschnittWarnung->setVisible(false);
    }
    else
    {
        double h;
        double d = pow(mSud->getAnlageData(ModelAusruestung::ColSudpfanne_Durchmesser).toDouble() / 2, 2) * M_PI / 1000;
        ui->tbMengeSollcmVomBoden->setValue(mengeSollKochbeginn100 / d);
        h = mSud->getAnlageData(ModelAusruestung::ColSudpfanne_Hoehe).toDouble();
        ui->tbMengeSollcmVonOben->setValue(h - mengeSollKochbeginn100 / d);
        ui->tbMengeSollEndecmVomBoden->setValue(mengeSollKochende100 / d);
        h = mSud->getAnlageData(ModelAusruestung::ColSudpfanne_Hoehe).toDouble();
        ui->tbMengeSollEndecmVonOben->setValue(h - mengeSollKochende100 / d);
        ui->lblDurchschnittWarnung->setVisible(mSud->getSWAnteilZusatzMaischen() > 0 || mSud->getSWAnteilZusatzKochen() > 0);
    }

    ui->wdgSWSollKochbeginnMitWz->setVisible(mSud->getSWAnteilZusatzKochen() > 0.0);
    ui->tbSWSollKochbeginnBrix->setValue(BierCalc::platoToBrix(mSud->getSWSollKochbeginn()));
    ui->tbSWSollKochbeginnMitWzBrix->setValue(BierCalc::platoToBrix(mSud->getSWSollKochbeginnMitWz()));
    ui->tbSWSollKochendeBrix->setValue(BierCalc::platoToBrix(mSud->getSWSollKochende()));
    ui->tbSWAnstellenSollBrix->setValue(BierCalc::platoToBrix(mSud->getSWSollAnstellen()));

    ui->chartBraudaten->update(mSud);
    ui->chartAusbeute->update(mSud);

    updateHefe();
}

void TabBraudaten::on_tbBraudatum_dateChanged(const QDate &date)
{
    if (ui->tbBraudatum->hasFocus())
        gUndoStack->push(new SetModelDataCommand(mSud->bh()->modelSud(), mSud->row(), ModelSud::ColBraudatum, QDateTime(date, ui->tbBraudatumZeit->time())));
}

void TabBraudaten::on_tbBraudatumZeit_timeChanged(const QTime &time)
{
    if (ui->tbBraudatumZeit->hasFocus())
        gUndoStack->push(new SetModelDataCommand(mSud->bh()->modelSud(), mSud->row(), ModelSud::ColBraudatum, QDateTime(ui->tbBraudatum->date(), time)));
}

void TabBraudaten::on_btnBraudatumHeute_clicked()
{
    gUndoStack->push(new SetModelDataCommand(mSud->bh()->modelSud(), mSud->row(), ModelSud::ColBraudatum, QDateTime::currentDateTime()));
}

void TabBraudaten::on_btnBraudatumClear_clicked()
{
    gUndoStack->push(new SetModelDataCommand(mSud->bh()->modelSud(), mSud->row(), ModelSud::ColBraudatum, QDateTime()));
}

void TabBraudaten::on_btnSWKochbeginn_clicked()
{
    DlgRestextrakt dlg(mSud->getSWKochbeginn());
    if (dlg.exec() == QDialog::Accepted)
        pushMesswert(mSud, ModelMesswerte::SchrittKochbeginn, ModelMesswerte::GroesseExtrakt, dlg.value(), dlg.messmethode());
}

void TabBraudaten::on_btnWuerzemengeKochbeginn_clicked()
{
    double d = 0, h = 0;
    if (gSettings->isModuleEnabled(Settings::ModuleAusruestung))
    {
        d = mSud->getAnlageData(ModelAusruestung::ColSudpfanne_Durchmesser).toDouble();
        h = mSud->getAnlageData(ModelAusruestung::ColSudpfanne_Hoehe).toDouble();
    }
    DlgVolumen dlg(d, h, this);
    dlg.setValue(ui->tbWuerzemengeKochbeginn->value());
    if (dlg.exec() == QDialog::Accepted)
        pushMesswert(mSud, ModelMesswerte::SchrittKochbeginn, ModelMesswerte::GroesseVolumen, dlg.value(), ModelMesswerte::MethodeMessstab);
}

void TabBraudaten::on_tbTempKochbeginn_valueChanged(double)
{
    if (ui->tbTempKochbeginn->hasFocus())
        updateValues();
}

void TabBraudaten::on_btnWuerzemengeVorHopfenseihen_clicked()
{
    double d = 0, h = 0;
    if (gSettings->isModuleEnabled(Settings::ModuleAusruestung))
    {
        d = mSud->getAnlageData(ModelAusruestung::ColSudpfanne_Durchmesser).toDouble();
        h = mSud->getAnlageData(ModelAusruestung::ColSudpfanne_Hoehe).toDouble();
    }
    DlgVolumen dlg(d, h, this);
    dlg.setValue(ui->tbWuerzemengeVorHopfenseihen->value());
    if (dlg.exec() == QDialog::Accepted)
        pushMesswert(mSud, ModelMesswerte::SchrittVorHopfenseihen, ModelMesswerte::GroesseVolumen, dlg.value(), ModelMesswerte::MethodeMessstab);
}

void TabBraudaten::on_btnWuerzemengeKochende_clicked()
{
    DlgVolumen dlg(this);
    dlg.setValue(ui->tbWuerzemengeKochende->value());
    if (dlg.exec() == QDialog::Accepted)
        pushMesswert(mSud, ModelMesswerte::SchrittKochende, ModelMesswerte::GroesseVolumen, dlg.value(), ModelMesswerte::MethodeMessstab);
}

void TabBraudaten::on_tbTempKochende_valueChanged(double)
{
    if (ui->tbTempKochende->hasFocus())
        updateValues();
}

void TabBraudaten::on_btnSWKochende_clicked()
{
    DlgRestextrakt dlg(mSud->getSWKochende());
    if (dlg.exec() == QDialog::Accepted)
        pushMesswert(mSud, ModelMesswerte::SchrittKochende, ModelMesswerte::GroesseExtrakt, dlg.value(), dlg.messmethode());
}

void TabBraudaten::on_btnSWAnstellen_clicked()
{
    DlgRestextrakt dlg(mSud->getSWAnstellen());
    if (dlg.exec() == QDialog::Accepted)
        pushMesswert(mSud, ModelMesswerte::SchrittAnstellen, ModelMesswerte::GroesseExtrakt, dlg.value(), dlg.messmethode());
}

void TabBraudaten::on_btnWuerzemengeAnstellenTotal_clicked()
{
    DlgVolumen dlg(this);
    dlg.setValue(mSud->getWuerzemengeAnstellenTotal());
    if (dlg.exec() == QDialog::Accepted)
        pushMesswert(mSud, ModelMesswerte::SchrittAnstellen, ModelMesswerte::GroesseVolumen, dlg.value() - mSud->getValue(ModelSud::ColSpeisemenge).toDouble(), ModelMesswerte::MethodeMessstab);
}

void TabBraudaten::on_btnWuerzemengeAnstellen_clicked()
{
    DlgVolumen dlg(this);
    dlg.setValue(mSud->getWuerzemengeAnstellen());
    if (dlg.exec() == QDialog::Accepted)
        pushMesswert(mSud, ModelMesswerte::SchrittAnstellen, ModelMesswerte::GroesseVolumen, dlg.value(), ModelMesswerte::MethodeMessstab);
}

void TabBraudaten::on_tbSpeiseSRE_valueChanged(double)
{
    if (ui->tbSpeiseSRE->hasFocus())
        updateValues();
}

void TabBraudaten::on_tbSpeiseT_valueChanged(double)
{
    if (ui->tbSpeiseT->hasFocus())
        updateValues();
}

void TabBraudaten::on_tbWasserVerschneidungSW_valueChanged(double)
{
    if (ui->tbWasserVerschneidungSW->hasFocus())
        updateValues();
}

void TabBraudaten::on_tbSWHefestarterBrix_valueChanged(double value)
{
    if (ui->tbSWHefestarterBrix->hasFocus())
        gUndoStack->push(new SetModelDataCommand(mSud->bh()->modelSud(), mSud->row(), ModelSud::ColSWHefestarter, BierCalc::brixToPlato(value)));
}

void TabBraudaten::on_tbWasserVerschneidungBrix_valueChanged(double value)
{
    if (ui->tbWasserVerschneidungBrix->hasFocus())
    {
        ui->tbWasserVerschneidungSW->setValue(BierCalc::brixToPlato(value));
        updateValues();
    }
}

void TabBraudaten::on_btnVerduennung_clicked()
{
    WidgetDecorator::suspendValueChangedClear = true;
    gUndoStack->beginMacro(QStringLiteral("macro"));
    gUndoStack->push(new SetModelDataCommand(mSud->bh()->modelSud(), mSud->row(), ModelSud::ColVerduennungAnstellen, ui->tbWasserVerschneidung->value()));
    gUndoStack->push(new SetModelDataCommand(mSud->bh()->modelSud(), mSud->row(), ModelSud::ColSWAnstellen, ui->tbSWAnstellenSoll->value()));
    gUndoStack->endMacro();
    WidgetDecorator::suspendValueChangedClear = false;
}

void TabBraudaten::on_btnSpeisemengeNoetig_clicked()
{
    WidgetDecorator::suspendValueChangedClear = true;
    gUndoStack->push(new SetModelDataCommand(mSud->bh()->modelSud(), mSud->row(), ModelSud::ColSpeisemenge, ui->tbSpeisemengeNoetig->value()));
    WidgetDecorator::suspendValueChangedClear = false;
}

void TabBraudaten::on_cbDurchschnittIgnorieren_clicked(bool checked)
{
    gUndoStack->push(new SetModelDataCommand(mSud->bh()->modelSud(), mSud->row(), ModelSud::ColAusbeuteIgnorieren, checked));
}

void TabBraudaten::on_btnBrauprotokoll_clicked()
{
    QAction *action = window()->findChild<QAction*>(QStringLiteral("actionBrauprotokoll"));
    if (action)
        action->trigger();
}

void TabBraudaten::on_btnBraumodus_clicked()
{
    QAction *action = window()->findChild<QAction*>(QStringLiteral("actionBraumodus"));
    if (action)
        action->trigger();
}

void TabBraudaten::on_btnSudGebraut_clicked()
{
    QDateTime dt = mSud->getBraudatum();
    if (!dt.isValid())
        dt = QDateTime::currentDateTime();
    QString dtStr = QLocale().toString(dt, QLocale::ShortFormat);
    if (QMessageBox::question(this, tr("Stadium auf \"gebraut\" setzen?"),
                              tr("Soll das Stadium auf \"gebraut\" gesetzt werden?\nBraudatum: %1").arg(dtStr),
                              QMessageBox::Yes | QMessageBox::Cancel) == QMessageBox::Yes)
    {
        gUndoStack->beginMacro(QStringLiteral("macro"));
        gUndoStack->push(new SetModelDataCommand(mSud->bh()->modelSud(), mSud->row(), ModelSud::ColBraudatum, dt));
        gUndoStack->push(new SetModelDataCommand(mSud->bh()->modelSud(), mSud->row(), ModelSud::ColStatus, static_cast<int>(Brauhelfer::SudStatus::Gebraut)));
        gUndoStack->endMacro();

        if (gSettings->isModuleEnabled(Settings::ModuleLagerverwaltung))
        {
            DlgRohstoffeAbziehen dlg(mSud, true, this);
            dlg.exec();
        }

        // ext-s21: Wird die Hefe erst spaeter zugegeben, legt "Jetzt anstellen" die ersten
        // Gaerverlauf-Eintraege an; sonst beginnt die Gaerung mit dem Anstellzeitpunkt (Braumodus)
        // bzw. dem Braudatum
        if (mSud->bh()->modelSud()->anstellenOffen(mSud->row()))
            return;
        QDateTime beginn = mSud->bh()->modelSud()->anstellzeitpunkt(mSud->row());
        if (!beginn.isValid())
            beginn = mSud->getBraudatum();

        if (mSud->modelSchnellgaerverlauf()->rowCount() == 0)
        {
            QMap<int, QVariant> values({{ModelSchnellgaerverlauf::ColSudID, mSud->id()},
                                        {ModelSchnellgaerverlauf::ColZeitstempel, beginn},
                                        {ModelSchnellgaerverlauf::ColRestextrakt, mSud->getSWIst()}});
            mSud->modelSchnellgaerverlauf()->append(values);
        }

        if (mSud->modelHauptgaerverlauf()->rowCount() == 0)
        {
            QMap<int, QVariant> values({{ModelHauptgaerverlauf::ColSudID, mSud->id()},
                                        {ModelHauptgaerverlauf::ColZeitstempel, beginn},
                                        {ModelHauptgaerverlauf::ColRestextrakt, mSud->getSWIst()}});
            mSud->modelHauptgaerverlauf()->append(values);
        }
    }
}

void TabBraudaten::on_btnSudGebrautReset_clicked()
{
    if (QMessageBox::question(this, tr("Stadium \"gebraut\" zurücksetzen?"),
                              tr("Soll das Stadium \"gebraut\" zurückgesetzt werden?"),
                              QMessageBox::Yes | QMessageBox::Cancel) == QMessageBox::Yes)
    {
        mSud->setStatus(static_cast<int>(Brauhelfer::SudStatus::Rezept));
        if (mSud->modelSchnellgaerverlauf()->rowCount() == 1)
            mSud->modelSchnellgaerverlauf()->removeRow(0);
        if (mSud->modelHauptgaerverlauf()->rowCount() == 1)
            mSud->modelHauptgaerverlauf()->removeRow(0);
        if (mSud->modelNachgaerverlauf()->rowCount() == 1)
            mSud->modelNachgaerverlauf()->removeRow(0);
        if (gSettings->isModuleEnabled(Settings::ModuleLagerverwaltung))
        {
            DlgRohstoffeAbziehen dlg(mSud, false, this);
            dlg.exec();
        }
    }
}
