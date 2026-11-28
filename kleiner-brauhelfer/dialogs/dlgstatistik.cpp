#include "dlgstatistik.h"
#include <QTabWidget>
#include <QComboBox>
#include <QListWidget>
#include <QTableWidget>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QDialogButtonBox>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QSplitter>
#include <QFileDialog>
#include <QMessageBox>
#include <QStandardPaths>
#include <QTextStream>
#include <algorithm>
#include "charts/chartbase.h"
#include "brauhelfer.h"
#include "settings.h"
#include "kalibrierung.h"
#include "dialogs/dlgkalibrierung.h"

extern Brauhelfer* bh;
extern Settings* gSettings;

DlgStatistik* DlgStatistik::Dialog = nullptr;

static const QList<QColor> FARBEN = {QColor(32, 159, 223), QColor(232, 163, 95), QColor(102, 187, 106), QColor(239, 83, 80),
                                     QColor(171, 71, 188), QColor(141, 110, 99), QColor(38, 166, 154), QColor(255, 202, 40),
                                     QColor(120, 144, 156), QColor(236, 64, 122)};

bool DlgStatistik::csvSpeichern(QWidget* parent, const QString &vorschlag, const QList<QStringList> &zeilen)
{
    if (zeilen.size() <= 1)
    {
        QMessageBox::information(parent, tr("CSV-Export"), tr("Keine Daten zum Exportieren."));
        return false;
    }
    const QString verzeichnis = gSettings->valueInGroup("DlgStatistik", "CsvVerzeichnis",
                                                        QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)).toString();
    QString datei = QFileDialog::getSaveFileName(parent, tr("CSV exportieren"), verzeichnis + QStringLiteral("/") + vorschlag + QStringLiteral(".csv"),
                                                 tr("CSV-Datei") + QStringLiteral(" (*.csv)"));
    if (datei.isEmpty())
        return false;
    QFile file(datei);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
    {
        QMessageBox::critical(parent, tr("CSV-Export"), tr("Die Datei \"%1\" konnte nicht geschrieben werden.").arg(datei));
        return false;
    }
    gSettings->setValueInGroup("DlgStatistik", "CsvVerzeichnis", QFileInfo(datei).absolutePath());
    QTextStream out(&file);
    out.setGenerateByteOrderMark(true); // UTF-8 mit BOM, damit Excel Umlaute erkennt
    for (const QStringList &zeile : zeilen)
    {
        QStringList felder;
        for (QString f : zeile)
        {
            if (f.contains(';') || f.contains('"') || f.contains('\n'))
                f = QStringLiteral("\"") + f.replace(QStringLiteral("\""), QStringLiteral("\"\"")) + QStringLiteral("\"");
            felder.append(f);
        }
        out << felder.join(';') << "\n";
    }
    return true;
}

static QString zahl(double v, int dez)
{
    return QLocale().toString(v, 'f', dez);
}

static ChartBase* neuesDiagramm(QWidget* parent)
{
    ChartBase* chart = new ChartBase(parent);
    chart->setMinimumHeight(250);
    chart->legend->setVisible(true);
    chart->legend->setBrush(Qt::NoBrush);
    chart->legend->setBorderPen(Qt::NoPen);
    chart->setInteractions(QCP::iRangeDrag | QCP::iRangeZoom);
    return chart;
}

DlgStatistik::DlgStatistik(QWidget *parent) :
    DlgAbstract(staticMetaObject.className(), parent)
{
    setWindowTitle(tr("Statistik"));
    resize(1000, 700);
    QVBoxLayout* layout = new QVBoxLayout(this);
    tabs = new QTabWidget(this);
    layout->addWidget(tabs);

    // --- Verluste je Brauschritt
    {
        QWidget* w = new QWidget(tabs);
        QVBoxLayout* l = new QVBoxLayout(w);
        QHBoxLayout* kopf = new QHBoxLayout();
        cbSudVerluste = new QComboBox(w);
        cbSudVerluste->setMinimumWidth(300);
        kopf->addWidget(new QLabel(tr("Sud"), w));
        kopf->addWidget(cbSudVerluste);
        kopf->addStretch();
        l->addLayout(kopf);
        QSplitter* split = new QSplitter(Qt::Vertical, w);
        chartVerluste = neuesDiagramm(split);
        chartVerluste->yAxis->setLabel(tr("Menge (L, 20 °C)"));
        tableVerluste = new QTableWidget(split);
        tableVerluste->setEditTriggers(QAbstractItemView::NoEditTriggers);
        tableVerluste->verticalHeader()->hide();
        split->addWidget(chartVerluste);
        split->addWidget(tableVerluste);
        split->setStretchFactor(0, 3);
        split->setStretchFactor(1, 2);
        l->addWidget(split);
        lblVerluste = new QLabel(w);
        lblVerluste->setWordWrap(true);
        l->addWidget(lblVerluste);
        tabs->addTab(w, tr("Verluste je Brauschritt"));
        connect(cbSudVerluste, &QComboBox::currentIndexChanged, this, &DlgStatistik::updateVerluste);
    }

    // --- Gaerverlauf-Vergleich
    {
        QWidget* w = new QWidget(tabs);
        QHBoxLayout* l = new QHBoxLayout(w);
        QVBoxLayout* links = new QVBoxLayout();
        cbGroesse = new QComboBox(w);
        cbGroesse->addItem(tr("Restextrakt (°P)"), 0);
        cbGroesse->addItem(tr("Scheinbarer Vergärungsgrad (%)"), 1);
        cbGroesse->addItem(tr("Temperatur (°C)"), 2);
        listSude = new QListWidget(w);
        listSude->setToolTip(tr("Sude mit Einträgen im Hauptgärverlauf. Haken setzen, um sie im Diagramm zu vergleichen."));
        links->addWidget(new QLabel(tr("Größe"), w));
        links->addWidget(cbGroesse);
        links->addWidget(new QLabel(tr("Sude (Hauptgärverlauf)"), w));
        links->addWidget(listSude);
        l->addLayout(links, 1);
        chartGaerung = neuesDiagramm(w);
        chartGaerung->xAxis->setLabel(tr("Tage seit dem ersten Eintrag"));
        l->addWidget(chartGaerung, 3);
        tabs->addTab(w, tr("Gärverlauf-Vergleich"));
        connect(cbGroesse, &QComboBox::currentIndexChanged, this, &DlgStatistik::updateGaerverlauf);
        connect(listSude, &QListWidget::itemChanged, this, &DlgStatistik::updateGaerverlauf);
    }

    // --- Anlagenparameter ueber die Zeit
    {
        QWidget* w = new QWidget(tabs);
        QVBoxLayout* l = new QVBoxLayout(w);
        QHBoxLayout* kopf = new QHBoxLayout();
        cbAnlage = new QComboBox(w);
        cbParameter = new QComboBox(w);
        for (Kalibrierung::Parameter p : {Kalibrierung::Ausbeute, Kalibrierung::Verdampfung, Kalibrierung::Treberaufnahme, Kalibrierung::Heizleistung})
            cbParameter->addItem(Kalibrierung::name(p) + QStringLiteral(" (") + Kalibrierung::einheit(p) + QStringLiteral(")"), static_cast<int>(p));
        kopf->addWidget(new QLabel(tr("Anlage"), w));
        kopf->addWidget(cbAnlage);
        kopf->addSpacing(12);
        kopf->addWidget(new QLabel(tr("Kenngröße"), w));
        kopf->addWidget(cbParameter);
        kopf->addStretch();
        l->addLayout(kopf);
        chartAnlage = neuesDiagramm(w);
        QSharedPointer<QCPAxisTickerDateTime> ticker(new QCPAxisTickerDateTime);
        ticker->setDateTimeFormat(QLocale().dateFormat(QLocale::ShortFormat));
        chartAnlage->xAxis->setTicker(ticker);
        chartAnlage->xAxis->setLabel(tr("Braudatum"));
        l->addWidget(chartAnlage);
        lblAnlage = new QLabel(w);
        lblAnlage->setWordWrap(true);
        l->addWidget(lblAnlage);
        tabs->addTab(w, tr("Anlagenparameter über die Zeit"));
        connect(cbAnlage, &QComboBox::currentIndexChanged, this, &DlgStatistik::updateAnlage);
        connect(cbParameter, &QComboBox::currentIndexChanged, this, &DlgStatistik::updateAnlage);
    }

    QHBoxLayout* unten = new QHBoxLayout();
    QPushButton* btnCsv = new QPushButton(tr("CSV exportieren…"), this);
    btnCsv->setToolTip(tr("Die Daten des aktuellen Reiters als CSV-Datei speichern (Semikolon getrennt, für Excel/LibreOffice)"));
    connect(btnCsv, &QPushButton::clicked, this, &DlgStatistik::csvExport);
    QDialogButtonBox* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    unten->addWidget(btnCsv);
    unten->addStretch();
    unten->addWidget(buttons);
    layout->addLayout(unten);

    connect(bh, &Brauhelfer::modified, this, &DlgStatistik::updateListen, Qt::QueuedConnection);
    connect(bh, &Brauhelfer::discarded, this, &DlgStatistik::updateListen, Qt::QueuedConnection);
    updateListen();
}

DlgStatistik::~DlgStatistik()
{
}

void DlgStatistik::saveSettings()
{
    gSettings->beginGroup(staticMetaObject.className());
    gSettings->setValue("Tab", tabs->currentIndex());
    gSettings->setValue("Groesse", cbGroesse->currentIndex());
    gSettings->setValue("Parameter", cbParameter->currentIndex());
    gSettings->endGroup();
}

void DlgStatistik::loadSettings()
{
    gSettings->beginGroup(staticMetaObject.className());
    tabs->setCurrentIndex(gSettings->value("Tab", 0).toInt());
    cbGroesse->setCurrentIndex(gSettings->value("Groesse", 0).toInt());
    cbParameter->setCurrentIndex(gSettings->value("Parameter", 0).toInt());
    gSettings->endGroup();
}

void DlgStatistik::select(const QVariant &sudId)
{
    int idx = cbSudVerluste->findData(sudId);
    if (idx >= 0)
        cbSudVerluste->setCurrentIndex(idx);
    for (int i = 0; i < listSude->count(); ++i)
        if (listSude->item(i)->data(Qt::UserRole) == sudId)
            listSude->item(i)->setCheckState(Qt::Checked);
    const QString anlage = bh->modelSud()->getValueFromSameRow(ModelSud::ColID, sudId, ModelSud::ColAnlage).toString();
    idx = cbAnlage->findText(anlage);
    if (idx >= 0)
        cbAnlage->setCurrentIndex(idx);
}

void DlgStatistik::updateListen()
{
    mUpdating = true;
    ModelSud* ms = bh->modelSud();
    // gebraute Sude, neueste zuerst
    QList<int> rows;
    for (int row = 0; row < ms->rowCount(); ++row)
        if (!ms->data(row, ModelSud::ColDeleted).toBool()
            && static_cast<Brauhelfer::SudStatus>(ms->data(row, ModelSud::ColStatus).toInt()) != Brauhelfer::SudStatus::Rezept)
            rows.append(row);
    std::sort(rows.begin(), rows.end(), [ms](int a, int b) {
        return ms->data(a, ModelSud::ColBraudatum).toDateTime() > ms->data(b, ModelSud::ColBraudatum).toDateTime();
    });
    auto text = [ms](int row) {
        return QLocale().toString(ms->data(row, ModelSud::ColBraudatum).toDate(), QLocale::ShortFormat) + QStringLiteral("  ") +
               ms->data(row, ModelSud::ColSudname).toString();
    };

    const QVariant sudAlt = cbSudVerluste->currentData();
    cbSudVerluste->clear();
    for (int row : rows)
        cbSudVerluste->addItem(text(row), ms->data(row, ModelSud::ColID));
    int idx = cbSudVerluste->findData(sudAlt);
    cbSudVerluste->setCurrentIndex(idx >= 0 ? idx : 0);

    QSet<int> markiert;
    for (int i = 0; i < listSude->count(); ++i)
        if (listSude->item(i)->checkState() == Qt::Checked)
            markiert.insert(listSude->item(i)->data(Qt::UserRole).toInt());
    listSude->clear();
    ModelHauptgaerverlauf* hg = bh->modelHauptgaerverlauf();
    QSet<int> mitVerlauf;
    for (int r = 0; r < hg->rowCount(); ++r)
        if (!hg->data(r, ModelHauptgaerverlauf::ColDeleted).toBool())
            mitVerlauf.insert(hg->data(r, ModelHauptgaerverlauf::ColSudID).toInt());
    for (int row : rows)
    {
        const QVariant id = ms->data(row, ModelSud::ColID);
        if (!mitVerlauf.contains(id.toInt()))
            continue;
        QListWidgetItem* item = new QListWidgetItem(text(row), listSude);
        item->setData(Qt::UserRole, id);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(markiert.contains(id.toInt()) ? Qt::Checked : Qt::Unchecked);
    }

    const QString anlageAlt = cbAnlage->currentText();
    cbAnlage->clear();
    for (int r = 0; r < bh->modelAusruestung()->rowCount(); ++r)
        if (!bh->modelAusruestung()->data(r, ModelAusruestung::ColDeleted).toBool())
            cbAnlage->addItem(bh->modelAusruestung()->data(r, ModelAusruestung::ColName).toString());
    idx = cbAnlage->findText(anlageAlt);
    cbAnlage->setCurrentIndex(idx >= 0 ? idx : 0);
    mUpdating = false;

    updateVerluste();
    updateGaerverlauf();
    updateAnlage();
}

void DlgStatistik::updateVerluste()
{
    if (mUpdating)
        return;
    chartVerluste->clearPlottables();
    tableVerluste->clear();
    tableVerluste->setRowCount(0);
    mCsvVerluste.clear();
    const QVariant sudId = cbSudVerluste->currentData();
    ModelSud* ms = bh->modelSud();
    const int row = ms->getRowWithValue(ModelSud::ColID, sudId);
    if (row < 0)
    {
        lblVerluste->setText(tr("Kein gebrauter Sud vorhanden."));
        chartVerluste->replot();
        return;
    }
    ModelMesswerte* mw = bh->modelMesswerte();
    auto d = [&](int col) { return ms->data(row, col).toDouble(); };
    auto mess = [&](int schritt) { return mw->wert(sudId, schritt, ModelMesswerte::GroesseVolumen); };

    struct Station { QString name; double soll; double ist; bool gemessen; bool hatIst; };
    QList<Station> st;
    {
        const QVariant hgM = mess(ModelMesswerte::SchrittHauptguss), ngM = mess(ModelMesswerte::SchrittNachguss);
        const bool gem = hgM.isValid() && ngM.isValid();
        st.append({tr("Brauwasser\n(Haupt- + Nachguss)"), d(ModelSud::Colerg_WHauptguss) + d(ModelSud::Colerg_WNachguss),
                   gem ? hgM.toDouble() + ngM.toDouble() : 0.0, gem, gem});
    }
    auto station = [&](const QString &name, int colSoll, int colIst, int schritt) {
        const double ist = d(colIst);
        st.append({name, d(colSoll), ist, mess(schritt).isValid(), ist > 0.0});
    };
    station(tr("Pfannevoll\n(Kochbeginn)"), ModelSud::ColMengeSollKochbeginn, ModelSud::ColWuerzemengeKochbeginn, ModelMesswerte::SchrittKochbeginn);
    station(tr("Kochende\n(vor Hopfenseihen)"), ModelSud::ColMengeSollKochende, ModelSud::ColWuerzemengeVorHopfenseihen, ModelMesswerte::SchrittVorHopfenseihen);
    station(tr("Ausschlagwürze\n(nach Hopfenseihen)"), ModelSud::ColMengeSollKochende, ModelSud::ColWuerzemengeKochende, ModelMesswerte::SchrittKochende);
    station(tr("Anstellen"), ModelSud::ColMengeSollAnstellen, ModelSud::ColWuerzemengeAnstellen, ModelMesswerte::SchrittAnstellen);
    station(tr("Abfüllen\n(Jungbier)"), ModelSud::ColMenge, ModelSud::ColJungbiermengeAbfuellen, ModelMesswerte::SchrittAbfuellen);

    QVector<double> x, ySoll, xIst, yIst;
    QSharedPointer<QCPAxisTickerText> ticker(new QCPAxisTickerText);
    double maxY = 0.0;
    for (int i = 0; i < st.size(); ++i)
    {
        ticker->addTick(i + 1, st[i].name);
        x.append(i + 1 - 0.2);
        ySoll.append(st[i].soll);
        if (st[i].hatIst)
        {
            xIst.append(i + 1 + 0.2);
            yIst.append(st[i].ist);
        }
        maxY = qMax(maxY, qMax(st[i].soll, st[i].ist));
    }
    QCPBars* bSoll = new QCPBars(chartVerluste->xAxis, chartVerluste->yAxis);
    bSoll->setName(tr("Soll (Rezept)"));
    bSoll->setPen(Qt::NoPen);
    bSoll->setBrush(QColor(137, 193, 221));
    bSoll->setWidth(0.38);
    bSoll->setData(x, ySoll, true);
    QCPBars* bIst = new QCPBars(chartVerluste->xAxis, chartVerluste->yAxis);
    bIst->setName(tr("Ist"));
    bIst->setPen(Qt::NoPen);
    bIst->setBrush(QColor(32, 159, 223));
    bIst->setWidth(0.38);
    bIst->setData(xIst, yIst, true);
    chartVerluste->xAxis->setTicker(ticker);
    chartVerluste->xAxis->setRange(0.4, st.size() + 0.6);
    chartVerluste->yAxis->setRange(0, maxY * 1.1 + 1.0);
    chartVerluste->replot();

    // Verluste zwischen den Stationen
    const QStringList kopf = {tr("Verlust"), tr("Soll (L)"), tr("Ist (L)"), tr("Abweichung (L)"), tr("Ist in % Brauwasser"), tr("Ist-Werte")};
    const QStringList namen = {tr("Treber (Wasser im Malz)"), tr("Verdampfung"), tr("Hopfen und Trub (Seihen)"),
                               tr("Kühlen, Umfüllen, Whirlpooltrub"), tr("Gärung (Hefe, Geläger, Proben)")};
    tableVerluste->setColumnCount(kopf.size());
    tableVerluste->setHorizontalHeaderLabels(kopf);
    tableVerluste->setRowCount(namen.size() + 1);
    mCsvVerluste.append({tr("Station"), tr("Soll (L)"), tr("Ist (L)"), tr("Ist gemessen")});
    for (const Station &s : st)
        mCsvVerluste.append({QString(s.name).replace('\n', ' '), zahl(s.soll, 2), s.hatIst ? zahl(s.ist, 2) : QString(),
                             s.gemessen ? tr("ja") : (s.hatIst ? tr("Braudaten") : QString())});
    mCsvVerluste.append(QStringList());
    mCsvVerluste.append(kopf);
    double summeSoll = 0.0, summeIst = 0.0;
    bool summeIstOk = true;
    auto setze = [this](int r, int c, const QString &t, bool rechts) {
        QTableWidgetItem* it = new QTableWidgetItem(t);
        if (rechts)
            it->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        tableVerluste->setItem(r, c, it);
    };
    const double wasserIst = st[0].hatIst ? st[0].ist : 0.0;
    for (int i = 0; i < namen.size(); ++i)
    {
        const Station &a = st[i], &b = st[i + 1];
        const double vs = a.soll - b.soll;
        const bool hatIst = a.hatIst && b.hatIst;
        const double vi = a.ist - b.ist;
        summeSoll += vs;
        if (hatIst) summeIst += vi; else summeIstOk = false;
        const QString herkunft = !hatIst ? tr("fehlen") : (a.gemessen && b.gemessen ? tr("gemessen") : tr("teils Braudaten"));
        QStringList z = {namen[i], zahl(vs, 1), hatIst ? zahl(vi, 1) : QStringLiteral("–"),
                         hatIst ? zahl(vi - vs, 1) : QString(), hatIst && wasserIst > 0.0 ? zahl(vi / wasserIst * 100.0, 1) : QString(), herkunft};
        for (int c = 0; c < z.size(); ++c)
            setze(i, c, z[c], c > 0 && c < 5);
        mCsvVerluste.append(z);
    }
    QStringList summe = {tr("Summe"), zahl(summeSoll, 1), summeIstOk ? zahl(summeIst, 1) : QStringLiteral("–"),
                         summeIstOk ? zahl(summeIst - summeSoll, 1) : QString(),
                         summeIstOk && wasserIst > 0.0 ? zahl(summeIst / wasserIst * 100.0, 1) : QString(), QString()};
    for (int c = 0; c < summe.size(); ++c)
    {
        setze(namen.size(), c, summe[c], c > 0 && c < 5);
        QFont f = tableVerluste->item(namen.size(), c)->font();
        f.setBold(true);
        tableVerluste->item(namen.size(), c)->setFont(f);
    }
    mCsvVerluste.append(summe);
    tableVerluste->resizeColumnsToContents();
    tableVerluste->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    lblVerluste->setText(tr("Mengen bei 20 °C. Ist = Messwerte aus dem Brauprotokoll, sonst die Braudaten; das Brauwasser nur mit gemessenem "
                            "Haupt- und Nachguss. Die Treberverluste enthalten auch die Korrektur Nachguss der Anlage."));
}

void DlgStatistik::updateGaerverlauf()
{
    if (mUpdating)
        return;
    chartGaerung->clearGraphs();
    mCsvGaerung.clear();
    const int groesse = cbGroesse->currentData().toInt();
    const int col = groesse == 0 ? ModelHauptgaerverlauf::ColRestextrakt : (groesse == 1 ? ModelHauptgaerverlauf::ColsEVG : ModelHauptgaerverlauf::ColTemp);
    chartGaerung->yAxis->setLabel(cbGroesse->currentText());
    mCsvGaerung.append({tr("Sud"), tr("Zeitpunkt"), tr("Tage"), cbGroesse->currentText()});
    ModelHauptgaerverlauf* hg = bh->modelHauptgaerverlauf();
    int farbe = 0;
    for (int i = 0; i < listSude->count(); ++i)
    {
        QListWidgetItem* item = listSude->item(i);
        if (item->checkState() != Qt::Checked)
            continue;
        const QVariant id = item->data(Qt::UserRole);
        QList<int> rows;
        for (int r = 0; r < hg->rowCount(); ++r)
            if (!hg->data(r, ModelHauptgaerverlauf::ColDeleted).toBool() && hg->data(r, ModelHauptgaerverlauf::ColSudID) == id)
                rows.append(r);
        std::sort(rows.begin(), rows.end(), [hg](int a, int b) {
            return hg->data(a, ModelHauptgaerverlauf::ColZeitstempel).toDateTime() < hg->data(b, ModelHauptgaerverlauf::ColZeitstempel).toDateTime();
        });
        if (rows.isEmpty())
            continue;
        const QDateTime start = hg->data(rows.first(), ModelHauptgaerverlauf::ColZeitstempel).toDateTime();
        QVector<double> x, y;
        for (int r : rows)
        {
            const QDateTime t = hg->data(r, ModelHauptgaerverlauf::ColZeitstempel).toDateTime();
            const double tage = start.secsTo(t) / 86400.0;
            const double wert = hg->data(r, col).toDouble();
            x.append(tage);
            y.append(wert);
            mCsvGaerung.append({item->text(), QLocale().toString(t, QLocale::ShortFormat), zahl(tage, 2), zahl(wert, 2)});
        }
        QCPGraph* g = chartGaerung->addGraph();
        const QColor c = FARBEN[farbe++ % FARBEN.size()];
        g->setName(item->text());
        g->setPen(QPen(c, 2));
        g->setScatterStyle(QCPScatterStyle(QCPScatterStyle::ssCircle, c, Qt::white, 6));
        g->setData(x, y, true);
    }
    chartGaerung->rescaleAxes();
    if (chartGaerung->graphCount() > 0)
    {
        QCPRange r = chartGaerung->yAxis->range();
        chartGaerung->yAxis->setRange(groesse == 2 ? r.lower - 1.0 : 0.0, r.upper * 1.05 + 0.5);
        chartGaerung->xAxis->setRange(0.0, chartGaerung->xAxis->range().upper + 0.5);
    }
    chartGaerung->replot();
}

void DlgStatistik::updateAnlage()
{
    if (mUpdating)
        return;
    chartAnlage->clearGraphs();
    mCsvAnlage.clear();
    const QString anlage = cbAnlage->currentText();
    const Kalibrierung::Parameter p = static_cast<Kalibrierung::Parameter>(cbParameter->currentData().toInt());
    const int dez = Kalibrierung::dezimalstellen(p);
    chartAnlage->yAxis->setLabel(cbParameter->currentText());
    if (anlage.isEmpty())
    {
        chartAnlage->replot();
        return;
    }
    // gleiche Regeln wie Kalibrieren, alle Sude (N gross)
    Kalibrierung::Ergebnis e = Kalibrierung::berechne(bh, anlage, p, Kalibrierung::Median, 100000, false);
    QVector<double> xV, yV, xA, yA;
    mCsvAnlage.append({tr("Braudatum"), tr("Sud"), cbParameter->currentText(), tr("Status")});
    for (const Kalibrierung::Eintrag &x : e.eintraege)
    {
        if (x.wert <= 0.0)
            continue;
        const double t = QCPAxisTickerDateTime::dateTimeToKey(x.braudatum.startOfDay());
        if (x.status == Kalibrierung::Verwendet)
        {
            xV.append(t);
            yV.append(x.wert);
        }
        else
        {
            xA.append(t);
            yA.append(x.wert);
        }
        mCsvAnlage.append({QLocale().toString(x.braudatum, QLocale::ShortFormat), x.sudname, zahl(x.wert, dez),
                           x.status == Kalibrierung::Verwendet ? tr("verwendet") : x.grund});
    }
    QCPGraph* gV = chartAnlage->addGraph();
    gV->setName(tr("Sude (gültig)"));
    gV->setLineStyle(QCPGraph::lsNone);
    gV->setScatterStyle(QCPScatterStyle(QCPScatterStyle::ssDisc, QColor(32, 159, 223), 8));
    gV->setData(xV, yV);
    QCPGraph* gA = chartAnlage->addGraph();
    gA->setName(tr("Sude (Ausreißer, ungültig, ignoriert)"));
    gA->setLineStyle(QCPGraph::lsNone);
    gA->setScatterStyle(QCPScatterStyle(QCPScatterStyle::ssCircle, QColor(150, 150, 150), 8));
    gA->setData(xA, yA);

    // Anlagenwert als Stufenlinie aus der Historie bis heute
    ModelAusruestungHistorie* hist = bh->modelAusruestungHistorie();
    QList<int> rows;
    for (int r = 0; r < hist->rowCount(); ++r)
        if (!hist->data(r, ModelAusruestungHistorie::ColDeleted).toBool() && hist->data(r, ModelAusruestungHistorie::ColAnlage).toString() == anlage
            && hist->data(r, ModelAusruestungHistorie::ColParameter).toInt() == p)
            rows.append(r);
    std::sort(rows.begin(), rows.end(), [hist](int a, int b) {
        return hist->data(a, ModelAusruestungHistorie::ColDatum).toDateTime() < hist->data(b, ModelAusruestungHistorie::ColDatum).toDateTime();
    });
    QVector<double> xS, yS;
    if (!rows.isEmpty())
    {
        const QVariant alt = hist->data(rows.first(), ModelAusruestungHistorie::ColWertAlt);
        if (!alt.isNull() && !xV.isEmpty())
        {
            double erster = qMin(xV.isEmpty() ? 1e300 : *std::min_element(xV.begin(), xV.end()), xA.isEmpty() ? 1e300 : *std::min_element(xA.begin(), xA.end()));
            xS.append(erster);
            yS.append(alt.toDouble());
        }
        mCsvAnlage.append(QStringList());
        mCsvAnlage.append({tr("Übernahme am"), tr("Wert alt"), tr("Wert neu"), tr("Sude")});
        for (int r : rows)
        {
            const QDateTime t = hist->data(r, ModelAusruestungHistorie::ColDatum).toDateTime();
            xS.append(QCPAxisTickerDateTime::dateTimeToKey(t));
            yS.append(hist->data(r, ModelAusruestungHistorie::ColWertNeu).toDouble());
            mCsvAnlage.append({QLocale().toString(t, QLocale::ShortFormat),
                               hist->data(r, ModelAusruestungHistorie::ColWertAlt).isNull() ? QString() : zahl(hist->data(r, ModelAusruestungHistorie::ColWertAlt).toDouble(), dez),
                               zahl(hist->data(r, ModelAusruestungHistorie::ColWertNeu).toDouble(), dez),
                               QString::number(hist->data(r, ModelAusruestungHistorie::ColAnzahlSude).toInt())});
        }
    }
    const int arow = bh->modelAusruestung()->getRowWithValue(ModelAusruestung::ColName, anlage);
    const QVariant aktuell = arow >= 0 ? bh->modelAusruestung()->data(arow, DlgKalibrierung::anlageSpalte(p)) : QVariant();
    if (!aktuell.isNull() && aktuell.toDouble() > 0.0)
    {
        if (xS.isEmpty())
        {
            double erster = 1e300;
            for (double v : xV) erster = qMin(erster, v);
            for (double v : xA) erster = qMin(erster, v);
            if (erster < 1e300)
            {
                xS.append(erster);
                yS.append(aktuell.toDouble());
            }
        }
        xS.append(QCPAxisTickerDateTime::dateTimeToKey(QDateTime::currentDateTime()));
        yS.append(aktuell.toDouble());
    }
    QCPGraph* gS = chartAnlage->addGraph();
    gS->setName(tr("Wert der Anlage (Historie)"));
    gS->setLineStyle(QCPGraph::lsStepLeft);
    gS->setPen(QPen(QColor(232, 163, 95), 2));
    gS->setData(xS, yS, true);

    chartAnlage->rescaleAxes();
    QCPRange xr = chartAnlage->xAxis->range();
    const double rand = qMax(86400.0 * 7, xr.size() * 0.05);
    chartAnlage->xAxis->setRange(xr.lower - rand, xr.upper + rand);
    QCPRange yr = chartAnlage->yAxis->range();
    const double yrand = qMax(yr.size() * 0.1, 0.5 * std::pow(10.0, -dez + 1));
    chartAnlage->yAxis->setRange(yr.lower - yrand, yr.upper + yrand);
    chartAnlage->replot();

    QString text;
    if (e.anzahl > 0)
        text = tr("Alle gültigen Sude: Median %1, Mittelwert %2 %3 (%4 Sude, %5 Ausreißer).")
                   .arg(zahl(e.median, dez), zahl(e.mittelwert, dez), Kalibrierung::einheit(p)).arg(e.anzahl).arg(e.ausreisser);
    else
        text = tr("Keine gültigen Sude für diese Kenngröße.");
    text += QStringLiteral(" ") + tr("Die Linie zeigt den Wert der Anlage laut Historie der Kalibrierung bis heute.");
    lblAnlage->setText(text);
}

void DlgStatistik::csvExport()
{
    switch (tabs->currentIndex())
    {
    case 0:
        csvSpeichern(this, tr("Verluste") + QStringLiteral(" ") + cbSudVerluste->currentText().section(QStringLiteral("  "), 1), mCsvVerluste);
        break;
    case 1:
        csvSpeichern(this, tr("Gaerverlauf"), mCsvGaerung);
        break;
    case 2:
        csvSpeichern(this, tr("Anlage") + QStringLiteral(" ") + cbAnlage->currentText(), mCsvAnlage);
        break;
    }
}
