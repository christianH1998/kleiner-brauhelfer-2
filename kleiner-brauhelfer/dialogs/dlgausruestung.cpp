#include "dlgausruestung.h"
#include "ui_dlgausruestung.h"
#include <QKeyEvent>
#include <QMessageBox>
#include <QScrollBar>
#include <QTimer>
#include "plausibel.h"
#include "brauhelfer.h"
#include "settings.h"
#include "proxymodelsud.h"
#include "mainwindow.h"
#include "model/textdelegate.h"
#include "model/spinboxdelegate.h"
#include "model/doublespinboxdelegate.h"
#include "model/checkboxdelegate.h"
#include "model/datedelegate.h"
#include "model/sudnamedelegate.h"
#include "model/comboboxdelegate.h"
#include "dialogs/dlggeraet.h"
#include "dialogs/dlgstueckliste.h"
#include <QPlainTextEdit>
#include "dialogs/dlgverdampfung.h"
#include "dialogs/dlgkalibrierung.h"
#include "kalibrierung.h"
#include <QGridLayout>
#include <QPushButton>
#include "biercalc.h"
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QDoubleSpinBox>
#include <QComboBox>
#include <QLabel>

extern Brauhelfer* bh;
extern Settings* gSettings;

DlgAusruestung* DlgAusruestung::Dialog = nullptr;

DlgAusruestung::DlgAusruestung(QWidget *parent) :
    DlgAbstract(staticMetaObject.className(), parent),
    ui(new Ui::DlgAusruestung),
    mRow(0)
{
    ui->setupUi(this);
    // Plausibilitaet (ext-s18b)
    ui->tbAusbeute->setPlausibel(Plausibilitaet::sudSpalte(ModelSud::ColSudhausausbeute));
    ui->tbVerdampfung->setPlausibel(Plausibilitaet::sudSpalte(ModelSud::ColVerdampfungsrate));
    for (DoubleSpinBox *sb : {ui->tbMaischebottichDurchmesser, ui->tbSudpfanneDurchmesser})
        sb->setPlausibel(Plausibilitaet::geraetDurchmesser());
    for (DoubleSpinBox *sb : {ui->tbMaischebottichHoehe, ui->tbMaischebottichMaxFuellhoehe, ui->tbSudpfanneHoehe, ui->tbSudpfanneMaxFuellhoehe})
        sb->setPlausibel(Plausibilitaet::geraetHoehe());
    for (const auto& type : std::as_const(MainWindow::AnlageTypname))
        ui->cbTyp->addItem(type.first, type.second);
    ui->lblCurrency->setText(QLocale().currencySymbol());

    TableView *table = ui->tableViewAnlagen;
    ProxyModel *proxyModel = new ProxyModel(this);
    proxyModel->setSourceModel(bh->modelAusruestung());
    table->setModel(proxyModel);
    table->appendCol({ModelAusruestung::ColName, true, false, -1, new TextDelegate(true, Qt::AlignLeft | Qt::AlignVCenter, table)});
    table->appendCol({ModelAusruestung::ColVermoegen, true, true, 100, new DoubleSpinBoxDelegate(1, table)});
    table->appendCol({ModelAusruestung::ColAnzahlSude, true, true, 100, new SpinBoxDelegate(table)});
    table->appendCol({ModelAusruestung::ColAnzahlGebrauteSude, true, true, 100, new SpinBoxDelegate(table)});
    table->build();
    table->setDefaultContextMenu(false, false);

    table = ui->tableViewGeraete;
    proxyModel = new ProxyModel(this);
    proxyModel->setSourceModel(bh->modelGeraete());
    proxyModel->setFilterKeyColumn(ModelGeraete::ColAusruestungAnlagenID);
    table->setModel(proxyModel);
    table->appendCol({ModelGeraete::ColBezeichnung, true, false, 160, new TextDelegate(table)});
    // ext-s18a: Stueckliste mit Art und Anzahl, Details im Dialog Geraet
    QList<QPair<QString, int>> arten;
    for (int art = 0; art <= static_cast<int>(ModelGeraete::Art::Beutel); ++art)
        arten.append({ModelGeraete::artText(art), art});
    table->appendCol({ModelGeraete::ColArt, true, true, 230, new ComboBoxDelegate(arten, table)});
    table->appendCol({ModelGeraete::ColAnzahl, true, true, 60, new SpinBoxDelegate(1, 99, 1, false, table)});
    table->appendCol({ModelGeraete::ColInfo, true, true, -1, new TextDelegate(true, Qt::AlignLeft | Qt::AlignVCenter, table)});
    table->build();
    table->setDefaultContextMenu();
    connect(table, &QTableView::doubleClicked, this, [this](const QModelIndex &index) {
        if (index.column() != ModelGeraete::ColBezeichnung && index.column() != ModelGeraete::ColAnzahl)
            geraetBearbeiten(index.row());
    });
    {
        QPushButton *btnBearbeiten = new QPushButton(tr("Bearbeiten…"), this);
        btnBearbeiten->setToolTip(tr("Alle Angaben des Geräts: Art, Maße, Material, Leistung, Einsatz, Reinigung (auch per Doppelklick)"));
        connect(btnBearbeiten, &QPushButton::clicked, this, [this]() {
            const QModelIndex index = ui->tableViewGeraete->currentIndex();
            if (index.isValid())
                geraetBearbeiten(index.row());
        });
        QPushButton *btnStueckliste = new QPushButton(tr("Stückliste…"), this);
        btnStueckliste->setToolTip(tr("Stückliste der Brauanlage anzeigen, kopieren oder drucken"));
        connect(btnStueckliste, &QPushButton::clicked, this, [this]() {
            if (ui->tableViewAnlagen->selectionModel()->selectedRows().isEmpty())
                return;
            DlgStueckliste dlg(sourceRow(), this);
            dlg.exec();
        });
        ui->horizontalLayout->insertWidget(0, btnStueckliste);
        ui->horizontalLayout->insertWidget(1, btnBearbeiten);
    }

    table = ui->tableViewSude;
    proxyModel = new ProxyModelSud(this);
    proxyModel->setSourceModel(bh->modelSud());
    proxyModel->setFilterKeyColumn(ModelSud::ColAnlage);
    table->setModel(proxyModel);
    table->appendCol({ModelSud::ColSudname, true, false, 200, new SudNameDelegate(true, Qt::AlignLeft | Qt::AlignVCenter, table)});
    table->appendCol({ModelSud::ColSudnummer, true, true, 80, new SpinBoxDelegate(table)});
    table->appendCol({ModelSud::ColKategorie, true, true, 100, new TextDelegate(false, Qt::AlignCenter, table)});
    table->appendCol({ModelSud::ColBraudatum, true, true, 100, new DateDelegate(false, true, table)});
    table->appendCol({ModelSud::Colerg_EffektiveAusbeute, true, false, 100, new DoubleSpinBoxDelegate(1, table)});
    table->appendCol({ModelSud::ColVerdampfungsrateIst, true, false, 100, new DoubleSpinBoxDelegate(1, table)});
    table->appendCol({ModelSud::ColAusbeuteIgnorieren, true, false, 150, new CheckBoxDelegate(table)});
    table->build();
    table->setDefaultContextMenu(false, false);

    ui->splitterVertical->setSizes({100, 100});
    ui->splitterLeft->setSizes({200, 100, 50});

    // ext-s14: Kalibrierung mit Vorschau, Ausreissern und Historie
    auto knopf = [this](Kalibrierung::Parameter p, const QString &text) {
        QPushButton* btn = new QPushButton(text, this);
        btn->setToolTip(tr("Kalibrierung aus den gebrauten Suden: Vorschau je Sud, Median oder Mittelwert, Ausreißer, Übernahme mit Historie"));
        connect(btn, &QPushButton::clicked, this, [this, p]() {
            DlgKalibrierung dlg(sourceRow(), p, this);
            dlg.exec();
            updateValues();
            updateDurchschnitt();
        });
        return btn;
    };
    if (QGridLayout* grid = qobject_cast<QGridLayout*>(ui->groupBox_17->layout()))
        grid->addWidget(knopf(Kalibrierung::Ausbeute, tr("Kalibrieren…")), 8, 0, 1, 5, Qt::AlignRight);
    if (QGridLayout* grid = qobject_cast<QGridLayout*>(ui->groupBox_20->layout()))
    {
        grid->addWidget(knopf(Kalibrierung::Treberaufnahme, tr("Kalibrieren…")), 4, 4);
        // ext-s14b: effektive Heizleistung beim Aufheizen zum Kochen (Zeitschaetzung im Brauprotokoll)
        QLabel* lbl = new QLabel(tr("Heizleistung (effektiv)"), this);
        const QString tip = tr("Effektive Heizleistung der Anlage beim Aufheizen der Würze zum Kochen, inklusive Wärmeverluste. "
                               "Daraus schätzt das Brauprotokoll, wann die Würze kocht: Dauer = Menge × 4,2 kJ/(kg·K) × (100 °C − Starttemperatur) / Leistung. "
                               "Kalibrierbar aus den gemessenen Aufheizzeiten im Brauprotokoll. 0 = nicht kalibriert (dann gilt der Richtwert Aufheizrate).");
        lbl->setToolTip(tip);
        mTbHeizleistung = new QDoubleSpinBox(this);
        mTbHeizleistung->setRange(0.0, 100.0);
        mTbHeizleistung->setDecimals(1);
        mTbHeizleistung->setSingleStep(0.1);
        mTbHeizleistung->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        mTbHeizleistung->setSpecialValueText(tr("nicht kalibriert"));
        mTbHeizleistung->setToolTip(tip);
        connect(mTbHeizleistung, &QDoubleSpinBox::editingFinished, this, [this]() {
            const double v = mTbHeizleistung->value();
            // Plausibilitaet (ext-s18b); waehrend der Rueckfrage erneutes editingFinished ignorieren
            static bool frageOffen = false;
            if (frageOffen)
                return;
            const QVariant alt = data(ModelAusruestung::ColHeizleistung);
            if (v > 0.0 && (!alt.isValid() || qAbs(alt.toDouble() - v) > 0.001))
            {
                frageOffen = true;
                const bool ok = Plausibel::bestaetigen(this, Plausibilitaet::heizleistungEffektiv(), v, tr("Heizleistung (effektiv)"));
                frageOffen = false;
                if (!ok)
                {
                    mTbHeizleistung->setValue(alt.toDouble());
                    mTbHeizleistung->setFocus();
                    mTbHeizleistung->selectAll();
                    return;
                }
            }
            setData(ModelAusruestung::ColHeizleistung, v > 0.0 ? QVariant(v) : QVariant());
        });
        const int r = grid->rowCount();
        grid->addWidget(lbl, r, 0);
        grid->addWidget(mTbHeizleistung, r, 2);
        grid->addWidget(new QLabel(QStringLiteral("kW"), this), r, 3);
        grid->addWidget(knopf(Kalibrierung::Heizleistung, tr("Kalibrieren…")), r, 4);
    }

    // ext-s18a: Verfahren, Kuehlart, Fuellgrade, Kurzbeschreibung
    {
        QGridLayout *grid = ui->gridLayout_3;
        int r = grid->rowCount();
        mCbVerfahren = new QComboBox(this);
        for (int v = 0; v <= static_cast<int>(ModelAusruestung::Verfahren::AllInOne); ++v)
            mCbVerfahren->addItem(ModelAusruestung::verfahrenText(v), v);
        mCbVerfahren->setToolTip(tr("Ablauf von Maischen und Läutern; bestimmt die Schritte im Braumodus "
                                    "(z. B. Läuterhexe entnehmen und Würze zurückfüllen beim Ein-Topf-Verfahren)."));
        connect(mCbVerfahren, &QComboBox::activated, this, [this]() {
            setData(ModelAusruestung::ColVerfahren, mCbVerfahren->currentData());
        });
        grid->addWidget(new QLabel(tr("Verfahren"), this), r, 0);
        grid->addWidget(mCbVerfahren, r++, 1);
        mCbKuehlart = new QComboBox(this);
        for (int k = 0; k <= static_cast<int>(ModelAusruestung::Kuehlart::OhneKuehler); ++k)
            mCbKuehlart->addItem(ModelAusruestung::kuehlartText(k), k);
        mCbKuehlart->setToolTip(tr("Ohne Kühler kühlt die Würze im Gärbehälter ab (No-Chill); "
                                   "der Braumodus schätzt dann die Abkühlzeit je Behälter."));
        connect(mCbKuehlart, &QComboBox::activated, this, [this]() {
            setData(ModelAusruestung::ColKuehlart, mCbKuehlart->currentData());
        });
        grid->addWidget(new QLabel(tr("Kühlung"), this), r, 0);
        grid->addWidget(mCbKuehlart, r++, 1);
        QWidget *wdg = new QWidget(this);
        QHBoxLayout *hb = new QHBoxLayout(wdg);
        hb->setContentsMargins(0, 0, 0, 0);
        auto fuellgrad = [this, hb](const QString &text, int col, const QString &tip) {
            QDoubleSpinBox *sb = new QDoubleSpinBox(this);
            sb->setRange(10.0, 100.0);
            sb->setDecimals(0);
            sb->setSuffix(QStringLiteral(" %"));
            sb->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
            sb->setToolTip(tip);
            QLabel *lbl = new QLabel(text, this);
            lbl->setToolTip(tip);
            hb->addWidget(lbl);
            hb->addWidget(sb);
            connect(sb, &QDoubleSpinBox::editingFinished, this, [this, sb, col]() { setData(col, sb->value()); });
            return sb;
        };
        mTbFuellgradGaerung = fuellgrad(tr("Gärung"), ModelAusruestung::ColFuellgradGaerung,
                                        tr("Nutzbarer Anteil des Behältervolumens während der Gärung (Platz für Kräusen), Standard 80 %"));
        mTbFuellgradUmfuellen = fuellgrad(tr("Umfüllen"), ModelAusruestung::ColFuellgradUmfuellen,
                                          tr("Nutzbarer Anteil des Behältervolumens beim Umfüllen (Zwischenbehälter beim Läutern), Standard 90 %"));
        hb->addStretch();
        grid->addWidget(new QLabel(tr("Füllgrad Behälter"), this), r, 0);
        grid->addWidget(wdg, r++, 1);
        mTbKurzbeschreibung = new QPlainTextEdit(this);
        mTbKurzbeschreibung->setPlaceholderText(tr("z. B. 70-L-Topf mit Läuterhexe zum Maischen und Läutern, Kochen ohne Läuterhexe; "
                                                   "Läuterwürze in Gärbottiche; Gasbrenner, beim Kochen zusätzlich 2 Tauchsieder"));
        mTbKurzbeschreibung->setToolTip(tr("Kurzbeschreibung der Anlagenausführung, erscheint auf der Startseite des Braumodus"));
        mTbKurzbeschreibung->setMaximumHeight(QFontMetrics(mTbKurzbeschreibung->font()).lineSpacing() * 4 + 12);
        mTbKurzbeschreibung->installEventFilter(this);
        QLabel *lbl = new QLabel(tr("Kurzbeschreibung"), this);
        lbl->setAlignment(Qt::AlignLeading | Qt::AlignLeft | Qt::AlignTop);
        grid->addWidget(lbl, r, 0);
        grid->addWidget(mTbKurzbeschreibung, r++, 1);
    }

    modulesChanged(Settings::ModuleAlle);
    connect(gSettings, &Settings::modulesChanged, this, &DlgAusruestung::modulesChanged);

    connect(bh->modelSud(), &ModelSud::modified, this, &DlgAusruestung::updateDurchschnitt);
    connect(bh->modelAusruestung(), &ModelAusruestung::modified, this, &DlgAusruestung::updateValues);
    connect(ui->tableViewAnlagen->selectionModel(), &QItemSelectionModel::selectionChanged, this, &DlgAusruestung::anlage_selectionChanged);

    connect(ui->wdgBemerkung, &WdgBemerkung::changed, this, [this](const QString& html){setData(ModelAusruestung::ColBemerkung, html);});
}

DlgAusruestung::~DlgAusruestung()
{
    delete ui;
}

void DlgAusruestung::saveSettings()
{
    gSettings->beginGroup(staticMetaObject.className());
    gSettings->setValue("tableStateAnlagen", ui->tableViewAnlagen->horizontalHeader()->saveState());
    gSettings->setValue("tableStateGeraete", ui->tableViewGeraete->horizontalHeader()->saveState());
    gSettings->setValue("tableStateSude", ui->tableViewSude->horizontalHeader()->saveState());
    gSettings->setValue("splitterStateLeft", ui->splitterLeft->saveState());
    gSettings->setValue("splitterStateVertical", ui->splitterVertical->saveState());
    gSettings->setValue("AnzahlDurchschnitt", ui->sliderAusbeuteSude->value());
    gSettings->endGroup();
}

void DlgAusruestung::loadSettings()
{
    gSettings->beginGroup(staticMetaObject.className());
    ui->tableViewAnlagen->restoreState(gSettings->value("tableStateAnlagen").toByteArray());
    ui->tableViewGeraete->restoreState(gSettings->value("tableStateGeraete").toByteArray());
    ui->tableViewSude->restoreState(gSettings->value("tableStateSude").toByteArray());
    ui->splitterLeft->restoreState(gSettings->value("splitterStateLeft").toByteArray());
    ui->splitterVertical->restoreState(gSettings->value("splitterStateVertical").toByteArray());
    ui->sliderAusbeuteSude->setValue(gSettings->value("AnzahlDurchschnitt").toInt());
    gSettings->endGroup();
    ui->tableViewAnlagen->selectRow(0);
    // ext-s22 (V3): die gespeicherte Splitterstellung stammt evtl. von einem breiteren Bildschirm;
    // die Eingabespalte rechts dann so weit verbreitern, dass ihr Inhalt passt (hoechstens 60 %)
    QTimer::singleShot(0, this, [this]() {
        const QList<int> sizes = ui->splitterVertical->sizes();
        if (sizes.size() != 2)
            return;
        const int gesamt = sizes[0] + sizes[1];
        int noetig = ui->scrollArea->widget()->minimumSizeHint().width()
                     + ui->scrollArea->verticalScrollBar()->sizeHint().width()
                     + 2 * ui->scrollArea->frameWidth();
        noetig = qMin(noetig, gesamt * 6 / 10);
        if (sizes[1] < noetig)
            ui->splitterVertical->setSizes({gesamt - noetig, noetig});
    });
}

void DlgAusruestung::restoreView()
{
    DlgAbstract::restoreView(staticMetaObject.className(), Dialog);
    gSettings->beginGroup(staticMetaObject.className());
    gSettings->remove("tableStateAnlagen");
    gSettings->remove("tableStateGeraete");
    gSettings->remove("tableStateSude");
    gSettings->remove("splitterState");
    gSettings->remove("splitterStateSude");
    gSettings->remove("splitterStateLeft");
    gSettings->remove("splitterStateVertical");
    gSettings->endGroup();
}

void DlgAusruestung::modulesChanged(Settings::Modules modules)
{
    if (modules.testFlag(Settings::ModulePreiskalkulation))
    {
        gSettings->setVisibleModule(Settings::ModulePreiskalkulation,
                                      {ui->tbKosten,
                                       ui->lblKosten,
                                       ui->lblCurrency});
    }
}

void DlgAusruestung::keyPressEvent(QKeyEvent* event)
{
    DlgAbstract::keyPressEvent(event);
    if (ui->tableViewAnlagen->hasFocus())
    {
        switch (event->key())
        {
        case Qt::Key::Key_Delete:
            on_btnAnlageLoeschen_clicked();
            break;
        case Qt::Key::Key_Insert:
            on_btnNeueAnlage_clicked();
            break;
        }
    }
    else if (ui->tableViewGeraete->hasFocus())
    {
        switch (event->key())
        {
        case Qt::Key::Key_Delete:
            on_btnGeraetLoeschen_clicked();
            break;
        case Qt::Key::Key_Insert:
            on_btnNeuesGeraet_clicked();
            break;
        }
    }
}

void DlgAusruestung::select(const QString &name)
{
    ProxyModel *model = static_cast<ProxyModel*>(ui->tableViewAnlagen->model());
    ui->tableViewAnlagen->selectRow(model->getRowWithValue(ModelAusruestung::ColName, name));
}

void DlgAusruestung::anlage_selectionChanged()
{
    QRegularExpression regExpId;
    QRegularExpression regExpId2;
    QModelIndexList selectedRows = ui->tableViewAnlagen->selectionModel()->selectedRows();
    if (selectedRows.count() > 0)
    {
        mRow = selectedRows[0].row();
        ProxyModel *model = static_cast<ProxyModel*>(ui->tableViewAnlagen->model());
        QString anlage = model->data(model->index(mRow, ModelAusruestung::ColName)).toString();
        regExpId = QRegularExpression(QStringLiteral("^%1$").arg(QRegularExpression::escape(anlage)));
        regExpId2 = QRegularExpression(QStringLiteral("^%1$").arg(model->data(model->index(mRow, ModelAusruestung::ColID)).toInt()));
        ui->scrollArea->setEnabled(true);
    }
    else
    {
        regExpId = QRegularExpression(QStringLiteral("--dummy--"));
        regExpId2 = QRegularExpression(QStringLiteral("--dummy--"));
        ui->scrollArea->setEnabled(false);
    }
    static_cast<ProxyModel*>(ui->tableViewGeraete->model())->setFilterRegularExpression(regExpId2);
    static_cast<ProxyModel*>(ui->tableViewSude->model())->setFilterRegularExpression(regExpId);
    ui->sliderAusbeuteSude->setMaximum(9999);
    if (ui->sliderAusbeuteSude->value() == 0)
        ui->sliderAusbeuteSude->setValue(9999);
    updateValues();
    updateDurchschnitt();
}

void DlgAusruestung::on_btnNeueAnlage_clicked()
{
    QMap<int, QVariant> values({{ModelAusruestung::ColName, tr("Neue Brauanlage")}});
    ProxyModel *model = static_cast<ProxyModel*>(ui->tableViewAnlagen->model());
    int row = model->append(values);
    if (row >= 0)
    {
        const QModelIndex index = model->index(row, ModelAusruestung::ColName);
        ui->tableViewAnlagen->setCurrentIndex(index);
        ui->tableViewAnlagen->scrollTo(ui->tableViewAnlagen->currentIndex());
        ui->tbName->selectAll();
        ui->tbName->setFocus();
        ui->scrollArea->verticalScrollBar()->setValue(0);
    }
}

void DlgAusruestung::on_btnAnlageLoeschen_clicked()
{
    ProxyModelSud *model = static_cast<ProxyModelSud*>(ui->tableViewAnlagen->model());
    QModelIndexList indices = ui->tableViewAnlagen->selectionModel()->selectedRows();
    std::sort(indices.begin(), indices.end(), [](const QModelIndex & a, const QModelIndex & b){ return a.row() > b.row(); });
    for (const QModelIndex& index : std::as_const(indices))
    {
        QString name = model->data(index.row(), ModelAusruestung::ColName).toString();
        int ret = QMessageBox::question(this, tr("Brauanlage löschen?"),
                                        tr("Soll die Brauanlage \"%1\" gelöscht werden?").arg(name));
        if (ret == QMessageBox::Yes)
        {
            ProxyModel *model = static_cast<ProxyModel*>(ui->tableViewAnlagen->model());
            int row = model->getRowWithValue(ModelAusruestung::ColName, name);
            model->removeRow(row);
        }
    }
}

void DlgAusruestung::on_btnNeuesGeraet_clicked()
{
    QModelIndexList selected = ui->tableViewAnlagen->selectionModel()->selectedRows();
    if (selected.count() > 0)
    {
        QMap<int, QVariant> values({{ModelGeraete::ColAusruestungAnlagenID, data(ModelAusruestung::ColID)},
                                    {ModelGeraete::ColBezeichnung, tr("Neues Gerät")}});
        ProxyModel *model = static_cast<ProxyModel*>(ui->tableViewGeraete->model());
        int row = model->append(values);
        if (row >= 0)
        {
            const QModelIndex index = model->index(row, ModelGeraete::ColBezeichnung);
            ui->tableViewGeraete->setCurrentIndex(index);
            ui->tableViewGeraete->scrollTo(ui->tableViewGeraete->currentIndex());
            // ext-s18a: alle Angaben im Dialog; Abbrechen verwirft das neue Geraet
            const QVariant id = model->data(row, ModelGeraete::ColID);
            DlgGeraet dlg(bh->modelGeraete(), model->mapRowToSource(row), this);
            if (dlg.exec() != QDialog::Accepted)
            {
                const int r = model->getRowWithValue(ModelGeraete::ColID, id);
                if (r >= 0)
                    model->removeRow(r);
            }
        }
    }
}

void DlgAusruestung::on_btnGeraetLoeschen_clicked()
{
    ProxyModelSud *model = static_cast<ProxyModelSud*>(ui->tableViewGeraete->model());
    QModelIndexList indices = ui->tableViewGeraete->selectionModel()->selectedRows();
    std::sort(indices.begin(), indices.end(), [](const QModelIndex & a, const QModelIndex & b){ return a.row() > b.row(); });
    for (const QModelIndex& index : std::as_const(indices))
    {
        QString name = model->data(index.row(), ModelGeraete::ColBezeichnung).toString();
        const QVariant id = model->data(index.row(), ModelGeraete::ColID);
        int ret = QMessageBox::question(this, tr("Gerät löschen?"),
                                        tr("Soll das Gerät \"%1\" gelöscht werden?").arg(name));
        if (ret == QMessageBox::Yes)
        {
            int row = model->getRowWithValue(ModelGeraete::ColID, id);
            model->removeRow(row);
        }
    }
}

int DlgAusruestung::sourceRow() const
{
    return static_cast<ProxyModel*>(ui->tableViewAnlagen->model())->mapRowToSource(mRow);
}

QVariant DlgAusruestung::data(int col) const
{
    ProxyModel *model = static_cast<ProxyModel*>(ui->tableViewAnlagen->model());
    return model->data(mRow, col);
}

bool DlgAusruestung::setData(int col, const QVariant &value)
{
    ProxyModel *model = static_cast<ProxyModel*>(ui->tableViewAnlagen->model());
    return model->setData(mRow, col, value);
}

bool DlgAusruestung::eventFilter(QObject *obj, QEvent *event)
{
    // Kurzbeschreibung beim Verlassen des Felds uebernehmen (ext-s18a)
    if (obj == mTbKurzbeschreibung && event->type() == QEvent::FocusOut)
    {
        const QString text = mTbKurzbeschreibung->toPlainText().trimmed();
        if (text != data(ModelAusruestung::ColKurzbeschreibung).toString())
            setData(ModelAusruestung::ColKurzbeschreibung, text);
    }
    return DlgAbstract::eventFilter(obj, event);
}

void DlgAusruestung::geraetBearbeiten(int proxyRow)
{
    ProxyModel *model = static_cast<ProxyModel*>(ui->tableViewGeraete->model());
    const int row = model->mapRowToSource(proxyRow);
    if (row < 0)
        return;
    DlgGeraet dlg(bh->modelGeraete(), row, this);
    dlg.exec();
}

void DlgAusruestung::updateValues()
{
    if (mCbVerfahren && !mCbVerfahren->hasFocus())
        mCbVerfahren->setCurrentIndex(qMax(0, mCbVerfahren->findData(data(ModelAusruestung::ColVerfahren).toInt())));
    if (mCbKuehlart && !mCbKuehlart->hasFocus())
        mCbKuehlart->setCurrentIndex(qMax(0, mCbKuehlart->findData(data(ModelAusruestung::ColKuehlart).toInt())));
    if (mTbFuellgradGaerung && !mTbFuellgradGaerung->hasFocus())
    {
        const QVariant v = data(ModelAusruestung::ColFuellgradGaerung);
        mTbFuellgradGaerung->setValue(v.isNull() ? 80.0 : v.toDouble());
    }
    if (mTbFuellgradUmfuellen && !mTbFuellgradUmfuellen->hasFocus())
    {
        const QVariant v = data(ModelAusruestung::ColFuellgradUmfuellen);
        mTbFuellgradUmfuellen->setValue(v.isNull() ? 90.0 : v.toDouble());
    }
    if (mTbKurzbeschreibung && !mTbKurzbeschreibung->hasFocus())
        mTbKurzbeschreibung->setPlainText(data(ModelAusruestung::ColKurzbeschreibung).toString());
    if (mTbHeizleistung && !mTbHeizleistung->hasFocus())
        mTbHeizleistung->setValue(data(ModelAusruestung::ColHeizleistung).toDouble());
    Brauhelfer::AnlageTyp typ = static_cast<Brauhelfer::AnlageTyp>(data(ModelAusruestung::ColTyp).toInt());
    if (!ui->tbName->hasFocus())
        ui->tbName->setText(data(ModelAusruestung::ColName).toString());
    if (!ui->cbTyp->hasFocus())
        ui->cbTyp->setCurrentIndex(ui->cbTyp->findData(data(ModelAusruestung::ColTyp)));
    if (!ui->tbAusbeute->hasFocus())
        ui->tbAusbeute->setValue(data(ModelAusruestung::ColSudhausausbeute).toDouble());
    if (!ui->tbVerdampfung->hasFocus())
        ui->tbVerdampfung->setValue(data(ModelAusruestung::ColVerdampfungsrate).toDouble());
    if (!ui->tbKorrekturNachguss->hasFocus())
        ui->tbKorrekturNachguss->setValue(data(ModelAusruestung::ColKorrekturWasser).toDouble());
    if (!ui->tbTreberaufnahme->hasFocus())
        ui->tbTreberaufnahme->setValue(data(ModelAusruestung::ColTreberaufnahme).isNull() ? 0.96 : data(ModelAusruestung::ColTreberaufnahme).toDouble());
    ui->tbTreberaufnahme->setEnabled(typ != Brauhelfer::AnlageTyp::GrainfatherG30 && typ != Brauhelfer::AnlageTyp::BrauheldPro30);
    if (!ui->tbWhirlpoolFaktor->hasFocus())
    {
        QVariant f = data(ModelAusruestung::ColWhirlpoolFaktor);
        ui->tbWhirlpoolFaktor->setValue((f.isNull() || f.toDouble() <= 0.0) ? 1.0 : f.toDouble());
    }
    if (!ui->tbKorrekturFarbe->hasFocus())
        ui->tbKorrekturFarbe->setValue(data(ModelAusruestung::ColKorrekturFarbe).toInt());
    if (!ui->tbKorrekturSollmenge->hasFocus())
        ui->tbKorrekturSollmenge->setValue(data(ModelAusruestung::ColKorrekturMenge).toDouble());
    if (!ui->tbKosten->hasFocus())
        ui->tbKosten->setValue(data(ModelAusruestung::ColKosten).toDouble());
    if (!ui->tbMaischebottichHoehe->hasFocus())
        ui->tbMaischebottichHoehe->setValue(data(ModelAusruestung::ColMaischebottich_Hoehe).toDouble());
    ui->tbMaischebottichHoehe->setReadOnly(typ != Brauhelfer::AnlageTyp::Standard);
    if (!ui->tbMaischebottichDurchmesser->hasFocus())
        ui->tbMaischebottichDurchmesser->setValue(data(ModelAusruestung::ColMaischebottich_Durchmesser).toDouble());
    ui->tbMaischebottichDurchmesser->setReadOnly(typ != Brauhelfer::AnlageTyp::Standard);
    ui->tbMaischebottichMaxFuellhoehe->setMaximum(data(ModelAusruestung::ColMaischebottich_Hoehe).toDouble());
    if (!ui->tbMaischebottichMaxFuellhoehe->hasFocus())
        ui->tbMaischebottichMaxFuellhoehe->setValue(data(ModelAusruestung::ColMaischebottich_MaxFuellhoehe).toDouble());
    ui->tbMaischebottichMaxFuellhoehe->setReadOnly(typ != Brauhelfer::AnlageTyp::Standard);
    if (!ui->tbSudpfanneHoehe->hasFocus())
        ui->tbSudpfanneHoehe->setValue(data(ModelAusruestung::ColSudpfanne_Hoehe).toDouble());
    ui->tbSudpfanneHoehe->setReadOnly(typ != Brauhelfer::AnlageTyp::Standard);
    if (!ui->tbSudpfanneDurchmesser->hasFocus())
        ui->tbSudpfanneDurchmesser->setValue(data(ModelAusruestung::ColSudpfanne_Durchmesser).toDouble());
    ui->tbSudpfanneDurchmesser->setReadOnly(typ != Brauhelfer::AnlageTyp::Standard);
    ui->tbSudpfanneMaxFuellhoehe->setMaximum(data(ModelAusruestung::ColSudpfanne_Hoehe).toDouble());
    if (!ui->tbSudpfanneMaxFuellhoehe->hasFocus())
        ui->tbSudpfanneMaxFuellhoehe->setValue(data(ModelAusruestung::ColSudpfanne_MaxFuellhoehe).toDouble());
    ui->tbSudpfanneMaxFuellhoehe->setReadOnly(typ != Brauhelfer::AnlageTyp::Standard);
    ui->tbMaischenVolumen->setValue(data(ModelAusruestung::ColMaischebottich_Volumen).toDouble());
    ui->tbMaischenMaxNutzvolumen->setValue(data(ModelAusruestung::ColMaischebottich_MaxFuellvolumen).toDouble());
    ui->tbSudpfanneVolumen->setValue(data(ModelAusruestung::ColSudpfanne_Volumen).toDouble());
    ui->tbSudpfanneMaxNutzvolumen->setValue(data(ModelAusruestung::ColSudpfanne_MaxFuellvolumen).toDouble());
    ui->wdgBemerkung->setHtml(data(ModelAusruestung::ColBemerkung).toString());
}

void DlgAusruestung::updateDurchschnitt()
{
    // ext-s14: gleiche Regeln wie der Dialog Kalibrieren (Gueltigkeit, Ausreisser, Methode)
    QString anlage = data(ModelAusruestung::ColName).toString();
    const int n = qMax(1, ui->sliderAusbeuteSude->value());
    const Kalibrierung::Methode methode = DlgKalibrierung::methode();
    const bool nurGemessen = DlgKalibrierung::nurGemessen();
    Kalibrierung::Ergebnis ausbeute = Kalibrierung::berechne(bh, anlage, Kalibrierung::Ausbeute, methode, n, nurGemessen);
    Kalibrierung::Ergebnis verdampfung = Kalibrierung::berechne(bh, anlage, Kalibrierung::Verdampfung, methode, n, nurGemessen);
    mAnzahlAusbeute = ausbeute.anzahl;
    mAnzahlVerdampfung = verdampfung.anzahl;
    const int N = qMax(ausbeute.verfuegbar, verdampfung.verfuegbar);
    ui->sliderAusbeuteSude->setMaximum(N);
    ui->sliderAusbeuteSude->setEnabled(N > 1);
    ui->tbAusbeuteMittel->setValue(ausbeute.wert);
    ui->tbVerdampfungMittel->setValue(verdampfung.wert);
    ui->tbAusbeuteSude->setValue(ui->sliderAusbeuteSude->value());
    const QString m = methode == Kalibrierung::Mittelwert ? tr("Mittelwert") : tr("Median");
    ui->tbAusbeuteMittel->setToolTip(tr("%1 aus %2 Suden, %3 Ausreißer nicht mitgerechnet").arg(m).arg(ausbeute.anzahl).arg(ausbeute.ausreisser));
    ui->tbVerdampfungMittel->setToolTip(tr("%1 aus %2 Suden, %3 Ausreißer nicht mitgerechnet").arg(m).arg(verdampfung.anzahl).arg(verdampfung.ausreisser));
}

void DlgAusruestung::on_tbName_editingFinished()
{
    QString prevValue = data(ModelAusruestung::ColName).toString();
    if (prevValue != ui->tbName->text())
    {
        QGuiApplication::setOverrideCursor(Qt::WaitCursor);
        setData(ModelAusruestung::ColName, ui->tbName->text());
        QGuiApplication::restoreOverrideCursor();
    }
}

void DlgAusruestung::on_cbTyp_activated(int index)
{
    int prevValue = data(ModelAusruestung::ColTyp).toInt();
    if (prevValue != ui->cbTyp->itemData(index).toInt())
    {
        QGuiApplication::setOverrideCursor(Qt::WaitCursor);
        setData(ModelAusruestung::ColTyp, ui->cbTyp->itemData(index));
        QGuiApplication::restoreOverrideCursor();
    }
}

void DlgAusruestung::on_btnVerdampfungsrate_clicked()
{
    DlgVerdampfung dlg;
    dlg.setDurchmesser(data(ModelAusruestung::ColSudpfanne_Durchmesser).toDouble());
    dlg.setHoehe(data(ModelAusruestung::ColSudpfanne_Hoehe).toDouble());
    dlg.setKochdauer(90);
    dlg.setMenge1(20);
    dlg.setMenge2(18);
    if (dlg.exec() == QDialog::Accepted)
    {
        setData(ModelAusruestung::ColVerdampfungsrate, dlg.getVerdampfungsrate());
    }
}

void DlgAusruestung::on_tbAusbeute_editingFinished()
{
    double prevValue = data(ModelAusruestung::ColSudhausausbeute).toDouble();
    if (prevValue != ui->tbAusbeute->value())
        setData(ModelAusruestung::ColSudhausausbeute, ui->tbAusbeute->value());
}

void DlgAusruestung::on_btnAusbeuteMittel_clicked()
{
    if (mAnzahlAusbeute > 0)
        DlgKalibrierung::uebernehmen(sourceRow(), Kalibrierung::Ausbeute, ui->tbAusbeuteMittel->value(), mAnzahlAusbeute, DlgKalibrierung::methode());
}

void DlgAusruestung::on_tbVerdampfung_editingFinished()
{
    double prevValue = data(ModelAusruestung::ColVerdampfungsrate).toDouble();
    if (prevValue != ui->tbVerdampfung->value())
        setData(ModelAusruestung::ColVerdampfungsrate, ui->tbVerdampfung->value());
}

void DlgAusruestung::on_btnVerdampfungMittel_clicked()
{
    if (mAnzahlVerdampfung > 0)
        DlgKalibrierung::uebernehmen(sourceRow(), Kalibrierung::Verdampfung, ui->tbVerdampfungMittel->value(), mAnzahlVerdampfung, DlgKalibrierung::methode());
}

void DlgAusruestung::on_sliderAusbeuteSude_valueChanged(int)
{
    updateDurchschnitt();
}

void DlgAusruestung::on_tbKorrekturNachguss_editingFinished()
{
    double prevValue = data(ModelAusruestung::ColKorrekturWasser).toDouble();
    if (prevValue != ui->tbKorrekturNachguss->value())
    {
        QGuiApplication::setOverrideCursor(Qt::WaitCursor);
        setData(ModelAusruestung::ColKorrekturWasser, ui->tbKorrekturNachguss->value());
        QGuiApplication::restoreOverrideCursor();
    }
}

void DlgAusruestung::on_tbTreberaufnahme_editingFinished()
{
    // ext-s10: Treberaufnahme der Anlage (bisher fest 0,96 L/kg)
    double prevValue = data(ModelAusruestung::ColTreberaufnahme).toDouble();
    if (prevValue != ui->tbTreberaufnahme->value())
    {
        QGuiApplication::setOverrideCursor(Qt::WaitCursor);
        setData(ModelAusruestung::ColTreberaufnahme, ui->tbTreberaufnahme->value());
        QGuiApplication::restoreOverrideCursor();
    }
}

void DlgAusruestung::on_tbWhirlpoolFaktor_editingFinished()
{
    // ext-s11: Korrekturfaktor Waermeverlust Whirlpool/Absetzen
    double prevValue = data(ModelAusruestung::ColWhirlpoolFaktor).toDouble();
    if (prevValue != ui->tbWhirlpoolFaktor->value())
    {
        QGuiApplication::setOverrideCursor(Qt::WaitCursor);
        setData(ModelAusruestung::ColWhirlpoolFaktor, ui->tbWhirlpoolFaktor->value());
        QGuiApplication::restoreOverrideCursor();
    }
}

void DlgAusruestung::on_btnWhirlpoolKalibrieren_clicked()
{
    // ext-s11: Faktor so bestimmen, dass die berechnete Temperatur am Ende der Absetzzeit der
    // gemessenen entspricht (Bisektion, Endtemperatur faellt mit steigendem Faktor).
    double durchmesser = data(ModelAusruestung::ColSudpfanne_Durchmesser).toDouble();
    if (durchmesser <= 0.0)
    {
        QMessageBox::information(this, tr("Abkühlfaktor kalibrieren"),
                                 tr("Bitte zuerst den Durchmesser der Sudpfanne eintragen. Das Modell nimmt einen runden Topf an."));
        return;
    }
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Abkühlfaktor kalibrieren"));
    QFormLayout* form = new QFormLayout(&dlg);
    QLabel* info = new QLabel(tr("Werte eines gebrauten Suds eintragen: Würzemenge nach Kochende, Dauer von Kochende bis zur Messung, "
                                 "Außentemperatur, Deckel und die gemessene Temperatur der Würze. Sudpfanne: Durchmesser %1 cm.")
                              .arg(QLocale().toString(durchmesser, 'f', 1)), &dlg);
    info->setWordWrap(true);
    form->addRow(info);
    auto spin = [&](double min, double max, double wert, int dez, const QString& einheit) {
        QDoubleSpinBox* sb = new QDoubleSpinBox(&dlg);
        sb->setRange(min, max);
        sb->setDecimals(dez);
        sb->setValue(wert);
        sb->setSuffix(QStringLiteral(" ") + einheit);
        return sb;
    };
    double volVorschlag = data(ModelAusruestung::ColSudpfanne_MaxFuellvolumen).toDouble() * 0.7;
    QDoubleSpinBox* sbMenge = spin(1, 10000, volVorschlag > 0 ? volVorschlag : 20.0, 1, QStringLiteral("L"));
    QDoubleSpinBox* sbDauer = spin(1, 600, 30, 0, QStringLiteral("min"));
    QDoubleSpinBox* sbAussen = spin(-30, 50, 20, 1, QStringLiteral("°C"));
    QComboBox* cbDeckel = new QComboBox(&dlg);
    cbDeckel->addItems({tr("offen"), tr("mit Deckel")});
    QDoubleSpinBox* sbGemessen = spin(0, 100, 85, 1, QStringLiteral("°C"));
    form->addRow(tr("Würzemenge nach Kochende"), sbMenge);
    form->addRow(tr("Zeit von Kochende bis Messung"), sbDauer);
    form->addRow(tr("Außentemperatur"), sbAussen);
    form->addRow(tr("Topf"), cbDeckel);
    form->addRow(tr("Gemessene Temperatur"), sbGemessen);
    QDialogButtonBox* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    form->addRow(buttons);
    if (dlg.exec() != QDialog::Accepted)
        return;
    const double menge = sbMenge->value(), dauer = sbDauer->value(), aussen = sbAussen->value(), gemessen = sbGemessen->value();
    const bool deckel = cbDeckel->currentIndex() == 1;
    auto tEnde = [&](double f) {
        double t = 100.0;
        BierCalc::whirlpoolMinuten(menge, durchmesser, aussen, deckel, f, 0.0, dauer, &t);
        return t;
    };
    double lo = 0.05, hi = 20.0;
    if (gemessen > tEnde(lo) || gemessen < tEnde(hi))
    {
        QMessageBox::warning(this, tr("Abkühlfaktor kalibrieren"),
                             tr("Die gemessene Temperatur liegt außerhalb dessen, was das Modell abbilden kann "
                                "(%1 bis %2 °C). Bitte die Eingaben prüfen.")
                             .arg(QLocale().toString(tEnde(hi), 'f', 1), QLocale().toString(tEnde(lo), 'f', 1)));
        return;
    }
    for (int i = 0; i < 60; ++i)
    {
        double mid = 0.5 * (lo + hi);
        if (tEnde(mid) > gemessen)
            lo = mid;
        else
            hi = mid;
    }
    double faktor = 0.5 * (lo + hi);
    QMessageBox::information(this, tr("Abkühlfaktor kalibrieren"),
                             tr("Ohne Korrektur berechnet das Modell %1 °C, gemessen wurden %2 °C.\nNeuer Abkühlfaktor: %3")
                             .arg(QLocale().toString(tEnde(1.0), 'f', 1), QLocale().toString(gemessen, 'f', 1), QLocale().toString(faktor, 'f', 2)));
    ui->tbWhirlpoolFaktor->setValue(faktor);
    setData(ModelAusruestung::ColWhirlpoolFaktor, faktor);
}

void DlgAusruestung::on_tbKorrekturFarbe_editingFinished()
{
    double prevValue = data(ModelAusruestung::ColKorrekturFarbe).toDouble();
    if (prevValue != ui->tbKorrekturFarbe->value())
    {
        QGuiApplication::setOverrideCursor(Qt::WaitCursor);
        setData(ModelAusruestung::ColKorrekturFarbe, ui->tbKorrekturFarbe->value());
        QGuiApplication::restoreOverrideCursor();
    }
}

void DlgAusruestung::on_tbKorrekturSollmenge_editingFinished()
{
    double prevValue = data(ModelAusruestung::ColKorrekturMenge).toDouble();
    if (prevValue != ui->tbKorrekturSollmenge->value())
    {
        QGuiApplication::setOverrideCursor(Qt::WaitCursor);
        setData(ModelAusruestung::ColKorrekturMenge, ui->tbKorrekturSollmenge->value());
        QGuiApplication::restoreOverrideCursor();
    }
}

void DlgAusruestung::on_tbKosten_editingFinished()
{
    double prevValue = data(ModelAusruestung::ColKosten).toDouble();
    if (prevValue != ui->tbKosten->value())
    {
        QGuiApplication::setOverrideCursor(Qt::WaitCursor);
        setData(ModelAusruestung::ColKosten, ui->tbKosten->value());
        QGuiApplication::restoreOverrideCursor();
    }
}

void DlgAusruestung::on_tbMaischebottichHoehe_editingFinished()
{
    double prevValue = data(ModelAusruestung::ColMaischebottich_Hoehe).toDouble();
    if (prevValue != ui->tbMaischebottichHoehe->value())
        setData(ModelAusruestung::ColMaischebottich_Hoehe, ui->tbMaischebottichHoehe->value());
}

void DlgAusruestung::on_tbMaischebottichDurchmesser_editingFinished()
{
    double prevValue = data(ModelAusruestung::ColMaischebottich_Durchmesser).toDouble();
    if (prevValue != ui->tbMaischebottichDurchmesser->value())
        setData(ModelAusruestung::ColMaischebottich_Durchmesser, ui->tbMaischebottichDurchmesser->value());
}

void DlgAusruestung::on_tbMaischebottichMaxFuellhoehe_editingFinished()
{
    double prevValue = data(ModelAusruestung::ColMaischebottich_MaxFuellhoehe).toDouble();
    if (prevValue != ui->tbMaischebottichMaxFuellhoehe->value())
        setData(ModelAusruestung::ColMaischebottich_MaxFuellhoehe, ui->tbMaischebottichMaxFuellhoehe->value());
}

void DlgAusruestung::on_tbSudpfanneHoehe_editingFinished()
{
    double prevValue = data(ModelAusruestung::ColSudpfanne_Hoehe).toDouble();
    if (prevValue != ui->tbSudpfanneHoehe->value())
        setData(ModelAusruestung::ColSudpfanne_Hoehe, ui->tbSudpfanneHoehe->value());
}

void DlgAusruestung::on_tbSudpfanneDurchmesser_editingFinished()
{
    double prevValue = data(ModelAusruestung::ColSudpfanne_Durchmesser).toDouble();
    if (prevValue != ui->tbSudpfanneDurchmesser->value())
        setData(ModelAusruestung::ColSudpfanne_Durchmesser, ui->tbSudpfanneDurchmesser->value());
}

void DlgAusruestung::on_tbSudpfanneMaxFuellhoehe_editingFinished()
{
    double prevValue = data(ModelAusruestung::ColSudpfanne_MaxFuellhoehe).toDouble();
    if (prevValue != ui->tbSudpfanneMaxFuellhoehe->value())
        setData(ModelAusruestung::ColSudpfanne_MaxFuellhoehe, ui->tbSudpfanneMaxFuellhoehe->value());
}
