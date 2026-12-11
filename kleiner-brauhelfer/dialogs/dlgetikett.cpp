#include "dlgetikett.h"
#include <QPointer>
#include "ui_dlgetikett.h"
#include <QMessageBox>
#include <QDirIterator>
#include <QFile>
#include <QFileDialog>
#ifdef QT_PRINTSUPPORT_LIB
#include <QPrinter>
#include <QPrinterInfo>
#include <QPrintPreviewDialog>
#endif
#include <QSvgRenderer>
#include <QDesktopServices>
#include <QJsonDocument>
#include <QColorDialog>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QInputDialog>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>
#include <QApplication>
#include <QClipboard>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QLineEdit>
#include <QTextBrowser>
#include <QTreeWidget>
#include <QTableWidget>
#include <QJsonArray>
#include <QJsonObject>
#include <QFileSystemWatcher>
#include <QTimer>
#include <QRegularExpression>
#include <QUrl>
#include "etikettvorlage.h"
#include "brauhelfer.h"
#include "settings.h"
#include "templatetags.h"
#include "proxymodelsud.h"
#include "helper/mustache.h"
#include "model/textdelegate.h"
#include "model/datedelegate.h"
#include "model/sudnamedelegate.h"
#include "model/spinboxdelegate.h"
#include "model/tagglobaldelegate.h"

extern Brauhelfer* bh;
extern Settings* gSettings;

DlgEtikett* DlgEtikett::Dialog = nullptr;

static const char *GruppeEtikett = "DlgEtikett";

DlgEtikett::DlgEtikett(QWidget *parent) :
    DlgAbstract(staticMetaObject.className(), parent),
    ui(new Ui::DlgEtikett),
    mSud(new SudObject(bh)),
    mTemplateFilePath(QStringLiteral(""))
{
    ui->setupUi(this);

    TableView *table = ui->table;
    ProxyModel *proxyModel = new ProxyModelSud(this);
    proxyModel->setSourceModel(bh->modelSud());
    table->setModel(proxyModel);
    table->appendCol({ModelSud::ColSudname, true, false, 200, new SudNameDelegate(table)});
    table->appendCol({ModelSud::ColSudnummer, true, true, 80, new SpinBoxDelegate(table)});
    table->appendCol({ModelSud::ColKategorie, true, true, 100, new TextDelegate(false, Qt::AlignCenter, table)});
    table->appendCol({ModelSud::ColAnlage, true, true, 100, new TextDelegate(false, Qt::AlignCenter, table)});
    table->appendCol({ModelSud::ColBraudatum, false, true, 100, new DateDelegate(false, true, table)});
    table->build();
    table->setDefaultContextMenu(false, false);

    ui->tbTemplate->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
  #if (QT_VERSION >= QT_VERSION_CHECK(5, 10, 0))
   #if (QT_VERSION >= QT_VERSION_CHECK(5, 11, 0))
    ui->tbTemplate->setTabStopDistance(QFontMetrics(ui->tbTemplate->font()).horizontalAdvance(QStringLiteral("  ")));
   #else
    ui->tbTemplate->setTabStopDistance(2 * QFontMetrics(ui->tbTemplate->font()).width(' '));
   #endif
  #endif
    ui->btnSaveTemplate->setError(true);
    ui->tbTags->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
  #if (QT_VERSION >= QT_VERSION_CHECK(5, 10, 0))
   #if (QT_VERSION >= QT_VERSION_CHECK(5, 11, 0))
    ui->tbTags->setTabStopDistance(QFontMetrics(ui->tbTags->font()).horizontalAdvance(QStringLiteral("  ")));
   #else
    ui->tbTags->setTabStopDistance(2 * QFontMetrics(ui->tbTags->font()).width(' '));
   #endif
  #endif

    mHtmlHightLighter = new HtmlHighLighter(ui->tbTemplate->document());

    table = ui->tableTags;
    table->setModel(mSud->modelTags());
    table->appendCol({ModelTags::ColKey, true, false, 0, new TextDelegate(table)});
    table->appendCol({ModelTags::ColValue, true, false, -1, new TextDelegate(table)});
    table->appendCol({ModelTags::ColGlobal, true, false, 0, new TagGlobalDelegate(nullptr, table)});
    table->build();

    ui->splitter->setStretchFactor(0, 0);
    ui->splitter->setStretchFactor(1, 1);
    ui->splitter->setStretchFactor(2, 0);
    ui->splitter->setSizes({400, 600, 400});

    connect(ui->table->selectionModel(), &QItemSelectionModel::selectionChanged, this, &DlgEtikett::onTableSelectionChanged);
    connect(bh, &Brauhelfer::modified, this, &DlgEtikett::updateAll);
    connect(bh, &Brauhelfer::discarded, this, &DlgEtikett::updateAll);

    connect(proxyModel, &ProxyModel::layoutChanged, this, &DlgEtikett::onFilterChanged);
    connect(proxyModel, &ProxyModel::rowsInserted, this, &DlgEtikett::onFilterChanged);
    connect(proxyModel, &ProxyModel::rowsRemoved, this, &DlgEtikett::onFilterChanged);

    on_cbEditMode_clicked(ui->cbEditMode->isChecked());

    bogenAufbauen(ui->verticalLayout);
    vorlageAufbauen(ui->verticalLayout);
    motiveAufbauen(ui->verticalLayout);
    flaschenAufbauen(ui->verticalLayout);

    // Aenderungen an der Vorlagendatei (z. B. Speichern in Inkscape) automatisch anzeigen
    mWatcher = new QFileSystemWatcher(this);
    mWatcherTimer = new QTimer(this);
    mWatcherTimer->setSingleShot(true);
    mWatcherTimer->setInterval(500);
    connect(mWatcher, &QFileSystemWatcher::fileChanged, this, [this]() { mWatcherTimer->start(); });
    connect(mWatcherTimer, &QTimer::timeout, this, [this]() { vorlageNeuLaden(true); });

    ui->table->selectRow(0);
    updateAll();
}

DlgEtikett::~DlgEtikett()
{
    delete ui;
    delete mSud;
}

void DlgEtikett::saveSettings()
{
    ProxyModelSud *proxyModel = static_cast<ProxyModelSud*>(ui->table->model());
    gSettings->beginGroup(staticMetaObject.className());
    proxyModel->saveSetting(gSettings);
    gSettings->setValue("splitterState", ui->splitter->saveState());
    gSettings->setValue("tableState", ui->table->horizontalHeader()->saveState());
    gSettings->setValue("Seitenverhaeltnis", ui->cbSeitenverhaeltnis->isChecked());
    gSettings->setValue("Trennlinie", ui->cbDividingLine->isChecked());
    gSettings->endGroup();
}

void DlgEtikett::loadSettings()
{
    ProxyModelSud *proxyModel = static_cast<ProxyModelSud*>(ui->table->model());
    gSettings->beginGroup(staticMetaObject.className());
    proxyModel->loadSettings(gSettings);
    ui->splitter->restoreState(gSettings->value("splitterState").toByteArray());
    ui->table->restoreState(gSettings->value("tableState").toByteArray());
    ui->cbSeitenverhaeltnis->setChecked(gSettings->value("Seitenverhaeltnis", true).toBool());
    ui->cbDividingLine->setChecked(gSettings->value("Trennlinie", true).toBool());
    gSettings->endGroup();
    ui->btnFilter->setModel(proxyModel);
    ui->table->scrollTo(ui->table->currentIndex());
}

void DlgEtikett::restoreView()
{
    DlgAbstract::restoreView(staticMetaObject.className(), Dialog);
    gSettings->beginGroup(staticMetaObject.className());
    gSettings->remove("splitterState");
    gSettings->endGroup();
}

void DlgEtikett::select(const QVariant &sudId)
{
    ProxyModel *model = static_cast<ProxyModel*>(ui->table->model());
    int row = model->getRowWithValue(ModelSud::ColID, sudId);
    if (row < 0)
        row = 0;
    ui->table->selectRow(row);
}

void DlgEtikett::onTableSelectionChanged(const QItemSelection &selected)
{
    if (selected.indexes().count())
    {
        const ProxyModel *proxyModel = static_cast<ProxyModel*>(ui->table->model());
        int sudRow = proxyModel->mapRowToSource(selected.indexes()[0].row());
        int sudId = bh->modelSud()->data(sudRow, ModelSud::ColID).toInt();
        mSud->load(sudId);
    }
    else
    {
        mSud->unload();
    }
    updateAuswahlListe();
    updateAll();
}


void DlgEtikett::updateAll()
{
    flaschenLaden();
    motiveLaden();
    updateValues();
    updateTemplateFilePath();
    updateTemplateTags();
}

void DlgEtikett::updateAuswahlListe()
{
    ui->cbAuswahl->clear();
    ui->cbAuswahl->addItem(tr("<leer>"), QStringLiteral(""));
    QString pfad = data(ModelEtiketten::ColPfad).toString();
    QDirIterator it(gSettings->dataDir(3), QStringList() << QStringLiteral("*.svg"));
    while (it.hasNext())
    {
        it.next();
        ui->cbAuswahl->addItem(it.fileName().chopped(4).replace("_", " "), it.filePath());
        if (pfad == it.filePath())
            pfad = "";
    }
    if (!pfad.isEmpty())
        ui->cbAuswahl->addItem(pfad, pfad);
}

QString DlgEtikett::generateSvg(const QString &svg)
{
    Mustache::Renderer renderer;
    Mustache::QtVariantContext context(mTemplateTags);
    QString output = renderer.render(svg, &context);
    if (renderer.errorPos() != -1)
        qWarning() << "Mustache:" << renderer.error();
    return output;
}

void DlgEtikett::updateTemplateFilePath()
{
    QDir baseDir(gSettings->databaseDir());
    QString pfad = data(ModelEtiketten::ColPfad).toString();
    if (!pfad.isEmpty() && QDir::isRelativePath(pfad))
        pfad = QDir::cleanPath(baseDir.filePath(pfad));
    mTemplateFilePath = !pfad.isEmpty() && QFileInfo(pfad).isFile() ? pfad : QString();
    dateiBeobachten();
}

void DlgEtikett::updateSvg()
{
    QColor bgColor = data(ModelEtiketten::ColHintergrundfarbe).toUInt();
    QPalette pal = ui->frameBackgroundColor->palette();
    pal.setColor(QPalette::Window, bgColor);
    ui->frameBackgroundColor->setPalette(pal);
    ui->viewSvg->setViewBackgroundColor(bgColor);

    mLadeFehler = false;
    if (mTemplateFilePath.isEmpty())
    {
        ui->viewSvg->clear();
        vorlagePruefen();
        return;
    }

    QString currentPath = QDir::currentPath();
    QDir::setCurrent(QFileInfo(mTemplateFilePath).absolutePath());

    if (ui->cbEditMode->isChecked())
    {
        if (ui->cbTagsErsetzen->isChecked())
        {
            QString svg = generateSvg(ui->tbTemplate->toPlainText());
            mLadeFehler = !ui->viewSvg->load(svg.toUtf8());
        }
        else
        {
            mLadeFehler = !ui->viewSvg->load(ui->tbTemplate->toPlainText().toUtf8());
        }
    }
    else
    {
        if (ui->cbTagsErsetzen->isChecked())
        {
            QFile file(mTemplateFilePath);
            if (file.open(QIODevice::ReadOnly | QIODevice::Text))
            {
                QString svg_template = QString::fromUtf8(file.readAll());
                file.close();
                QString svg = generateSvg(svg_template);
                mLadeFehler = !ui->viewSvg->load(svg.toUtf8());
            }
            else
            {
                ui->viewSvg->clear();
                mLadeFehler = true;
            }
        }
        else
        {
            mLadeFehler = !ui->viewSvg->load(mTemplateFilePath);
        }
    }

    QDir::setCurrent(currentPath);
    vorlagePruefen();
}

void DlgEtikett::updateTags()
{
    if (ui->tbTags->isVisible())
    {
        QJsonDocument json = QJsonDocument::fromVariant(mTemplateTags);
        ui->tbTags->setPlainText(json.toJson());
    }
}

void DlgEtikett::updateTemplateTags()
{
    mTemplateTags.clear();
    TemplateTags::erstelleTagListe(mTemplateTags, mSud->row());
    if (mSud->row() >= 0)
    {
        // ext-s19c: Flaschen, MHD, Zutaten, Allergene, Sterne
        Etikettvorlage::Daten d = Etikettvorlage::datenAusSud(bh, mSud->row());
        // ext-s20: Standard = erste Flaschengroesse des Suds, sonst Standardgroesse im Reiter Abfuellen
        d.flascheL = d.flaschen.isEmpty() ? gSettings->value(QStringLiteral("TabAbfuellen/FlaschenGroesse"), 0.5).toDouble()
                                          : d.flaschen.first().first;
        d.mhdMonate = gSettings->valueInGroup(GruppeEtikett, "MHDMonate", 6).toInt();
        mEtikettDaten = d;
        mEtikettDatenOk = true;
        mTemplateTags[QStringLiteral("Etikett")] = Etikettvorlage::kontext(d);
    }
    else
    {
        mEtikettDatenOk = false;
    }
    mTemplateTags[QStringLiteral("N")] = "N";
    mTemplateTags[QStringLiteral("n")] = "n";
    updateTags();
    updateSvg();
    platzhalterAktualisieren();
}

bool DlgEtikett::checkSave()
{
    if (ui->btnSaveTemplate->isVisible())
    {
        int ret = QMessageBox::question(this, tr("Änderungen speichern?"),
                                        tr("Sollen die Änderungen gespeichert werden?"),
                                        QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel);
        if (ret == QMessageBox::Yes)
            on_btnSaveTemplate_clicked();
        else if (ret == QMessageBox::Cancel)
            return true;
    }
    return false;
}

QVariant DlgEtikett::data(int col) const
{
    return mSud->modelEtiketten()->data(0, col);
}

bool DlgEtikett::setData(int col, const QVariant &value)
{
    return mSud->modelEtiketten()->setData(0, col, value);
}

void DlgEtikett::on_cbAuswahl_activated(int index)
{
    if (checkSave())
        return;
    ui->btnSaveTemplate->setVisible(false);

    if (index == 0)
    {
        mSud->modelEtiketten()->removeRow(0);
    }
    else
    {
        QString pfad = ui->cbAuswahl->itemData(index).toString();
        if (mSud->modelEtiketten()->rowCount() == 0)
        {
            QMap<int, QVariant> values({{ModelEtiketten::ColSudID, mSud->id()},
                                        {ModelEtiketten::ColPfad, pfad}});
            mSud->modelEtiketten()->append(values);
        }
        else
        {
            setData(ModelEtiketten::ColPfad, pfad);
            if (!bh->modelEtiketten()->setValuesFrom(mSud->modelEtiketten()->mapRowToSource(0), pfad))
            {
                setData(ModelEtiketten::ColBreite, 0);
                setData(ModelEtiketten::ColHoehe, 0);
            }
        }
    }

    updateValues();
    updateTemplateFilePath();
    on_cbEditMode_clicked(ui->cbEditMode->isChecked());
    updateSvg();

    QRectF rect = ui->viewSvg->viewBoxF();
    if (data(ModelEtiketten::ColBreite).toDouble() == 0)
        setData(ModelEtiketten::ColBreite, rect.width());
    if (data(ModelEtiketten::ColHoehe).toDouble() == 0)
        setData(ModelEtiketten::ColHoehe, rect.height());
}

void DlgEtikett::on_btnOeffnen_clicked()
{
    if (checkSave())
        return;
    ui->btnSaveTemplate->setVisible(false);

    QString fileName = QFileDialog::getOpenFileName(this, tr("SVG auswählen"), QStringLiteral(""), tr("SVG (*.svg)"));
    if (!fileName.isEmpty())
    {
        if (mSud->modelEtiketten()->rowCount() == 0)
        {
            QMap<int, QVariant> values({{ModelEtiketten::ColSudID, mSud->id()},
                                        {ModelEtiketten::ColPfad, fileName}});
            mSud->modelEtiketten()->append(values);
        }
        else
        {
            setData(ModelEtiketten::ColPfad, fileName);
            if (!bh->modelEtiketten()->setValuesFrom(mSud->modelEtiketten()->mapRowToSource(0), fileName))
            {
                setData(ModelEtiketten::ColBreite, 0);
                setData(ModelEtiketten::ColHoehe, 0);
            }
        }
        updateAuswahlListe();
        updateAll();
    }
}

void DlgEtikett::on_btnAktualisieren_clicked()
{
    vorlageNeuLaden(false);
}

void DlgEtikett::on_cbTagsErsetzen_stateChanged()
{
    updateSvg();
}

void DlgEtikett::on_cbEditMode_clicked(bool checked)
{
    if (checkSave())
    {
        ui->cbEditMode->setChecked(true);
        return;
    }

    ui->tbTemplate->setVisible(checked);
    ui->tbTags->setVisible(checked);
    ui->lblFilePath->setVisible(checked);
    ui->splitter_1->setHandleWidth(checked ? 5 : 0);
    if (checked)
        ui->splitter_1->setSizes({300,100});
    else
        ui->splitter_1->setSizes({100,0});

    if (checked)
    {
        editorAusDateiLaden();
    }
    else
    {
        ui->tbTemplate->setPlainText(QStringLiteral(""));
    }
    ui->btnSaveTemplate->setVisible(false);
    updateTags();
    updateSvg();
}

void DlgEtikett::on_tbTemplate_textChanged()
{
    if (ui->tbTemplate->hasFocus())
    {
        updateSvg();
        ui->btnSaveTemplate->setVisible(true);
    }
}

void DlgEtikett::on_btnSaveTemplate_clicked()
{
    QFile file(mTemplateFilePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        return;
    file.write(ui->tbTemplate->toPlainText().toUtf8());
    file.close();
    mEditorStand = QFileInfo(mTemplateFilePath).lastModified();
    ui->btnSaveTemplate->setVisible(false);
}

void DlgEtikett::on_btnExport_clicked()
{
    gSettings->beginGroup("General");
    QString path = gSettings->value("exportPath", QDir::homePath()).toString();
    QString filePath = QFileDialog::getSaveFileName(this, tr("SVG exportieren"),
                                                    path + "/" + mSud->getSudname() + "_" + tr("Etikett") + ".svg", QStringLiteral("SVG (*.svg)"));
    if (!filePath.isEmpty())
    {
        gSettings->setValue("exportPath", QFileInfo(filePath).absolutePath());
        QFile file(filePath);
        if (file.open(QFile::WriteOnly | QFile::Text))
        {
            QFile fileRead(mTemplateFilePath);
            if (fileRead.open(QIODevice::ReadOnly | QIODevice::Text))
            {
                QString svg_template = fileRead.readAll();
                fileRead.close();
                if (ui->cbTagsErsetzen->isChecked())
                    file.write(generateSvg(svg_template).toUtf8());
                else
                    file.write(svg_template.toUtf8());
                file.close();
            }
        }
        else
        {
            QMessageBox::warning(this, tr("SVG Export"), tr("Die Datei konnte nicht geschrieben werden."));
        }
    }
    gSettings->endGroup();
}

#ifdef QT_PRINTSUPPORT_LIB

// Qt-PDF-Ausgabe (QPdfEngine, verifiziert Qt 6.11) zieht um gefuellte SVG-Pfade eine schwarze Kontur
// in Breite stroke-width (sonst 1 Einheit), obwohl kein stroke gesetzt ist; der Windows-Druck ist korrekt.
// Fuer PDF daher jedes Etikett als Bild (hoechstens 600 dpi) einsetzen.
bool DlgEtikett::alsBild(const QPrinter *printer) const
{
    return ui->cbUseImagePainter->isChecked() || printer->outputFormat() == QPrinter::PdfFormat;
}

double DlgEtikett::bildFaktor(double pxProMm)
{
    const double maxPxProMm = 600.0 / 25.4;
    return pxProMm > maxPxProMm ? maxPxProMm / pxProMm : 1.0;
}

void DlgEtikett::onPrinterPaintRequested(QPrinter *printer)
{
    if (rasterAktiv() || mTestbogen)
    {
        druckenImRaster(printer);
        return;
    }
    QWidget* parent = qobject_cast<QWidget*>(sender());
    if(parent)
        parent->setEnabled(false);

    qreal faktorPxPerMM = printer->width() / printer->widthMM();
    int labelWidth = static_cast<int>(ui->tbLabelBreite->value() * faktorPxPerMM);
    int labelHeight = static_cast<int>(ui->tbLabelHoehe->value() * faktorPxPerMM);
    int labelDistHor = static_cast<int>(ui->tbAbstandHor->value() * faktorPxPerMM);
    int labelDistVert = static_cast<int>(ui->tbAbstandVert->value() * faktorPxPerMM);

    // ext-s20: Auftraege (bei "alle Flaschen" je Flaschengroesse eine Vorlage und Anzahl)
    const QList<Motiv> auftraege = druckAuftraege();
    int anzahl = 0;
    for (const Motiv &a : auftraege)
        anzahl += a.anzahl;

    SvgView svgView;
    QString currentPath = QDir::currentPath();
    Mustache::Renderer mustacheRenderer;
    mTemplateTags[QStringLiteral("N")] = anzahl;
    QString svg_template;
    bool constSvg = true;
    int auftrag = -1;
    int auftragEnde = 0;
    auto auftragLaden = [&]() {
        svg_template.clear();
        etikettFlasche(auftraege[auftrag].flasche);
        QFile file(auftraege[auftrag].pfad);
        if (file.open(QIODevice::ReadOnly | QIODevice::Text))
        {
            svg_template = QString::fromUtf8(file.readAll());
            file.close();
        }
        QDir::setCurrent(QFileInfo(auftraege[auftrag].pfad).absolutePath());
        constSvg = !svg_template.contains(QStringLiteral("{{n}}"));
        if (svg_template.isEmpty())
            svgView.clear();
        else if (constSvg)
        {
            Mustache::QtVariantContext context(mTemplateTags);
            svgView.load(mustacheRenderer.render(svg_template, &context).toUtf8());
        }
    };

    int x = 0, y = 0;
    QPainter painter(printer);
    QPen outline(Qt::darkRed, 0.5*faktorPxPerMM, Qt::DashDotDotLine);
    QColor bgColor = data(ModelEtiketten::ColHintergrundfarbe).toUInt();
    for (int i = 0; i < anzahl; i++)
    {
        while (i >= auftragEnde && auftrag + 1 < auftraege.size())
        {
            ++auftrag;
            auftragEnde += auftraege[auftrag].anzahl;
            if (auftraege[auftrag].anzahl > 0)
                auftragLaden();
        }
        if (x + labelWidth > printer->width())
        {
            x = 0.0;
            y += labelHeight + labelDistVert;
        }

        if (y + labelHeight > printer->height())
        {
            printer->newPage();
            x = 0.0;
            y = 0.0;
        }

        QRect rect = QRect(x, y, labelWidth, labelHeight);

        if (bgColor.isValid() && bgColor != Qt::transparent)
        {
            painter.setPen(Qt::NoPen);
            painter.setBrush(bgColor);
            painter.drawRect(rect);
        }

        if (ui->cbDividingLine->isChecked())
        {
            painter.setPen(outline);
            painter.drawLine(0, rect.top() - outline.width(), printer->width(), rect.top() - outline.width());
            painter.drawLine(0, rect.bottom() + outline.width(), printer->width(), rect.bottom() + outline.width());
            painter.drawLine(rect.left() - outline.width(), 0, rect.left() - outline.width(), printer->height());
            painter.drawLine(rect.right() + outline.width(), 0, rect.right() + outline.width(), printer->height());
        }

        if (!constSvg && !svg_template.isEmpty())
        {
            mTemplateTags[QStringLiteral("n")] = i + 1;
            Mustache::QtVariantContext context(mTemplateTags);
            QString svg = mustacheRenderer.render(svg_template, &context);
            svgView.load(svg.toUtf8());
        }

        if (alsBild(printer))
        {
            const double f = bildFaktor(faktorPxPerMM);
            QImage image(qRound(labelWidth * f), qRound(labelHeight * f), QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            QPainter imagePainter(&image);
            if (svgView.renderer())
                svgView.renderer()->render(&imagePainter);
            imagePainter.end();
            painter.drawImage(rect, image);
        }
        else
        {
            if (svgView.renderer())
                svgView.renderer()->render(&painter, rect);
        }

        x += labelWidth + labelDistHor;
    }
    painter.end();

    QDir::setCurrent(currentPath);

    etikettFlasche(0.0);
    mTemplateTags[QStringLiteral("N")] = "N";
    mTemplateTags[QStringLiteral("n")] = "n";

    if(parent)
        parent->setEnabled(true);
}

void DlgEtikett::loadPageLayout(QPrinter* printer)
{
    if (rasterAktiv())
    {
        // ext-s19a: Bogenraster ab Papierkante, Raender des Druckers spielen keine Rolle
        QPageLayout layout(QPageSize(QSizeF(bogen().papierBreite, bogen().papierHoehe), QPageSize::Millimeter),
                           QPageLayout::Portrait, QMarginsF(0, 0, 0, 0), QPageLayout::Millimeter);
        layout.setMode(QPageLayout::FullPageMode);
        printer->setPageLayout(layout);
        printer->setFullPage(true);
        return;
    }
    QPageLayout layout;
    QMarginsF margins(data(ModelEtiketten::ColRandLinks).toDouble(),
                      data(ModelEtiketten::ColRandOben).toDouble(),
                      data(ModelEtiketten::ColRandRechts).toDouble(),
                      data(ModelEtiketten::ColRandUnten).toDouble());
    layout.setOrientation((QPageLayout::Orientation)data(ModelEtiketten::ColAusrichtung).toInt());
    layout.setUnits(QPageLayout::Millimeter);
    layout.setPageSize(QPageSize((QPageSize::PageSizeId)data(ModelEtiketten::ColPapiergroesse).toInt()), margins);
    printer->setPageLayout(layout);
}

void DlgEtikett::savePageLayout(const QPrinter *printer)
{
    if (rasterAktiv())
        return;
    QPageLayout layout = printer->pageLayout();
    QPageSize pageSize = layout.pageSize();
    if (pageSize.id() == QPageSize::Custom)
        pageSize = QPageSize(layout.pageSize().sizePoints().transposed());
    if (pageSize.id() == QPageSize::Custom)
        pageSize = QPageSize(layout.pageSize().sizePoints());
    setData(ModelEtiketten::ColPapiergroesse, pageSize.id());
    setData(ModelEtiketten::ColAusrichtung, layout.orientation());
    QMarginsF margins = layout.margins(QPageLayout::Millimeter);
    setData(ModelEtiketten::ColRandLinks, margins.left());
    setData(ModelEtiketten::ColRandOben, margins.top());
    setData(ModelEtiketten::ColRandRechts, margins.right());
    setData(ModelEtiketten::ColRandUnten, margins.bottom());
}

#endif

void DlgEtikett::printPreview()
{
  #ifdef QT_PRINTSUPPORT_LIB
    gSettings->beginGroup("General");
    QPrinterInfo printerInfo = QPrinterInfo::printerInfo(gSettings->value("DefaultPrinterEtikette").toString());
    QPrinter printer(printerInfo, QPrinter::HighResolution);
    printer.setColorMode(QPrinter::Color);
    gSettings->endGroup();

    loadPageLayout(&printer);
    printer.setOutputFileName(QStringLiteral(""));
    printer.setOutputFormat(QPrinter::NativeFormat);
    QPrintPreviewDialog dlg(&printer, this);
    connect(&dlg, &QPrintPreviewDialog::paintRequested, this, &DlgEtikett::onPrinterPaintRequested);
    const bool gedruckt = dlg.exec() == QDialog::Accepted;
    savePageLayout(&printer);
    gSettings->beginGroup("General");
    gSettings->setValue("DefaultPrinterEtikette", printer.printerName());
    gSettings->endGroup();
    bogenAnzeigen();
    if (gedruckt && !mTestbogen)
        nachDruckFragen(gesamtAnzahl());
  #endif
}

void DlgEtikett::toPdf()
{
  #ifdef QT_PRINTSUPPORT_LIB
    gSettings->beginGroup("General");
    QPrinterInfo printerInfo = QPrinterInfo::printerInfo(gSettings->value("DefaultPrinterEtikette").toString());
    QPrinter printer(printerInfo, QPrinter::HighResolution);
    printer.setColorMode(QPrinter::Color);
    gSettings->endGroup();

    // ext-s22: Gruppe "General" nur zum Lesen/Schreiben des Pfads oeffnen. Beim Zeichnen muss sie
    // geschlossen sein, sonst lesen startIndex()/versatz() unter "General/..." (Startposition ignoriert).
    const QString path = gSettings->valueInGroup("General", "exportPath", QDir::homePath()).toString();
    QString fileName = QFileDialog::getSaveFileName(this, tr("PDF speichern unter"),
                                                    path + "/" + mSud->getSudname() + "_" + tr("Etikett") + ".pdf", QStringLiteral("PDF (*.pdf)"));
    if (!fileName.isEmpty())
    {
        loadPageLayout(&printer);
        printer.setOutputFileName(fileName);
        printer.setOutputFormat(QPrinter::PdfFormat);
        onPrinterPaintRequested(&printer);
        savePageLayout(&printer);

        QFileInfo fi(fileName);
        gSettings->setValueInGroup("General", "exportPath", fi.absolutePath());

        QDesktopServices::openUrl(QUrl::fromLocalFile(fileName));
    }
    if (!fileName.isEmpty())
        nachDruckFragen(gesamtAnzahl());
  #endif
}

void DlgEtikett::on_btnPrint_clicked()
{
    printPreview();
}

void DlgEtikett::on_btnToPdf_clicked()
{
    toPdf();
}

void DlgEtikett::updateValues()
{
    QVariant auswahl = data(ModelEtiketten::ColPfad);
    if (ui->cbAuswahl->currentData() != auswahl)
    {
        ui->cbAuswahl->setCurrentIndex(0);
        for (int i = 0; i < ui->cbAuswahl->count(); ++i)
        {
            if (ui->cbAuswahl->itemData(i) == auswahl)
            {
                ui->cbAuswahl->setCurrentIndex(i);
                break;
            }
        }
    }
    const bool vorlage = ui->cbAuswahl->currentIndex() != 0;
    ui->groupBox_5->setEnabled(vorlage);
    if (mBoxFlaschen)
        mBoxFlaschen->setEnabled(vorlage && mSud->row() >= 0);
    ui->groupBox_3->setEnabled(vorlage);
    ui->groupBox->setEnabled(mSud->row() >= 0);
    if (alleFlaschen())
        ui->tbAnzahl->setValue(ModelSud::flaschenAnzahl(sudFlaschen()));
    else if (!ui->tbAnzahl->hasFocus())
        ui->tbAnzahl->setValue(data(ModelEtiketten::ColAnzahl).toInt());
    ui->tbAnzahl->setEnabled(!alleFlaschen());
    ui->tbAnzahl->setToolTip(alleFlaschen() ? tr("Anzahl aus den abgefüllten Flaschen (Reiter Abfüllen)") : QString());
    if (!ui->tbLabelBreite->hasFocus())
        ui->tbLabelBreite->setValue(data(ModelEtiketten::ColBreite).toDouble());
    if (!ui->tbLabelHoehe->hasFocus())
        ui->tbLabelHoehe->setValue(data(ModelEtiketten::ColHoehe).toDouble());
    if (!ui->tbAbstandHor->hasFocus())
        ui->tbAbstandHor->setValue(data(ModelEtiketten::ColAbstandHor).toDouble());
    if (!ui->tbAbstandVert->hasFocus())
        ui->tbAbstandVert->setValue(data(ModelEtiketten::ColAbstandVert).toDouble());
    bogenAnzeigen();
}

void DlgEtikett::on_tbAnzahl_valueChanged(int value)
{
    if (ui->tbAnzahl->hasFocus())
        setData(ModelEtiketten::ColAnzahl, value);
}

void DlgEtikett::on_tbLabelBreite_valueChanged(double value)
{
    if (ui->tbLabelBreite->hasFocus())
    {
        setData(ModelEtiketten::ColBreite, value);
        if (ui->cbSeitenverhaeltnis->isChecked())
        {
            QRectF rect = ui->viewSvg->viewBoxF();
            setData(ModelEtiketten::ColHoehe, value * rect.height() / rect.width());
        }
    }
}

void DlgEtikett::on_tbLabelHoehe_valueChanged(double value)
{
    if (ui->tbLabelHoehe->hasFocus())
    {
        setData(ModelEtiketten::ColHoehe, value);
        if (ui->cbSeitenverhaeltnis->isChecked())
        {
            QRectF rect = ui->viewSvg->viewBoxF();
            setData(ModelEtiketten::ColBreite, value * rect.width() / rect.height());
        }
    }
}

void DlgEtikett::on_cbSeitenverhaeltnis_clicked(bool checked)
{
    if (checked)
    {
        QRectF rect = ui->viewSvg->viewBoxF();
        setData(ModelEtiketten::ColHoehe,  ui->tbLabelBreite->value() * rect.height() / rect.width());
    }
}

void DlgEtikett::on_btnGroesseAusSvg_clicked()
{
    QRectF rect = ui->viewSvg->viewBoxF();
    setData(ModelEtiketten::ColBreite, rect.width());
    setData(ModelEtiketten::ColHoehe, rect.height());
}

void DlgEtikett::on_btnBackgroundColor_clicked()
{
    QColorDialog dlg(data(ModelEtiketten::ColHintergrundfarbe).toUInt(), this);
    if (dlg.exec() == QDialog::Accepted) {
        setData(ModelEtiketten::ColHintergrundfarbe, dlg.selectedColor().rgb()&0xffffff);
        updateSvg();
    }
}

void DlgEtikett::on_tbAbstandHor_valueChanged(double value)
{
    if (ui->tbAbstandHor->hasFocus())
        setData(ModelEtiketten::ColAbstandHor, value);
}

void DlgEtikett::on_tbAbstandVert_valueChanged(double value)
{
    if (ui->tbAbstandVert->hasFocus())
        setData(ModelEtiketten::ColAbstandVert, value);
}

void DlgEtikett::on_btnTagNeu_clicked()
{
    QMap<int, QVariant> values({{ModelTags::ColSudID, mSud->id()},
                                {ModelTags::ColKey, tr("Neuer Tag")}});
    ProxyModel *model = mSud->modelTags();
    int row = model->append(values);
    if (row >= 0)
    {
        QModelIndex index = model->index(row, ModelTags::ColKey);
        ui->tableTags->setCurrentIndex(index);
        ui->tableTags->scrollTo(index);
        ui->tableTags->edit(index);
    }
}

void DlgEtikett::on_btnTagLoeschen_clicked()
{
    ProxyModel *model = mSud->modelTags();
    QModelIndexList indices = ui->tableTags->selectionModel()->selectedIndexes();
    std::sort(indices.begin(), indices.end(), [](const QModelIndex & a, const QModelIndex & b){ return a.row() > b.row(); });
    for (const QModelIndex& index : std::as_const(indices))
        model->removeRow(index.row());
}

void DlgEtikett::onFilterChanged()
{
    ProxyModelSud *model = static_cast<ProxyModelSud*>(ui->table->model());
    ProxyModel proxy;
    proxy.setSourceModel(bh->modelSud());
    ui->lblFilter->setText(QString::number(model->rowCount()) + " / " + QString::number(proxy.rowCount()));
}

void DlgEtikett::on_tbFilter_textChanged(const QString &pattern)
{
    static_cast<ProxyModelSud*>(ui->table->model())->setFilterText(pattern);
}

// ---------------------------------------------------------------------------------------------
// ext-s19a: Etikettenbogen

void DlgEtikett::bogenAufbauen(QVBoxLayout *layout)
{
    QGroupBox *box = new QGroupBox(tr("Etikettenbogen"), ui->scrollAreaWidgetContents);
    box->setToolTip(tr("Vorgestanzte Etiketten auf einem Blatt: Das Raster wird ab der Papierkante gesetzt, "
                       "unabhängig von den Rändern des Druckers. „frei“ = bisheriges Verhalten mit Etikettgröße und Abständen unten."));
    QVBoxLayout *v = new QVBoxLayout(box);
    mCbBogen = new ComboBox(box);
    v->addWidget(mCbBogen);
    QHBoxLayout *knoepfe = new QHBoxLayout();
    mBtnBogenKopieren = new QPushButton(tr("Als eigenen Bogen speichern…"), box);
    mBtnBogenKopieren->setToolTip(tr("Speichert die Werte unter einem eigenen Namen; eigene Bögen sind änderbar."));
    mBtnBogenLoeschen = new QPushButton(tr("Löschen"), box);
    knoepfe->addWidget(mBtnBogenKopieren);
    knoepfe->addWidget(mBtnBogenLoeschen);
    v->addLayout(knoepfe);

    mBogenFelder = new QWidget(box);
    QFormLayout *f = new QFormLayout(mBogenFelder);
    f->setContentsMargins(0, 0, 0, 0);
    auto mm = [&](double max, int dez = 1) {
        QDoubleSpinBox *s = new DoubleSpinBox(mBogenFelder);
        s->setRange(0.0, max);
        s->setDecimals(dez);
        s->setSingleStep(0.5);
        s->setSuffix(QStringLiteral(" mm"));
        s->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        connect(s, &QDoubleSpinBox::valueChanged, this, &DlgEtikett::bogenFelderGeaendert);
        return s;
    };
    auto anzahl = [&](int max) {
        QSpinBox *s = new SpinBox(mBogenFelder);
        s->setRange(1, max);
        s->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        connect(s, &QSpinBox::valueChanged, this, &DlgEtikett::bogenFelderGeaendert);
        return s;
    };
    mSbBogenBreite = mm(1000.0, 2);
    mSbBogenHoehe = mm(1000.0, 2);
    mSbSpalten = anzahl(50);
    mSbZeilen = anzahl(100);
    mSbRandOben = mm(500.0, 2);
    mSbRandLinks = mm(500.0, 2);
    mSbBogenAbstandHor = mm(100.0, 2);
    mSbBogenAbstandVert = mm(100.0, 2);
    f->addRow(tr("Etikett Breite"), mSbBogenBreite);
    f->addRow(tr("Etikett Höhe"), mSbBogenHoehe);
    f->addRow(tr("Spalten"), mSbSpalten);
    f->addRow(tr("Zeilen"), mSbZeilen);
    f->addRow(tr("Rand oben"), mSbRandOben);
    f->addRow(tr("Rand links"), mSbRandLinks);
    f->addRow(tr("Abstand horizontal"), mSbBogenAbstandHor);
    f->addRow(tr("Abstand vertikal"), mSbBogenAbstandVert);
    mSbBogenAbstandHor->setToolTip(tr("Abstand zwischen zwei Etiketten = Rasterabstand (Mitte zu Mitte) − Breite; laut Verpackung."));
    mSbRandOben->setToolTip(tr("Abstand von der oberen Papierkante bis zum ersten Etikett."));
    v->addWidget(mBogenFelder);

    QFormLayout *s = new QFormLayout();
    QHBoxLayout *start = new QHBoxLayout();
    mSbStartZeile = new SpinBox(box);
    mSbStartSpalte = new SpinBox(box);
    mSbStartZeile->setMinimumWidth(50);
    mSbStartSpalte->setMinimumWidth(50);
    start->addWidget(new QLabel(tr("Zeile"), box));
    start->addWidget(mSbStartZeile);
    start->addWidget(new QLabel(tr("Spalte"), box));
    start->addWidget(mSbStartSpalte);
    s->addRow(tr("Erstes freies Etikett"), start);
    const QString tipStart = tr("Startposition auf einem angebrochenen Bogen. Sie gehört zum Bogen, nicht zum Sud, "
                                "und wird nach dem Drucken auf Wunsch weitergeschaltet.");
    mSbStartZeile->setToolTip(tipStart);
    mSbStartSpalte->setToolTip(tipStart);
    connect(mSbStartZeile, &QSpinBox::valueChanged, this, [this]() {
        if (!mBogenAufbau && rasterAktiv())
            startSetzen(bogen().index(mSbStartZeile->value(), mSbStartSpalte->value()));
    });
    connect(mSbStartSpalte, &QSpinBox::valueChanged, this, [this]() {
        if (!mBogenAufbau && rasterAktiv())
            startSetzen(bogen().index(mSbStartZeile->value(), mSbStartSpalte->value()));
    });
    QHBoxLayout *versatz = new QHBoxLayout();
    mSbVersatzX = new DoubleSpinBox(box);
    mSbVersatzY = new DoubleSpinBox(box);
    for (QDoubleSpinBox *sb : {mSbVersatzX, mSbVersatzY})
    {
        sb->setMinimumWidth(60);
        sb->setRange(-20.0, 20.0);
        sb->setDecimals(1);
        sb->setSingleStep(0.5);
        sb->setSuffix(QStringLiteral(" mm"));
        sb->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        sb->setToolTip(tr("Feinjustage für den Drucker: positiv = nach rechts bzw. unten. Mit einem Testbogen auf Normalpapier ermitteln."));
        connect(sb, &QDoubleSpinBox::valueChanged, this, [this]() {
            if (mBogenAufbau)
                return;
            gSettings->setValueInGroup(GruppeEtikett, QStringLiteral("Versatz/") + druckerName(),
                                       QStringLiteral("%1;%2").arg(mSbVersatzX->value()).arg(mSbVersatzY->value()));
        });
    }
    versatz->addWidget(new QLabel(QStringLiteral("x"), box));
    versatz->addWidget(mSbVersatzX);
    versatz->addWidget(new QLabel(QStringLiteral("y"), box));
    versatz->addWidget(mSbVersatzY);
    s->addRow(tr("Druckversatz"), versatz);
    v->addLayout(s);
    mLblVersatz = new QLabel(box);
    mLblVersatz->setWordWrap(true);
    v->addWidget(mLblVersatz);

    QHBoxLayout *aktionen = new QHBoxLayout();
    QPushButton *fuellen = new QPushButton(tr("Bogen füllen"), box);
    fuellen->setToolTip(tr("Anzahl = freie Etiketten ab der Startposition bis zum Ende des Bogens."));
    QPushButton *test = new QPushButton(tr("Testbogen…"), box);
    test->setToolTip(tr("Druckt nur die Umrisse aller Etiketten mit Nummer. Auf Normalpapier drucken, gegen das Licht "
                        "auf den Etikettenbogen legen und bei Bedarf den Druckversatz anpassen."));
    aktionen->addWidget(fuellen);
    aktionen->addWidget(test);
    v->addLayout(aktionen);
    connect(fuellen, &QPushButton::clicked, this, &DlgEtikett::bogenFuellen);
    connect(test, &QPushButton::clicked, this, &DlgEtikett::testbogen);

    mLblBogenInfo = new QLabel(box);
    mLblBogenInfo->setWordWrap(true);
    mLblBogenInfo->setTextFormat(Qt::RichText);
    v->addWidget(mLblBogenInfo);

    layout->insertWidget(0, box);

    connect(mCbBogen, &QComboBox::activated, this, &DlgEtikett::bogenGewaehlt);
    connect(mBtnBogenKopieren, &QPushButton::clicked, this, &DlgEtikett::bogenKopieren);
    connect(mBtnBogenLoeschen, &QPushButton::clicked, this, &DlgEtikett::bogenLoeschen);
    bogenListeLaden();
}

void DlgEtikett::bogenListeLaden()
{
    mBoegen = Etikettenbogen::mitgeliefert();
    mBoegen.append(Etikettenbogen::ausJson(gSettings->valueInGroup(GruppeEtikett, "BoegenEigen").toString()));
    const QString aktiv = gSettings->valueInGroup(GruppeEtikett, "Bogen").toString();
    mBogenIndex = -1;
    mBogenAufbau = true;
    mCbBogen->clear();
    mCbBogen->addItem(tr("frei (wie bisher, ohne Bogenraster)"));
    for (int i = 0; i < mBoegen.size(); ++i)
    {
        mCbBogen->addItem((mBoegen[i].eigen ? tr("Eigener: %1") : QStringLiteral("%1")).arg(mBoegen[i].name), i);
        if (mBoegen[i].name == aktiv)
            mBogenIndex = i;
    }
    mCbBogen->setCurrentIndex(mBogenIndex + 1);
    mBogenAufbau = false;
    bogenAnzeigen();
}

void DlgEtikett::bogenEigeneSpeichern()
{
    QList<Etikettenbogen> eigene;
    for (const Etikettenbogen &b : std::as_const(mBoegen))
        if (b.eigen)
            eigene.append(b);
    gSettings->setValueInGroup(GruppeEtikett, "BoegenEigen", Etikettenbogen::zuJson(eigene));
}

void DlgEtikett::bogenGewaehlt(int index)
{
    mBogenIndex = index - 1;
    gSettings->setValueInGroup(GruppeEtikett, "Bogen", rasterAktiv() ? bogen().name : QString());
    bogenAnzeigen();
}

void DlgEtikett::bogenFelderGeaendert()
{
    if (mBogenAufbau || !rasterAktiv() || !bogen().eigen)
        return;
    Etikettenbogen &b = mBoegen[mBogenIndex];
    b.breite = mSbBogenBreite->value();
    b.hoehe = mSbBogenHoehe->value();
    b.spalten = mSbSpalten->value();
    b.zeilen = mSbZeilen->value();
    b.randOben = mSbRandOben->value();
    b.randLinks = mSbRandLinks->value();
    b.abstandHor = mSbBogenAbstandHor->value();
    b.abstandVert = mSbBogenAbstandVert->value();
    bogenEigeneSpeichern();
    bogenAnzeigen();
}

void DlgEtikett::bogenKopieren()
{
    Etikettenbogen neu = rasterAktiv() ? bogen() : Etikettenbogen();
    if (!rasterAktiv())
    {
        // aus den bisherigen Werten des Suds
        neu.breite = ui->tbLabelBreite->value();
        neu.hoehe = ui->tbLabelHoehe->value();
        neu.abstandHor = ui->tbAbstandHor->value();
        neu.abstandVert = ui->tbAbstandVert->value();
        neu.randOben = data(ModelEtiketten::ColRandOben).toDouble();
        neu.randLinks = data(ModelEtiketten::ColRandLinks).toDouble();
        neu.spalten = qMax(1, static_cast<int>((neu.papierBreite - neu.randLinks + neu.abstandHor) / qMax(1.0, neu.breite + neu.abstandHor)));
        neu.zeilen = qMax(1, static_cast<int>((neu.papierHoehe - neu.randOben + neu.abstandVert) / qMax(1.0, neu.hoehe + neu.abstandVert)));
    }
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("Eigener Etikettenbogen"),
                                               tr("Name, z. B. Hersteller und Artikelnummer von der Verpackung:"),
                                               QLineEdit::Normal, rasterAktiv() ? tr("%1 (eigen)").arg(bogen().name) : QString(), &ok).trimmed();
    if (!ok || name.isEmpty())
        return;
    for (const Etikettenbogen &b : std::as_const(mBoegen))
    {
        if (b.name == name)
        {
            QMessageBox::warning(this, windowTitle(), tr("Einen Bogen mit diesem Namen gibt es schon."));
            return;
        }
    }
    neu.name = name;
    neu.eigen = true;
    mBoegen.append(neu);
    bogenEigeneSpeichern();
    gSettings->setValueInGroup(GruppeEtikett, "Bogen", name);
    bogenListeLaden();
}

void DlgEtikett::bogenLoeschen()
{
    if (!rasterAktiv() || !bogen().eigen)
        return;
    if (QMessageBox::question(this, windowTitle(), tr("Eigenen Bogen „%1“ löschen?").arg(bogen().name)) != QMessageBox::Yes)
        return;
    mBoegen.removeAt(mBogenIndex);
    bogenEigeneSpeichern();
    gSettings->setValueInGroup(GruppeEtikett, "Bogen", QString());
    bogenListeLaden();
}

int DlgEtikett::startIndex() const
{
    if (!rasterAktiv())
        return 0;
    const int n = bogen().proBogen();
    const int i = gSettings->valueInGroup(GruppeEtikett, QStringLiteral("Start/") + bogen().name, 0).toInt();
    return n > 0 ? qBound(0, i, n - 1) : 0;
}

void DlgEtikett::startSetzen(int index)
{
    if (!rasterAktiv())
        return;
    const int n = bogen().proBogen();
    gSettings->setValueInGroup(GruppeEtikett, QStringLiteral("Start/") + bogen().name, n > 0 ? ((index % n) + n) % n : 0);
    bogenAnzeigen();
}

QString DlgEtikett::druckerName() const
{
    QString name = gSettings->valueInGroup("General", "DefaultPrinterEtikette").toString();
  #ifdef QT_PRINTSUPPORT_LIB
    if (name.isEmpty())
        name = QPrinterInfo::defaultPrinterName();
  #endif
    return name.isEmpty() ? tr("Standarddrucker") : name;
}

QPointF DlgEtikett::versatz() const
{
    const QStringList t = gSettings->valueInGroup(GruppeEtikett, QStringLiteral("Versatz/") + druckerName()).toString().split(';');
    if (t.size() != 2)
        return QPointF();
    return QPointF(t[0].toDouble(), t[1].toDouble());
}

void DlgEtikett::bogenAnzeigen()
{
    if (!mCbBogen)
        return;
    mBogenAufbau = true;
    const bool raster = rasterAktiv();
    const bool eigen = raster && bogen().eigen;
    mCbBogen->setCurrentIndex(mBogenIndex + 1);
    mBogenFelder->setVisible(raster);
    mBogenFelder->setEnabled(eigen);
    mBogenFelder->setToolTip(raster && !eigen ? tr("Mitgelieferter Bogen: zum Ändern „Als eigenen Bogen speichern…“.") : QString());
    mBtnBogenLoeschen->setEnabled(eigen);
    const bool vorlage = ui->cbAuswahl->currentIndex() != 0;
    ui->groupBox_4->setEnabled(vorlage && !raster);
    // Trennlinie gilt auch im Bogenraster, nur die Abstaende kommen vom Bogen
    ui->groupBox_2->setEnabled(vorlage);
    ui->tbAbstandHor->setEnabled(!raster);
    ui->tbAbstandVert->setEnabled(!raster);
    ui->groupBox_4->setToolTip(raster ? tr("Im Bogenraster gelten die Maße des Bogens.") : QString());
    mSbStartZeile->setEnabled(raster);
    if (mBoxMotive)
    {
        mBoxMotive->setEnabled(raster && vorlage && mSud->row() >= 0);
        mBoxMotive->setToolTip(raster ? QString() : tr("Weitere Motive gibt es nur im Bogenraster (Etikettenbogen oben wählen)."));
    }
    mSbStartSpalte->setEnabled(raster);
    const QPointF vs = versatz();
    mSbVersatzX->setValue(vs.x());
    mSbVersatzY->setValue(vs.y());
    mLblVersatz->setText(tr("Druckversatz gilt für: %1").arg(druckerName()));
    if (!raster)
    {
        mLblBogenInfo->setText(tr("Etiketten werden wie bisher ab dem bedruckbaren Bereich gesetzt."));
        mBogenAufbau = false;
        return;
    }
    const Etikettenbogen &b = bogen();
    mSbBogenBreite->setValue(b.breite);
    mSbBogenHoehe->setValue(b.hoehe);
    mSbSpalten->setValue(b.spalten);
    mSbZeilen->setValue(b.zeilen);
    mSbRandOben->setValue(b.randOben);
    mSbRandLinks->setValue(b.randLinks);
    mSbBogenAbstandHor->setValue(b.abstandHor);
    mSbBogenAbstandVert->setValue(b.abstandVert);
    const int start = startIndex();
    mSbStartZeile->setRange(1, qMax(1, b.zeilen));
    mSbStartSpalte->setRange(1, qMax(1, b.spalten));
    mSbStartZeile->setValue(b.zeile(start));
    mSbStartSpalte->setValue(b.spalte(start));
    const int anzahl = gesamtAnzahl();
    const int seiten = b.seiten(anzahl, start);
    QString info = QStringLiteral("<b>%1</b><br/>").arg(b.beschreibung().toHtmlEscaped());
    info += (anzahl == 1 ? tr("Druck: 1 Etikett") : tr("Druck: %1 Etiketten").arg(anzahl)) + QStringLiteral(" ")
            + (motiveAnzahl() > 0 ? tr("(davon %1 weitere Motive)").arg(motiveAnzahl()) + QStringLiteral(" ") : QString())
            + tr("ab Zeile %1, Spalte %2").arg(b.zeile(start)).arg(b.spalte(start)) + QStringLiteral(" ⇒ ")
            + (seiten == 1 ? tr("1 Bogen") : tr("%1 Bögen").arg(seiten));
    // Seitenverhaeltnis der Vorlage gegen das Etikett
    const QRectF vb = ui->viewSvg->viewBoxF();
    if (!mTemplateFilePath.isEmpty() && vb.width() > 0.0 && vb.height() > 0.0 && b.hoehe > 0.0)
    {
        const double v = (vb.width() / vb.height()) / (b.breite / b.hoehe);
        if (v > 1.05 || v < 0.95)
            info += QStringLiteral("<br/><span style='color:#c06000;'>⚠ %1</span>")
                        .arg(tr("Die Vorlage hat ein anderes Seitenverhältnis (%1 × %2) als das Etikett; sie wird unverzerrt eingepasst. "
                                "Besser eine Vorlage in Etikettgröße verwenden.")
                                 .arg(QLocale().toString(vb.width(), 'f', 0), QLocale().toString(vb.height(), 'f', 0)).toHtmlEscaped());
    }
    const QStringList w = b.warnungen();
    for (const QString &s : w)
        info += QStringLiteral("<br/><span style='color:#c06000;'>⚠ %1</span>").arg(s.toHtmlEscaped());
    mLblBogenInfo->setText(info);
    mBogenAufbau = false;
}

void DlgEtikett::bogenFuellen()
{
    if (!rasterAktiv())
        return;
    if (alleFlaschen())
    {
        QMessageBox::information(this, windowTitle(), tr("Bei „Etiketten für alle Flaschen des Suds“ ergibt sich die Anzahl aus dem Reiter Abfüllen."));
        return;
    }
    const int frei = bogen().proBogen() - startIndex() - motiveAnzahl();
    if (frei <= 0)
    {
        QMessageBox::information(this, windowTitle(), tr("Die weiteren Motive füllen den Bogen bereits."));
        return;
    }
    if (mSud->modelEtiketten()->rowCount() > 0)
    {
        setData(ModelEtiketten::ColAnzahl, frei);
        updateValues();
    }
}

void DlgEtikett::testbogen()
{
    if (!rasterAktiv())
    {
        QMessageBox::information(this, windowTitle(), tr("Bitte zuerst einen Etikettenbogen wählen."));
        return;
    }
    mTestbogen = true;
    printPreview();
    mTestbogen = false;
}

#ifdef QT_PRINTSUPPORT_LIB
void DlgEtikett::druckenImRaster(QPrinter *printer)
{
    if (!rasterAktiv())
        return;
    const Etikettenbogen b = bogen();
    if (!b.gueltig())
        return;
    QWidget* parent = qobject_cast<QWidget*>(sender());
    if (parent)
        parent->setEnabled(false);

    const QPointF vs = versatz();
    const int n = b.proBogen();
    const int start = mTestbogen ? 0 : startIndex();

    // Auftraege: Vorlage des Suds, danach die weiteren Motive (ext-s19c)
    QList<Motiv> auftraege;
    if (!mTestbogen)
        auftraege = druckAuftraege();
    int anzahl = mTestbogen ? n : 0;
    for (const Motiv &a : std::as_const(auftraege))
        anzahl += a.anzahl;

    const QString currentPath = QDir::currentPath();
    SvgView svgView;
    Mustache::Renderer mustacheRenderer;
    mTemplateTags[QStringLiteral("N")] = anzahl;
    QString svg_template;
    bool constSvg = true;
    int auftrag = -1;
    int auftragEnde = 0;
    auto auftragLaden = [&]() {
        svg_template.clear();
        etikettFlasche(auftraege[auftrag].flasche);
        QFile file(auftraege[auftrag].pfad);
        if (file.open(QIODevice::ReadOnly | QIODevice::Text))
        {
            svg_template = QString::fromUtf8(file.readAll());
            file.close();
        }
        QDir::setCurrent(QFileInfo(auftraege[auftrag].pfad).absolutePath());
        constSvg = !svg_template.contains(QStringLiteral("{{n}}"));
        if (svg_template.isEmpty())
            svgView.clear();
        else if (constSvg)
        {
            Mustache::QtVariantContext context(mTemplateTags);
            svgView.load(mustacheRenderer.render(svg_template, &context).toUtf8());
        }
    };

    QPainter painter(printer);
    // Koordinaten in mm ab Papierkante (Vollseite)
    const QRectF seite = printer->pageLayout().fullRectPixels(printer->resolution());
    const double pxProMm = seite.width() / b.papierBreite;
    painter.scale(pxProMm, pxProMm);
    const QColor bgColor = data(ModelEtiketten::ColHintergrundfarbe).toUInt();
    QPen umriss(Qt::darkRed, 0.2, Qt::DashLine);
    QFont schrift = painter.font();
    schrift.setPointSizeF(9.0);

    // Vorlage unverzerrt und zentriert in die Zelle einpassen
    auto einpassen = [&svgView](const QRectF &ziel) {
        const QRectF vb = svgView.renderer() ? svgView.renderer()->viewBoxF() : QRectF();
        if (vb.width() <= 0.0 || vb.height() <= 0.0)
            return ziel;
        const QSizeF s = vb.size().scaled(ziel.size(), Qt::KeepAspectRatio);
        return QRectF(ziel.x() + (ziel.width() - s.width()) / 2.0, ziel.y() + (ziel.height() - s.height()) / 2.0, s.width(), s.height());
    };

    int zelle = start;
    for (int i = 0; i < anzahl; ++i, ++zelle)
    {
        if (zelle >= n)
        {
            printer->newPage();
            zelle = 0;
        }
        const QRectF rect(b.position(zelle) + vs, b.groesse());
        while (!mTestbogen && i >= auftragEnde && auftrag + 1 < auftraege.size())
        {
            ++auftrag;
            auftragEnde += auftraege[auftrag].anzahl;
            if (auftraege[auftrag].anzahl > 0)
                auftragLaden();
        }
        if (mTestbogen)
        {
            painter.setPen(QPen(Qt::black, 0.2));
            painter.setBrush(Qt::NoBrush);
            painter.drawRect(rect);
            // Text in Geraetepixeln, sonst skaliert die Schrift mit
            painter.save();
            painter.resetTransform();
            painter.setFont(schrift);
            painter.drawText(QRectF(rect.x() * pxProMm, rect.y() * pxProMm, rect.width() * pxProMm, rect.height() * pxProMm),
                             Qt::AlignCenter, tr("Nr. %1\nZeile %2, Spalte %3").arg(zelle + 1).arg(b.zeile(zelle)).arg(b.spalte(zelle)));
            painter.restore();
            continue;
        }
        if (bgColor.isValid() && bgColor != Qt::transparent)
        {
            painter.setPen(Qt::NoPen);
            painter.setBrush(bgColor);
            painter.drawRect(rect);
        }
        if (!constSvg)
        {
            mTemplateTags[QStringLiteral("n")] = i + 1;
            Mustache::QtVariantContext context(mTemplateTags);
            svgView.load(mustacheRenderer.render(svg_template, &context).toUtf8());
        }
        if (alsBild(printer))
        {
            const double bildPxProMm = pxProMm * bildFaktor(pxProMm);
            QImage image(qRound(rect.width() * bildPxProMm), qRound(rect.height() * bildPxProMm), QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            QPainter imagePainter(&image);
            if (svgView.renderer())
            {
                const QRectF ziel = einpassen(QRectF(0, 0, rect.width(), rect.height()));
                svgView.renderer()->render(&imagePainter, QRectF(ziel.topLeft() * bildPxProMm, ziel.size() * bildPxProMm));
            }
            imagePainter.end();
            painter.drawImage(rect, image);
        }
        else if (svgView.renderer())
        {
            svgView.renderer()->render(&painter, einpassen(rect));
        }
        if (ui->cbDividingLine->isChecked())
        {
            painter.setPen(umriss);
            painter.setBrush(Qt::NoBrush);
            painter.drawRect(rect);
        }
    }
    painter.end();

    QDir::setCurrent(currentPath);
    etikettFlasche(0.0);
    mTemplateTags[QStringLiteral("N")] = "N";
    mTemplateTags[QStringLiteral("n")] = "n";
    if (parent)
        parent->setEnabled(true);
}

void DlgEtikett::nachDruckFragen(int anzahl)
{
    if (!rasterAktiv() || anzahl <= 0)
        return;
    const Etikettenbogen &b = bogen();
    const int n = b.proBogen();
    const int neu = (startIndex() + anzahl) % n;
    const QString text = neu == 0
            ? tr("Wurden die Etiketten auf den Bogen gedruckt? Der Bogen ist dann voll; der nächste Druck beginnt auf einem neuen Bogen.")
            : tr("Wurden die Etiketten auf den Bogen gedruckt? Dann ist das nächste freie Etikett Zeile %1, Spalte %2.")
                  .arg(b.zeile(neu)).arg(b.spalte(neu));
    // ext-s22: Rueckfrage auf dem Heap; wird der Dialog waehrenddessen geschlossen (deleteLater im
    // verschachtelten Event-Loop), endet exec() sauber und es wird nichts mehr angefasst.
    QPointer<DlgEtikett> self(this);
    QPointer<QMessageBox> box = new QMessageBox(QMessageBox::Question, tr("Startposition weiterschalten?"), text,
                                                QMessageBox::Yes | QMessageBox::No, this);
    const int antwort = box->exec();
    if (!self)
        return;
    delete box;
    if (antwort == QMessageBox::Yes)
        startSetzen(neu);
}
#endif

void DlgEtikett::vorlageAufbauen(QVBoxLayout *layout)
{
    QGroupBox *box = new QGroupBox(tr("Platzhalter und Vorlage"), ui->scrollAreaWidgetContents);
    QVBoxLayout *v = new QVBoxLayout(box);
    QLabel *intro = new QLabel(tr("Platzhalter werden beim Druck durch die Werte des Suds ersetzt. In Inkscape genau so "
                                  "eintippen, wie in der ersten Spalte angezeigt (mit den doppelten geschweiften Klammern). "
                                  "Angehakte Platzhalter kommen in den Entwurf."), box);
    intro->setWordWrap(true);
    v->addWidget(intro);
    mTreePlatzhalter = new QTreeWidget(box);
    mTreePlatzhalter->setColumnCount(2);
    mTreePlatzhalter->setHeaderLabels({tr("Platzhalter"), tr("Wert dieses Suds")});
    mTreePlatzhalter->setMinimumHeight(260);
    mTreePlatzhalter->setRootIsDecorated(true);
    mTreePlatzhalter->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    mTreePlatzhalter->setToolTip(tr("Haken: kommt in den Entwurf. Doppelklick: im Bearbeitungsmodus an der Cursorposition "
                                    "einfügen, sonst in die Zwischenablage kopieren."));
    v->addWidget(mTreePlatzhalter);
    mLblPlatzhalter = new QLabel(box);
    mLblPlatzhalter->setWordWrap(true);
    mLblPlatzhalter->setTextInteractionFlags(Qt::TextSelectableByMouse);
    v->addWidget(mLblPlatzhalter);

    QHBoxLayout *mhd = new QHBoxLayout();
    mhd->addWidget(new QLabel(tr("Mindesthaltbarkeit = Abfülldatum +"), box));
    mSbMhd = new SpinBox(box);
    mSbMhd->setRange(1, 60);
    mSbMhd->setSuffix(tr(" Monate"));
    mSbMhd->setMinimumWidth(100);
    mSbMhd->setToolTip(tr("Für {{Etikett.MHD}} und {{Etikett.MHDMonat}}"));
    mSbMhd->setValue(gSettings->valueInGroup(GruppeEtikett, "MHDMonate", 6).toInt());
    mhd->addWidget(mSbMhd);
    mhd->addStretch();
    v->addLayout(mhd);
    connect(mSbMhd, &QSpinBox::valueChanged, this, [this](int wert) {
        gSettings->setValueInGroup(GruppeEtikett, "MHDMonate", wert);
        updateTemplateTags();
    });

    QHBoxLayout *knoepfe = new QHBoxLayout();
    QPushButton *erstellen = new QPushButton(tr("Etikettvorlage erstellen…"), box);
    erstellen->setToolTip(tr("Erzeugt einen Entwurf in Etikettgröße mit den angehakten Platzhaltern, "
                             "der anschließend in Inkscape gestaltet wird."));
    QPushButton *hilfe = new QPushButton(tr("Hilfe: Inkscape…"), box);
    knoepfe->addWidget(erstellen);
    knoepfe->addWidget(hilfe);
    v->addLayout(knoepfe);

    mLblPruefung = new QLabel(box);
    mLblPruefung->setWordWrap(true);
    mLblPruefung->setTextFormat(Qt::RichText);
    v->addWidget(mLblPruefung);

    layout->insertWidget(1, box);

    connect(erstellen, &QPushButton::clicked, this, &DlgEtikett::vorlageErstellen);
    connect(hilfe, &QPushButton::clicked, this, &DlgEtikett::inkscapeHilfe);
    connect(mTreePlatzhalter, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem *item) { platzhalterDoppelklick(item); });
    connect(mTreePlatzhalter, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem *item) {
        const QString pfad = item->data(0, Qt::UserRole).toString();
        if (pfad.isEmpty())
            return;
        if (item->checkState(0) == Qt::Checked)
            mPlatzhalterAuswahl.insert(pfad);
        else
            mPlatzhalterAuswahl.remove(pfad);
    });
    connect(mTreePlatzhalter, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem *item) {
        if (!item || item->data(0, Qt::UserRole).toString().isEmpty())
        {
            mLblPlatzhalter->clear();
            return;
        }
        mLblPlatzhalter->setText(QStringLiteral("%1 – %2").arg(item->text(0), item->data(1, Qt::UserRole).toString()));
    });
    platzhalterAktualisieren();
}

void DlgEtikett::platzhalterAktualisieren()
{
    if (!mTreePlatzhalter)
        return;
    QList<Etikettvorlage::Platzhalter> liste = Etikettvorlage::katalog();
    if (!mPlatzhalterAuswahlInit)
    {
        for (const Etikettvorlage::Platzhalter &p : std::as_const(liste))
            if (p.standard)
                mPlatzhalterAuswahl.insert(p.pfad);
        mPlatzhalterAuswahlInit = true;
    }
    liste.append(Etikettvorlage::eigeneTags(mTemplateTags));

    const QString aktuell = mTreePlatzhalter->currentItem() ? mTreePlatzhalter->currentItem()->data(0, Qt::UserRole).toString() : QString();
    QSet<QString> zu;
    for (int i = 0; i < mTreePlatzhalter->topLevelItemCount(); ++i)
        if (!mTreePlatzhalter->topLevelItem(i)->isExpanded())
            zu.insert(mTreePlatzhalter->topLevelItem(i)->text(0));
    const bool erstesMal = mTreePlatzhalter->topLevelItemCount() == 0;

    QSignalBlocker blocker(mTreePlatzhalter);
    mTreePlatzhalter->clear();
    QMap<QString, QTreeWidgetItem*> gruppen;
    QTreeWidgetItem *auswahl = nullptr;
    for (const Etikettvorlage::Platzhalter &p : std::as_const(liste))
    {
        QTreeWidgetItem *g = gruppen.value(p.gruppe);
        if (!g)
        {
            g = new QTreeWidgetItem(mTreePlatzhalter, {p.gruppe});
            g->setFlags(Qt::ItemIsEnabled);
            QFont f = g->font(0);
            f.setBold(true);
            g->setFont(0, f);
            gruppen.insert(p.gruppe, g);
        }
        QString wert;
        if (p.pfad == QStringLiteral("n"))
            wert = tr("1, 2, 3 …");
        else if (p.pfad == QStringLiteral("N"))
            wert = QString::number(gesamtAnzahl());
        else
            wert = Etikettvorlage::wert(mTemplateTags, p.pfad).toString();
        QTreeWidgetItem *item = new QTreeWidgetItem(g, {p.platzhalter(), wert.isEmpty() ? tr("(leer)") : wert});
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
        item->setCheckState(0, mPlatzhalterAuswahl.contains(p.pfad) ? Qt::Checked : Qt::Unchecked);
        item->setData(0, Qt::UserRole, p.pfad);
        item->setData(1, Qt::UserRole, p.bedeutung);
        item->setToolTip(0, p.bedeutung);
        item->setToolTip(1, p.bedeutung);
        if (p.farbe && !wert.isEmpty())
            item->setData(1, Qt::DecorationRole, QColor(wert));
        if (wert.isEmpty())
            item->setForeground(1, QBrush(Qt::gray));
        if (p.pfad == aktuell)
            auswahl = item;
    }
    for (QTreeWidgetItem *g : std::as_const(gruppen))
        g->setExpanded(erstesMal || !zu.contains(g->text(0)));
    if (auswahl)
        mTreePlatzhalter->setCurrentItem(auswahl);
}

void DlgEtikett::platzhalterDoppelklick(QTreeWidgetItem *item)
{
    const QString pfad = item ? item->data(0, Qt::UserRole).toString() : QString();
    if (pfad.isEmpty())
        return;
    const QString text = item->text(0);
    if (ui->cbEditMode->isChecked() && !mTemplateFilePath.isEmpty())
    {
        ui->tbTemplate->setFocus();
        ui->tbTemplate->textCursor().insertText(text);
        mLblPlatzhalter->setText(tr("%1 an der Cursorposition eingefügt (Bearbeitungsmodus).").arg(text));
    }
    else
    {
        QApplication::clipboard()->setText(text);
        mLblPlatzhalter->setText(tr("%1 in die Zwischenablage kopiert – in Inkscape mit dem Textwerkzeug einfügen (Strg+V).").arg(text));
    }
}

void DlgEtikett::vorlageErstellen()
{
    if (checkSave())
        return;
    QList<Etikettvorlage::Platzhalter> auswahl;
    QList<Etikettvorlage::Platzhalter> alle = Etikettvorlage::katalog();
    alle.append(Etikettvorlage::eigeneTags(mTemplateTags));
    for (const Etikettvorlage::Platzhalter &p : std::as_const(alle))
        if (mPlatzhalterAuswahl.contains(p.pfad))
            auswahl.append(p);
    if (auswahl.isEmpty())
    {
        QMessageBox::information(this, tr("Etikettvorlage erstellen"), tr("Bitte zuerst die gewünschten Platzhalter anhaken."));
        return;
    }

    // Groesse: Bogen, sonst Etikettgroesse des Suds, sonst 70 x 36 mm
    double breite = 70.0, hoehe = 36.0;
    if (rasterAktiv())
    {
        breite = bogen().breite;
        hoehe = bogen().hoehe;
    }

    QDialog dlg(this);
    dlg.setWindowTitle(tr("Etikettvorlage erstellen"));
    QFormLayout *f = new QFormLayout(&dlg);
    QLineEdit *name = new QLineEdit(&dlg);
    name->setText(mSud->row() >= 0 ? mSud->getSudname() : tr("Mein Etikett"));
    auto mm = [&](double wert, double max) {
        QDoubleSpinBox *s = new DoubleSpinBox(&dlg);
        s->setRange(0.0, max);
        s->setDecimals(1);
        s->setSuffix(QStringLiteral(" mm"));
        s->setValue(wert);
        return s;
    };
    QDoubleSpinBox *sbB = mm(breite, 1000.0);
    QDoubleSpinBox *sbH = mm(hoehe, 1000.0);
    QDoubleSpinBox *sbR = mm(4.0, 30.0);
    sbB->setMinimum(5.0);
    sbH->setMinimum(5.0);
    sbR->setToolTip(tr("Hilfslinien in diesem Abstand zum Etikettenrand; wichtige Inhalte innerhalb halten. "
                       "Führungslinien werden nicht gedruckt."));
    f->addRow(tr("Name"), name);
    f->addRow(tr("Breite"), sbB);
    f->addRow(tr("Höhe"), sbH);
    f->addRow(tr("Sicherheitsabstand"), sbR);
    QLabel *hinweis = new QLabel(tr("Es entsteht ein <b>Entwurf</b>: die angehakten Platzhalter als einfache Textzeilen "
                                    "(%1 Stück). Gestaltung (Schrift, Farben, Bilder, Anordnung) anschließend in Inkscape; "
                                    "die Platzhalter dabei an einem Stück lassen.").arg(auswahl.size()), &dlg);
    hinweis->setWordWrap(true);
    f->addRow(hinweis);
    QDialogButtonBox *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    f->addRow(bb);
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    dlg.resize(460, dlg.sizeHint().height());
    if (dlg.exec() != QDialog::Accepted)
        return;

    QString dateiName = name->text().simplified();
    static const QRegularExpression reUngueltig(QStringLiteral("[\\\\/:*?\"<>|]"));
    dateiName.remove(reUngueltig);
    dateiName.replace(QLatin1Char(' '), QLatin1Char('_'));
    if (dateiName.isEmpty())
        dateiName = QStringLiteral("Etikett");
    QDir dir(gSettings->dataDir(3));
    if (!dir.exists())
        dir.mkpath(QStringLiteral("."));
    const QString pfad = dir.filePath(dateiName + QStringLiteral(".svg"));
    if (QFile::exists(pfad))
    {
        if (QMessageBox::question(this, tr("Etikettvorlage erstellen"),
                                  tr("Die Datei „%1“ gibt es schon. Überschreiben?").arg(QDir::toNativeSeparators(pfad))) != QMessageBox::Yes)
            return;
    }
    QFile file(pfad);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        QMessageBox::warning(this, tr("Etikettvorlage erstellen"), tr("Die Datei „%1“ konnte nicht geschrieben werden.").arg(QDir::toNativeSeparators(pfad)));
        return;
    }
    file.write(Etikettvorlage::svgErzeugen(auswahl, sbB->value(), sbH->value(), sbR->value()).toUtf8());
    file.close();

    // dem Sud zuordnen
    updateAuswahlListe();
    if (mSud->row() >= 0)
    {
        for (int i = 0; i < ui->cbAuswahl->count(); ++i)
        {
            if (ui->cbAuswahl->itemData(i).toString() == pfad)
            {
                ui->cbAuswahl->setCurrentIndex(i);
                on_cbAuswahl_activated(i);
                break;
            }
        }
        setData(ModelEtiketten::ColBreite, sbB->value());
        setData(ModelEtiketten::ColHoehe, sbH->value());
        updateValues();
    }

    QMessageBox box(QMessageBox::Information, tr("Etikettvorlage erstellt"),
                    tr("Der Entwurf wurde gespeichert:\n%1\n\nEr muss noch gestaltet werden: Datei in Inkscape öffnen, "
                       "gestalten, speichern und hier „Aktualisieren“ drücken. Hinweise unter „Hilfe: Inkscape…“.")
                        .arg(QDir::toNativeSeparators(pfad)),
                    QMessageBox::Ok, this);
    QPushButton *oeffnen = box.addButton(tr("Mit Standardprogramm öffnen"), QMessageBox::ActionRole);
    QPushButton *ordner = box.addButton(tr("Ordner öffnen"), QMessageBox::ActionRole);
    box.exec();
    if (box.clickedButton() == oeffnen)
        QDesktopServices::openUrl(QUrl::fromLocalFile(pfad));
    else if (box.clickedButton() == ordner)
        QDesktopServices::openUrl(QUrl::fromLocalFile(dir.absolutePath()));
}

void DlgEtikett::vorlagePruefen()
{
    if (!mLblPruefung)
        return;
    if (mTemplateFilePath.isEmpty())
    {
        mLblPruefung->setText(QStringLiteral("<span style='color:gray;'>%1</span>").arg(tr("Keine Vorlage gewählt.").toHtmlEscaped()));
        return;
    }
    QString svg;
    if (ui->cbEditMode->isChecked())
    {
        svg = ui->tbTemplate->toPlainText();
    }
    else
    {
        QFile file(mTemplateFilePath);
        if (file.open(QIODevice::ReadOnly | QIODevice::Text))
            svg = QString::fromUtf8(file.readAll());
    }
    const QList<Etikettvorlage::Befund> befunde = Etikettvorlage::pruefen(svg, mTemplateTags, QFileInfo(mTemplateFilePath).absolutePath());
    QString html = QStringLiteral("<b>%1</b>").arg(tr("Prüfung der Vorlage").toHtmlEscaped());
    if (mLadeFehler)
        html += QStringLiteral("<br/><span style='color:#c00000;'>✗ %1</span>")
                    .arg(tr("Die Vorlage konnte nicht geladen werden (Datei gesperrt, unvollständig gespeichert oder kein gültiges SVG). "
                            "„Aktualisieren“ erneut drücken.").toHtmlEscaped());
    if (befunde.isEmpty() && !mLadeFehler)
        html += QStringLiteral("<br/><span style='color:#008000;'>✓ %1</span>").arg(tr("Keine Probleme gefunden.").toHtmlEscaped());
    for (const Etikettvorlage::Befund &b : befunde)
        html += QStringLiteral("<br/><span style='color:%1;'>%2 %3</span>")
                    .arg(b.fehler ? QStringLiteral("#c00000") : QStringLiteral("#c06000"),
                         b.fehler ? QStringLiteral("✗") : QStringLiteral("⚠"), b.text.toHtmlEscaped());
    mLblPruefung->setText(html);
}

void DlgEtikett::inkscapeHilfe()
{
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Eigenes Etikett mit Inkscape"));
    QVBoxLayout *v = new QVBoxLayout(&dlg);
    QTextBrowser *text = new QTextBrowser(&dlg);
    text->setOpenExternalLinks(true);
    text->setHtml(tr(
        "<h3>Warum Inkscape?</h3>"
        "<p>Inkscape (<a href='https://inkscape.org'>inkscape.org</a>) ist kostenlos, läuft unter Windows, macOS und Linux und "
        "speichert direkt im SVG-Format, das der kleine Brauhelfer liest. Maße lassen sich in mm einstellen, Texte bleiben echter "
        "Text – nur so können die Platzhalter beim Druck ersetzt werden. Programme, die Text beim SVG-Export in Kurven umwandeln, "
        "sind ungeeignet.</p>"
        "<h3>Schritte</h3>"
        "<ol>"
        "<li>Platzhalter anhaken und <b>Etikettvorlage erstellen…</b> – der Entwurf hat schon die Etikettgröße in mm und "
        "Hilfslinien für den Sicherheitsabstand.</li>"
        "<li>Die Datei in Inkscape öffnen (Datei → Öffnen; der Ordner wird nach dem Erstellen angezeigt).</li>"
        "<li>Gestalten: Schrift, Größe und Farbe der Textzeilen ändern, verschieben, Formen und Bilder ergänzen. "
        "Wichtige Inhalte innerhalb der Hilfslinien halten – die meisten Drucker drucken nicht bis zum Papierrand.</li>"
        "<li>Weitere Platzhalter: hier im Dialog doppelklicken (kopiert in die Zwischenablage) und in Inkscape mit dem "
        "Textwerkzeug einfügen, oder genau so eintippen, z. B. <tt>{{Sud.Alkohol}}</tt>.</li>"
        "<li>Speichern (Strg+S, Format „Inkscape-SVG“).</li>"
        "<li>Hier <b>Aktualisieren</b> drücken: Die Vorschau zeigt das Etikett mit den Werten des Suds, darunter die Prüfung.</li>"
        "</ol>"
        "<h3>Worauf achten</h3>"
        "<ul>"
        "<li><b>Text mit einem Klick setzen</b>, nicht als Rahmen aufziehen. Aufgezogener Fließtext wird nicht angezeigt "
        "(ggf. Text → „In normalen Text umwandeln“).</li>"
        "<li><b>Platzhalter an einem Stück</b>: Wird nur ein Teil eines Platzhalters anders formatiert (z. B. ein Buchstabe fett), "
        "zerlegt Inkscape ihn und er wird nicht mehr ersetzt. Dann den Platzhalter löschen und neu eintippen.</li>"
        "<li><b>Bierfarbe</b>: Der Platzhalter <tt>{{Sud.FarbeRgb}}</tt> ist ein Farbwert. Im Entwurf füllt er einen Kreis. "
        "Diese Form nicht umfärben; für eigene Formen im XML-Editor (Strg+Umschalt+X) das Attribut "
        "<tt>fill</tt> auf <tt>{{Sud.FarbeRgb}}</tt> setzen.</li>"
        "<li><b>Keine Filter</b> (Unschärfe, Schlagschatten) und keine Masken – sie werden nicht angezeigt.</li>"
        "<li><b>Bilder einbetten</b> (beim Importieren „Einbetten“ wählen), sonst fehlen sie, wenn die Datei verschoben wird.</li>"
        "<li><b>Schriften</b> müssen auf dem Rechner installiert sein, der druckt. Feste Texte ohne Platzhalter können "
        "über Pfad → Objekt in Pfad umgewandelt werden; Platzhalter nie umwandeln.</li>"
        "<li>Fehlt einem Platzhalter der Wert (z. B. Abfülldatum vor dem Abfüllen), bleibt er leer.</li>"
        "</ul>"
        "<h3>Platzhalter</h3>"
        "<p>Die Liste im Dialog zeigt alle Platzhalter mit Bedeutung (Tooltip) und dem Wert des gewählten Suds. "
        "<tt>{{n}}</tt> ist die laufende Nummer beim Druck, <tt>{{N}}</tt> die Anzahl. Eigene Werte lassen sich im Bereich "
        "„Tags“ anlegen und erscheinen dann als eigene Platzhalter. Abschnitte wie "
        "<tt>{{#Sud.Abfuelldatum}}abgefüllt {{Sud.Abfuelldatum}}{{/Sud.Abfuelldatum}}</tt> erscheinen nur, wenn ein Wert vorhanden ist.</p>"));
    v->addWidget(text);
    QDialogButtonBox *bb = new QDialogButtonBox(QDialogButtonBox::Close, &dlg);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    v->addWidget(bb);
    dlg.resize(720, 640);
    dlg.exec();
}

void DlgEtikett::dateiBeobachten()
{
    if (!mWatcher)
        return;
    const QStringList alt = mWatcher->files();
    if (!alt.isEmpty())
        mWatcher->removePaths(alt);
    if (!mTemplateFilePath.isEmpty() && QFile::exists(mTemplateFilePath))
        mWatcher->addPath(mTemplateFilePath);
}

void DlgEtikett::editorAusDateiLaden()
{
    QFile file(mTemplateFilePath);
    if (!mTemplateFilePath.isEmpty() && file.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        ui->tbTemplate->setPlainText(QString::fromUtf8(file.readAll()));
        ui->lblFilePath->setText("<a href=\"" + file.fileName() + "\">" + file.fileName() + "</a>");
        file.close();
        mEditorStand = QFileInfo(mTemplateFilePath).lastModified();
    }
    else
    {
        ui->tbTemplate->setPlainText(QStringLiteral(""));
        mEditorStand = QDateTime();
    }
    ui->btnSaveTemplate->setVisible(false);
}

void DlgEtikett::vorlageNeuLaden(bool automatisch)
{
    // Programme wie Inkscape ersetzen die Datei beim Speichern: Beobachtung erneuern
    dateiBeobachten();
    if (mTemplateFilePath.isEmpty())
    {
        updateTemplateFilePath();
        updateSvg();
        return;
    }
    if (ui->cbEditMode->isChecked())
    {
        const QDateTime stand = QFileInfo(mTemplateFilePath).lastModified();
        if (stand != mEditorStand)
        {
            bool laden = true;
            if (ui->btnSaveTemplate->isVisible())
            {
                laden = QMessageBox::question(this, tr("Vorlage geändert"),
                                              tr("Die Datei wurde außerhalb geändert (z. B. in Inkscape gespeichert). "
                                                 "Neu laden und die ungespeicherten Änderungen im Editor verwerfen?")) == QMessageBox::Yes;
            }
            if (laden)
                editorAusDateiLaden();
            else
                mEditorStand = stand;   // nicht erneut fragen
        }
    }
    updateSvg();
    // ein halb geschriebener Stand: kurz darauf noch einmal versuchen
    if (automatisch && mLadeFehler && mWatcherTimer && mWiederholungen < 3)
    {
        ++mWiederholungen;
        mWatcherTimer->start(1000);
    }
    else
    {
        mWiederholungen = 0;
    }
    bogenAnzeigen();
}

void DlgEtikett::motiveAufbauen(QVBoxLayout *layout)
{
    mBoxMotive = new QGroupBox(tr("Weitere Motive auf dem Bogen"), ui->scrollAreaWidgetContents);
    QVBoxLayout *v = new QVBoxLayout(mBoxMotive);
    QLabel *intro = new QLabel(tr("Nach den Etiketten der Vorlage oben werden diese Motive im selben Bogenraster gedruckt, "
                                  "z. B. Rückenetikett oder Halsschleife in Etikettgröße. {{n}} zählt über alle Motive, "
                                  "{{N}} ist die Gesamtzahl."), mBoxMotive);
    intro->setWordWrap(true);
    v->addWidget(intro);
    mTblMotive = new QTableWidget(0, 3, mBoxMotive);
    mTblMotive->setHorizontalHeaderLabels({tr("Vorlage"), tr("Anzahl"), tr("Flasche")});
    mTblMotive->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    mTblMotive->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    mTblMotive->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    mTblMotive->horizontalHeaderItem(2)->setToolTip(tr("Flaschengröße für {{Etikett.Flaschengroesse}} auf diesem Motiv"));
    mTblMotive->verticalHeader()->setVisible(false);
    mTblMotive->setSelectionBehavior(QAbstractItemView::SelectRows);
    mTblMotive->setSelectionMode(QAbstractItemView::SingleSelection);
    mTblMotive->setMinimumHeight(110);
    v->addWidget(mTblMotive);
    QHBoxLayout *knoepfe = new QHBoxLayout();
    QPushButton *neu = new QPushButton(tr("Motiv hinzufügen"), mBoxMotive);
    QPushButton *weg = new QPushButton(tr("Entfernen"), mBoxMotive);
    knoepfe->addWidget(neu);
    knoepfe->addWidget(weg);
    knoepfe->addStretch();
    v->addLayout(knoepfe);
    mLblMotive = new QLabel(mBoxMotive);
    mLblMotive->setWordWrap(true);
    mLblMotive->setTextFormat(Qt::RichText);
    v->addWidget(mLblMotive);
    layout->insertWidget(1, mBoxMotive);

    connect(neu, &QPushButton::clicked, this, [this]() {
        Motiv m;
        m.pfad = mTemplateFilePath;
        QDirIterator it(gSettings->dataDir(3), QStringList() << QStringLiteral("*.svg"));
        if (m.pfad.isEmpty() && it.hasNext())
            m.pfad = it.next();
        mMotive.append(m);
        motiveSpeichern();
        motiveAnzeigen();
        mTblMotive->selectRow(mMotive.size() - 1);
    });
    connect(weg, &QPushButton::clicked, this, [this]() {
        const int row = mTblMotive->currentRow();
        if (row < 0 || row >= mMotive.size())
            return;
        mMotive.removeAt(row);
        motiveSpeichern();
        motiveAnzeigen();
    });
    motiveLaden();
}

void DlgEtikett::motiveLaden()
{
    mMotive.clear();
    if (mSud->row() >= 0)
    {
        const QJsonArray arr = QJsonDocument::fromJson(
            gSettings->valueInGroup(GruppeEtikett, QStringLiteral("Motive/%1").arg(mSud->id())).toString().toUtf8()).array();
        for (const QJsonValue &wert : arr)
        {
            const QJsonObject o = wert.toObject();
            Motiv m;
            m.pfad = o.value(QStringLiteral("pfad")).toString();
            m.anzahl = o.value(QStringLiteral("anzahl")).toInt(1);
            m.flasche = o.value(QStringLiteral("flasche")).toDouble(0.0);
            if (!m.pfad.isEmpty())
                mMotive.append(m);
        }
    }
    motiveAnzeigen();
}

void DlgEtikett::motiveSpeichern()
{
    if (mSud->row() < 0)
        return;
    const QString schluessel = QStringLiteral("Motive/%1").arg(mSud->id());
    if (mMotive.isEmpty())
    {
        gSettings->beginGroup(GruppeEtikett);
        gSettings->remove(schluessel);
        gSettings->endGroup();
        return;
    }
    QJsonArray arr;
    for (const Motiv &m : std::as_const(mMotive))
    {
        QJsonObject o{{QStringLiteral("pfad"), m.pfad}, {QStringLiteral("anzahl"), m.anzahl}};
        if (m.flasche > 0.0)
            o.insert(QStringLiteral("flasche"), m.flasche);
        arr.append(o);
    }
    gSettings->setValueInGroup(GruppeEtikett, schluessel, QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Compact)));
}

QString DlgEtikett::motivPfad(const QString &pfad) const
{
    QString p = pfad;
    if (!p.isEmpty() && QDir::isRelativePath(p))
        p = QDir::cleanPath(QDir(gSettings->databaseDir()).filePath(p));
    return !p.isEmpty() && QFileInfo(p).isFile() ? p : QString();
}

int DlgEtikett::motiveAnzahl() const
{
    if (!rasterAktiv())
        return 0;
    int summe = 0;
    for (const Motiv &m : mMotive)
        if (!motivPfad(m.pfad).isEmpty())
            summe += qMax(0, m.anzahl);
    return summe;
}

int DlgEtikett::gesamtAnzahl() const
{
    int summe = 0;
    for (const Motiv &a : druckAuftraege())
        summe += a.anzahl;
    return summe;
}

void DlgEtikett::motiveAnzeigen()
{
    if (!mTblMotive)
        return;
    QStringList dateien;
    QDirIterator it(gSettings->dataDir(3), QStringList() << QStringLiteral("*.svg"));
    while (it.hasNext())
        dateien.append(it.next());
    dateien.sort(Qt::CaseInsensitive);

    mTblMotive->setRowCount(0);
    mTblMotive->setRowCount(mMotive.size());
    QStringList fehlend;
    for (int row = 0; row < mMotive.size(); ++row)
    {
        ComboBox *cb = new ComboBox(mTblMotive);
        bool gefunden = false;
        for (const QString &datei : std::as_const(dateien))
        {
            cb->addItem(QFileInfo(datei).completeBaseName().replace(QLatin1Char('_'), QLatin1Char(' ')), datei);
            if (QFileInfo(datei) == QFileInfo(mMotive[row].pfad))
            {
                cb->setCurrentIndex(cb->count() - 1);
                gefunden = true;
            }
        }
        if (!gefunden)
        {
            cb->addItem(mMotive[row].pfad, mMotive[row].pfad);
            cb->setCurrentIndex(cb->count() - 1);
        }
        if (motivPfad(mMotive[row].pfad).isEmpty())
            fehlend.append(mMotive[row].pfad);
        mTblMotive->setCellWidget(row, 0, cb);
        SpinBox *sb = new SpinBox(mTblMotive);
        sb->setRange(0, 999);
        sb->setValue(mMotive[row].anzahl);
        mTblMotive->setCellWidget(row, 1, sb);
        // ext-s20: Flaschengroesse je Motiv
        ComboBox *cbF = new ComboBox(mTblMotive);
        cbF->addItem(tr("Standard"), 0.0);
        QList<double> groessen;
        for (const ModelSud::Flasche &f : sudFlaschen())
            if (!groessen.contains(f.groesse))
                groessen.append(f.groesse);
        if (mMotive[row].flasche > 0.0 && !groessen.contains(mMotive[row].flasche))
            groessen.append(mMotive[row].flasche);
        for (double g : std::as_const(groessen))
        {
            cbF->addItem(QStringLiteral("%1 L").arg(QLocale().toString(g, 'f', 2)), g);
            if (std::fabs(g - mMotive[row].flasche) < 1e-9)
                cbF->setCurrentIndex(cbF->count() - 1);
        }
        mTblMotive->setCellWidget(row, 2, cbF);
        connect(cbF, &QComboBox::activated, this, [this, cbF, row](int index) {
            if (row >= mMotive.size())
                return;
            mMotive[row].flasche = cbF->itemData(index).toDouble();
            motiveSpeichern();
        });
        connect(cb, &QComboBox::activated, this, [this, cb, row](int index) {
            if (row >= mMotive.size())
                return;
            mMotive[row].pfad = cb->itemData(index).toString();
            motiveSpeichern();
            bogenAnzeigen();
        });
        connect(sb, &QSpinBox::valueChanged, this, [this, row](int wert) {
            if (row >= mMotive.size())
                return;
            mMotive[row].anzahl = wert;
            motiveSpeichern();
            bogenAnzeigen();
        });
    }
    QString info;
    for (const QString &f : std::as_const(fehlend))
        info += QStringLiteral("<span style='color:#c06000;'>⚠ %1</span><br/>").arg(tr("Datei fehlt, wird nicht gedruckt: %1").arg(f).toHtmlEscaped());
    mLblMotive->setText(info);
    mLblMotive->setVisible(!info.isEmpty());
    bogenAnzeigen();
}

QString DlgEtikett::flaschenSchluessel(double groesse)
{
    return QString::number(groesse, 'g', 6);
}

QList<ModelSud::Flasche> DlgEtikett::sudFlaschen() const
{
    if (mSud->row() < 0)
        return {};
    return ModelSud::flaschenLesen(bh->modelSud()->data(mSud->row(), ModelSud::ColFlaschen).toString());
}

bool DlgEtikett::alleFlaschen() const
{
    return mAlleFlaschen && ModelSud::flaschenAnzahl(sudFlaschen()) > 0;
}

QList<DlgEtikett::Motiv> DlgEtikett::druckAuftraege() const
{
    QList<Motiv> liste;
    if (alleFlaschen())
    {
        for (const ModelSud::Flasche &f : sudFlaschen())
        {
            if (f.anzahl <= 0)
                continue;
            const QString pfad = motivPfad(mFlaschenVorlagen.value(flaschenSchluessel(f.groesse)));
            liste.append({pfad.isEmpty() ? mTemplateFilePath : pfad, f.anzahl, f.groesse});
        }
    }
    else
    {
        liste.append({mTemplateFilePath, ui->tbAnzahl->value(), 0.0});
    }
    if (rasterAktiv())
    {
        for (const Motiv &m : mMotive)
        {
            const QString pfad = motivPfad(m.pfad);
            if (!pfad.isEmpty() && m.anzahl > 0)
                liste.append({pfad, m.anzahl, m.flasche});
        }
    }
    return liste;
}

void DlgEtikett::etikettFlasche(double groesse)
{
    if (!mEtikettDatenOk)
        return;
    Etikettvorlage::Daten d = mEtikettDaten;
    if (groesse > 0.0)
        d.flascheL = groesse;
    mTemplateTags[QStringLiteral("Etikett")] = Etikettvorlage::kontext(d);
}

void DlgEtikett::flaschenAufbauen(QVBoxLayout *layout)
{
    mBoxFlaschen = new QGroupBox(tr("Etiketten für alle Flaschen des Suds"), ui->scrollAreaWidgetContents);
    mBoxFlaschen->setCheckable(true);
    mBoxFlaschen->setChecked(false);
    mBoxFlaschen->setToolTip(tr("Aus: Anzahl frei eingeben. An: je abgefüllter Flaschengröße (Reiter Abfüllen) so viele Etiketten wie Flaschen; "
                                "{{Etikett.Flaschengroesse}} gilt je Größe."));
    QVBoxLayout *v = new QVBoxLayout(mBoxFlaschen);
    mTblFlaschen = new QTableWidget(0, 3, mBoxFlaschen);
    mTblFlaschen->setHorizontalHeaderLabels({tr("Größe"), tr("Anzahl"), tr("Vorlage")});
    mTblFlaschen->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    mTblFlaschen->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    mTblFlaschen->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    mTblFlaschen->verticalHeader()->setVisible(false);
    mTblFlaschen->setEditTriggers(QAbstractItemView::NoEditTriggers);
    mTblFlaschen->setSelectionMode(QAbstractItemView::NoSelection);
    mTblFlaschen->setMaximumHeight(130);
    v->addWidget(mTblFlaschen);
    mLblFlaschen = new QLabel(mBoxFlaschen);
    mLblFlaschen->setWordWrap(true);
    v->addWidget(mLblFlaschen);
    layout->insertWidget(1, mBoxFlaschen);

    connect(mBoxFlaschen, &QGroupBox::toggled, this, [this](bool an) {
        if (mFlaschenAufbau)
            return;
        mAlleFlaschen = an;
        flaschenSpeichern();
        updateValues();
        flaschenAnzeigen();
        platzhalterAktualisieren();
    });
}

void DlgEtikett::flaschenLaden()
{
    mAlleFlaschen = false;
    mFlaschenVorlagen.clear();
    if (mSud->row() >= 0)
    {
        mAlleFlaschen = gSettings->valueInGroup(GruppeEtikett, QStringLiteral("AlleFlaschen/%1").arg(mSud->id()), false).toBool();
        const QJsonObject o = QJsonDocument::fromJson(
            gSettings->valueInGroup(GruppeEtikett, QStringLiteral("FlaschenVorlagen/%1").arg(mSud->id())).toString().toUtf8()).object();
        for (auto it = o.constBegin(); it != o.constEnd(); ++it)
            if (!it.value().toString().isEmpty())
                mFlaschenVorlagen.insert(it.key(), it.value().toString());
    }
    flaschenAnzeigen();
}

void DlgEtikett::flaschenSpeichern()
{
    if (mSud->row() < 0)
        return;
    gSettings->beginGroup(GruppeEtikett);
    const QString s1 = QStringLiteral("AlleFlaschen/%1").arg(mSud->id());
    const QString s2 = QStringLiteral("FlaschenVorlagen/%1").arg(mSud->id());
    if (mAlleFlaschen)
        gSettings->setValue(s1, true);
    else
        gSettings->remove(s1);
    if (mFlaschenVorlagen.isEmpty())
    {
        gSettings->remove(s2);
    }
    else
    {
        QJsonObject o;
        for (auto it = mFlaschenVorlagen.constBegin(); it != mFlaschenVorlagen.constEnd(); ++it)
            o.insert(it.key(), it.value());
        gSettings->setValue(s2, QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact)));
    }
    gSettings->endGroup();
}

void DlgEtikett::flaschenAnzeigen()
{
    if (!mBoxFlaschen)
        return;
    mFlaschenAufbau = true;
    const QList<ModelSud::Flasche> liste = sudFlaschen();
    mBoxFlaschen->setChecked(mAlleFlaschen);
    mBoxFlaschen->setEnabled(mSud->row() >= 0 && ui->cbAuswahl->currentIndex() != 0);

    QStringList dateien;
    QDirIterator it(gSettings->dataDir(3), QStringList() << QStringLiteral("*.svg"));
    while (it.hasNext())
        dateien.append(it.next());
    dateien.sort(Qt::CaseInsensitive);

    const QLocale loc;
    mTblFlaschen->setRowCount(0);
    mTblFlaschen->setRowCount(static_cast<int>(liste.size()));
    for (int row = 0; row < liste.size(); ++row)
    {
        const ModelSud::Flasche f = liste[row];
        auto *itemG = new QTableWidgetItem(QStringLiteral("%1 L").arg(loc.toString(f.groesse, 'f', 2)));
        auto *itemA = new QTableWidgetItem(QString::number(f.anzahl));
        itemA->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        mTblFlaschen->setItem(row, 0, itemG);
        mTblFlaschen->setItem(row, 1, itemA);
        ComboBox *cb = new ComboBox(mTblFlaschen);
        cb->addItem(tr("Vorlage des Suds"), QString());
        const QString gewaehlt = mFlaschenVorlagen.value(flaschenSchluessel(f.groesse));
        bool gefunden = gewaehlt.isEmpty();
        for (const QString &datei : std::as_const(dateien))
        {
            cb->addItem(QFileInfo(datei).completeBaseName().replace(QLatin1Char('_'), QLatin1Char(' ')), datei);
            if (!gewaehlt.isEmpty() && QFileInfo(datei) == QFileInfo(gewaehlt))
            {
                cb->setCurrentIndex(cb->count() - 1);
                gefunden = true;
            }
        }
        if (!gefunden)
        {
            cb->addItem(gewaehlt, gewaehlt);
            cb->setCurrentIndex(cb->count() - 1);
        }
        mTblFlaschen->setCellWidget(row, 2, cb);
        const QString schluessel = flaschenSchluessel(f.groesse);
        connect(cb, &QComboBox::activated, this, [this, cb, schluessel](int index) {
            const QString pfad = cb->itemData(index).toString();
            if (pfad.isEmpty())
                mFlaschenVorlagen.remove(schluessel);
            else
                mFlaschenVorlagen.insert(schluessel, pfad);
            flaschenSpeichern();
        });
    }
    mTblFlaschen->setVisible(!liste.isEmpty());
    if (liste.isEmpty())
        mLblFlaschen->setText(tr("Im Reiter Abfüllen sind für diesen Sud keine Flaschen eingetragen; es gilt die Anzahl oben."));
    else
        mLblFlaschen->setText(tr("%1 Etiketten: %2").arg(ModelSud::flaschenAnzahl(liste)).arg(ModelSud::flaschenAnzeige(liste)));
    mFlaschenAufbau = false;
}
