#include "dlgkalibrierung.h"
#include <QComboBox>
#include <QSpinBox>
#include <QCheckBox>
#include <QLabel>
#include <QTableWidget>
#include <QHeaderView>
#include <QPushButton>
#include <QDialogButtonBox>
#include <QGroupBox>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QMessageBox>
#include <cmath>
#include "brauhelfer.h"
#include "settings.h"

extern Brauhelfer* bh;
extern Settings* gSettings;

static const char* GRUPPE = "DlgKalibrierung";

Kalibrierung::Methode DlgKalibrierung::methode()
{
    return gSettings->valueInGroup(GRUPPE, "Methode", static_cast<int>(Kalibrierung::Median)).toInt() == Kalibrierung::Mittelwert
               ? Kalibrierung::Mittelwert : Kalibrierung::Median;
}

bool DlgKalibrierung::nurGemessen()
{
    return gSettings->valueInGroup(GRUPPE, "NurGemessen", false).toBool();
}

int DlgKalibrierung::anlageSpalte(Kalibrierung::Parameter parameter)
{
    switch (parameter)
    {
    case Kalibrierung::Ausbeute: return ModelAusruestung::ColSudhausausbeute;
    case Kalibrierung::Verdampfung: return ModelAusruestung::ColVerdampfungsrate;
    case Kalibrierung::Treberaufnahme: return ModelAusruestung::ColTreberaufnahme;
    case Kalibrierung::Heizleistung: return ModelAusruestung::ColHeizleistung;
    case Kalibrierung::HefeVergaerungsgrad: return ModelHefe::ColVergaerungsgradEigen;
    }
    return -1;
}

void DlgKalibrierung::uebernehmen(int anlageRow, Kalibrierung::Parameter parameter, double wert, int anzahlSude, Kalibrierung::Methode methode,
                                  const QString &bemerkung)
{
    SqlTableModel* model = parameter == Kalibrierung::HefeVergaerungsgrad ? static_cast<SqlTableModel*>(bh->modelHefe())
                                                                          : static_cast<SqlTableModel*>(bh->modelAusruestung());
    if (parameter == Kalibrierung::Heizfaktor)
    {
        // ext-s18c: keine Spalte der Anlage; der neueste Historien-Eintrag gilt
        const QString anlage = model->data(anlageRow, ModelAusruestung::ColName).toString();
        const double alt = Kalibrierung::heizfaktor(bh, anlage);
        const double neu = std::round(wert * 100.0) / 100.0;
        if (std::fabs(alt - neu) >= 0.005)
            bh->modelAusruestungHistorie()->eintragen(anlage, parameter, alt, neu, anzahlSude, methode, bemerkung);
        return;
    }
    const int col = anlageSpalte(parameter);
    const QVariant alt = model->data(anlageRow, col);
    const double faktor = std::pow(10.0, Kalibrierung::dezimalstellen(parameter));
    const double neu = std::round(wert * faktor) / faktor;
    if (alt.isValid() && !alt.isNull() && std::fabs(alt.toDouble() - neu) < 0.5 / faktor)
        return;
    if (model->setData(anlageRow, col, neu))
        bh->modelAusruestungHistorie()->eintragen(model->data(anlageRow, parameter == Kalibrierung::HefeVergaerungsgrad ? static_cast<int>(ModelHefe::ColName) : static_cast<int>(ModelAusruestung::ColName)).toString(),
                                                  parameter, alt, neu, anzahlSude, methode, bemerkung);
}

DlgKalibrierung::DlgKalibrierung(int anlageRow, Kalibrierung::Parameter parameter, QWidget *parent) :
    QDialog(parent),
    mAnlageRow(anlageRow),
    mHefe(parameter == Kalibrierung::HefeVergaerungsgrad),
    mAnlage(mHefe ? bh->modelHefe()->data(anlageRow, ModelHefe::ColName).toString()
                  : bh->modelAusruestung()->data(anlageRow, ModelAusruestung::ColName).toString())
{
    setWindowTitle(mHefe ? tr("Vergärungsgrad aus eigenen Suden – %1").arg(mAnlage) : tr("Kalibrieren – %1").arg(mAnlage));
    resize(gSettings->valueInGroup(GRUPPE, "Groesse", QSize(900, 650)).toSize());
    QVBoxLayout* layout = new QVBoxLayout(this);

    QLabel* info = new QLabel(tr("Kenngrößen der Brauanlage aus den gebrauten Suden. Verwendet werden die letzten N gültigen Sude "
                                 "(Wert vorhanden, im Plausibilitätsbereich, nicht „für Durchschnitt ignoriert“). Ausreißer "
                                 "(Abweichung vom Median größer als %1 × MAD) werden markiert und nicht mitgerechnet. Sude ohne "
                                 "Messwerte im Brauprotokoll zählen als Altbestand (ungeprüft).").arg(QLocale().toString(Kalibrierung::AusreisserK, 'f', 0)), this);
    if (mHefe)
        info->setText(tr("Scheinbarer Vergärungsgrad der abgefüllten Sude, die nur mit dieser Hefe vergoren wurden. Als gemessen zählt "
                         "ein Sud mit Schnellgärprobe (Endvergärung); ohne Schnellgärprobe gilt der Restextrakt beim Abfüllen (ggf. "
                         "nicht endvergoren). Ausreißer (Abweichung vom Median größer als %1 × MAD) werden nicht mitgerechnet. "
                         "Der übernommene Wert wird im Rezept bei der Hefeauswahl vorgeschlagen.").arg(QLocale().toString(Kalibrierung::AusreisserK, 'f', 0)));
    info->setWordWrap(true);
    layout->addWidget(info);

    QHBoxLayout* auswahl = new QHBoxLayout();
    cbParameter = new QComboBox(this);
    if (mHefe)
        cbParameter->addItem(Kalibrierung::name(parameter), static_cast<int>(parameter));
    else
        for (Kalibrierung::Parameter p : {Kalibrierung::Ausbeute, Kalibrierung::Verdampfung, Kalibrierung::Treberaufnahme, Kalibrierung::Heizleistung,
                                          Kalibrierung::Heizfaktor})
            cbParameter->addItem(Kalibrierung::name(p), static_cast<int>(p));
    cbParameter->setCurrentIndex(cbParameter->findData(static_cast<int>(parameter)));
    cbMethode = new QComboBox(this);
    cbMethode->addItem(tr("Median"), static_cast<int>(Kalibrierung::Median));
    cbMethode->addItem(tr("Mittelwert"), static_cast<int>(Kalibrierung::Mittelwert));
    cbMethode->setCurrentIndex(cbMethode->findData(static_cast<int>(methode())));
    sbAnzahl = new QSpinBox(this);
    sbAnzahl->setRange(1, 999);
    sbAnzahl->setValue(qMax(1, gSettings->valueInGroup("DlgAusruestung", "AnzahlDurchschnitt", 5).toInt()));
    sbAnzahl->setPrefix(tr("letzte "));
    sbAnzahl->setSuffix(tr(" Sude"));
    cbNurGemessen = new QCheckBox(mHefe ? tr("nur Sude mit Schnellgärprobe") : tr("nur Sude mit Messwerten"), this);
    cbNurGemessen->setChecked(nurGemessen());
    auswahl->addWidget(new QLabel(tr("Kenngröße"), this));
    auswahl->addWidget(cbParameter);
    auswahl->addSpacing(12);
    auswahl->addWidget(new QLabel(tr("Methode"), this));
    auswahl->addWidget(cbMethode);
    auswahl->addWidget(sbAnzahl);
    auswahl->addWidget(cbNurGemessen);
    auswahl->addStretch();
    layout->addLayout(auswahl);

    table = new QTableWidget(this);
    table->setColumnCount(5);
    table->setHorizontalHeaderLabels({tr("Braudatum"), tr("Sud"), tr("Wert"), mHefe ? tr("Schnellgärprobe") : tr("Messwerte"), tr("Status")});
    table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    table->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);
    table->verticalHeader()->hide();
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    layout->addWidget(table, 3);

    QHBoxLayout* ergebnis = new QHBoxLayout();
    lblErgebnis = new QLabel(this);
    lblErgebnis->setWordWrap(true);
    btnUebernehmen = new QPushButton(mHefe ? tr("Für die Hefe übernehmen") : tr("In Anlage übernehmen"), this);
    ergebnis->addWidget(lblErgebnis, 1);
    ergebnis->addWidget(btnUebernehmen);
    layout->addLayout(ergebnis);

    QGroupBox* grpHistorie = new QGroupBox(mHefe ? tr("Historie der Hefe") : tr("Historie der Anlage"), this);
    QVBoxLayout* lh = new QVBoxLayout(grpHistorie);
    tableHistorie = new QTableWidget(grpHistorie);
    tableHistorie->setColumnCount(6);
    tableHistorie->setHorizontalHeaderLabels({tr("Datum"), tr("Kenngröße"), tr("Alt"), tr("Neu"), tr("Sude"), tr("Methode")});
    tableHistorie->horizontalHeader()->setSectionResizeMode(5, QHeaderView::Stretch);
    tableHistorie->verticalHeader()->hide();
    tableHistorie->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tableHistorie->setSelectionBehavior(QAbstractItemView::SelectRows);
    tableHistorie->setSelectionMode(QAbstractItemView::SingleSelection);
    lh->addWidget(tableHistorie);
    btnWiederherstellen = new QPushButton(tr("Alten Wert des gewählten Eintrags wiederherstellen"), grpHistorie);
    QHBoxLayout* lb = new QHBoxLayout();
    lb->addStretch();
    lb->addWidget(btnWiederherstellen);
    lh->addLayout(lb);
    layout->addWidget(grpHistorie, 2);

    QDialogButtonBox* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);

    connect(cbParameter, &QComboBox::currentIndexChanged, this, &DlgKalibrierung::aktualisieren);
    connect(cbMethode, &QComboBox::currentIndexChanged, this, &DlgKalibrierung::aktualisieren);
    connect(sbAnzahl, &QSpinBox::valueChanged, this, &DlgKalibrierung::aktualisieren);
    connect(cbNurGemessen, &QCheckBox::toggled, this, &DlgKalibrierung::aktualisieren);
    connect(btnUebernehmen, &QPushButton::clicked, this, &DlgKalibrierung::on_uebernehmen);
    connect(btnWiederherstellen, &QPushButton::clicked, this, &DlgKalibrierung::on_wiederherstellen);
    connect(tableHistorie, &QTableWidget::itemSelectionChanged, this, [this](){ btnWiederherstellen->setEnabled(!tableHistorie->selectedItems().isEmpty()); });

    aktualisieren();
    aktualisierenHistorie();
}

DlgKalibrierung::~DlgKalibrierung()
{
    speichern();
}

void DlgKalibrierung::speichern()
{
    gSettings->setValueInGroup(GRUPPE, "Methode", cbMethode->currentData().toInt());
    gSettings->setValueInGroup(GRUPPE, "NurGemessen", cbNurGemessen->isChecked());
    gSettings->setValueInGroup(GRUPPE, "Groesse", size());
}

Kalibrierung::Parameter DlgKalibrierung::parameter() const
{
    return static_cast<Kalibrierung::Parameter>(cbParameter->currentData().toInt());
}

void DlgKalibrierung::aktualisieren()
{
    const Kalibrierung::Parameter p = parameter();
    const Kalibrierung::Methode m = static_cast<Kalibrierung::Methode>(cbMethode->currentData().toInt());
    mErgebnis = Kalibrierung::berechne(bh, mAnlage, p, m, sbAnzahl->value(), cbNurGemessen->isChecked());
    const int dez = Kalibrierung::dezimalstellen(p);
    const QLocale locale;
    const bool dunkel = gSettings->theme() == Qt::ColorScheme::Dark;

    table->setRowCount(mErgebnis.eintraege.size());
    for (int i = 0; i < mErgebnis.eintraege.size(); ++i)
    {
        const Kalibrierung::Eintrag &e = mErgebnis.eintraege[i];
        QString status;
        QColor farbe;
        switch (e.status)
        {
        case Kalibrierung::Verwendet:
            status = e.gemessen ? tr("verwendet") : (mHefe ? tr("verwendet (ohne Schnellgärprobe)") : tr("verwendet (Altbestand, ungeprüft)"));
            break;
        case Kalibrierung::Ausreisser:
            status = e.grund;
            farbe = dunkel ? QColor(245, 158, 11) : QColor(204, 102, 0);
            break;
        default:
            status = e.grund;
            farbe = QColor(128, 128, 128);
            break;
        }
        QString messwerte;
        if (p == Kalibrierung::Treberaufnahme)
            messwerte = e.gemessen ? (e.schuettungGemessen ? tr("gemessen") : tr("gemessen, Schüttung Soll")) : tr("fehlen");
        else if (p == Kalibrierung::Heizleistung)
            messwerte = e.gemessen ? tr("gemessen") : tr("fehlen");
        else if (p == Kalibrierung::Heizfaktor)
            messwerte = e.gemessen ? tr("Schalter protokolliert") : tr("Plan angenommen");
        else if (mHefe)
            messwerte = e.gemessen ? tr("ja") : tr("nein");
        else
            messwerte = e.gemessen ? tr("gemessen") : tr("Altbestand");
        const QStringList texte = {locale.toString(e.braudatum, QLocale::ShortFormat), e.sudname,
                                   e.wert > 0.0 ? locale.toString(e.wert, 'f', dez) : QStringLiteral("–"),
                                   messwerte, status};
        for (int c = 0; c < texte.size(); ++c)
        {
            QTableWidgetItem* item = new QTableWidgetItem(texte[c]);
            if (c == 2)
                item->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            if (farbe.isValid())
                item->setForeground(farbe);
            table->setItem(i, c, item);
        }
    }
    table->resizeColumnToContents(0);
    table->resizeColumnToContents(2);
    table->resizeColumnToContents(3);

    const QVariant aktuell = p == Kalibrierung::Heizfaktor
            ? QVariant(Kalibrierung::heizfaktor(bh, bh->modelAusruestung()->data(mAnlageRow, ModelAusruestung::ColName).toString()))
            : (mHefe ? bh->modelHefe()->data(mAnlageRow, anlageSpalte(p)) : bh->modelAusruestung()->data(mAnlageRow, anlageSpalte(p)));
    const QString einheit = Kalibrierung::einheit(p);
    QString text;
    if (mErgebnis.anzahl == 0)
    {
        text = tr("Keine verwendbaren Sude für %1.").arg(Kalibrierung::name(p));
    }
    else
    {
        text = tr("<b>%1: %2 %3</b> (%4 aus %5 Suden; Median %6, Mittelwert %7)")
                   .arg(Kalibrierung::name(p), locale.toString(mErgebnis.wert, 'f', dez), einheit,
                        m == Kalibrierung::Mittelwert ? tr("Mittelwert") : tr("Median"))
                   .arg(mErgebnis.anzahl)
                   .arg(locale.toString(mErgebnis.median, 'f', dez), locale.toString(mErgebnis.mittelwert, 'f', dez));
        if (mErgebnis.ausreisser > 0)
            text += QStringLiteral("<br>") + tr("%n Ausreißer nicht mitgerechnet.", "", mErgebnis.ausreisser);
        if (mErgebnis.altbestand > 0)
            text += QStringLiteral("<br>") + (mHefe ? tr("Davon %n ohne Schnellgärprobe.", "", mErgebnis.altbestand)
                                                    : tr("Davon %n ohne Messwerte (Altbestand, ungeprüft).", "", mErgebnis.altbestand));
    }
    text += QStringLiteral("<br>") + (mHefe ? tr("Aktueller eigener Wert der Hefe: %1 %2") : tr("Aktueller Wert der Anlage: %1 %2"))
                .arg(aktuell.isNull() ? tr("nicht gesetzt") : locale.toString(aktuell.toDouble(), 'f', dez), einheit);
    lblErgebnis->setText(text);
    btnUebernehmen->setEnabled(mErgebnis.anzahl > 0);
}

void DlgKalibrierung::aktualisierenHistorie()
{
    ModelAusruestungHistorie* model = bh->modelAusruestungHistorie();
    const QLocale locale;
    QList<int> rows;
    for (int row = 0; row < model->rowCount(); ++row)
        if (!model->data(row, ModelAusruestungHistorie::ColDeleted).toBool() && model->data(row, ModelAusruestungHistorie::ColAnlage).toString() == mAnlage
            && ModelAusruestungHistorie::istHefeParameter(model->data(row, ModelAusruestungHistorie::ColParameter).toInt()) == mHefe)
            rows.append(row);
    std::sort(rows.begin(), rows.end(), [model](int a, int b) {
        return model->data(a, ModelAusruestungHistorie::ColDatum).toDateTime() > model->data(b, ModelAusruestungHistorie::ColDatum).toDateTime();
    });
    tableHistorie->setRowCount(rows.size());
    for (int i = 0; i < rows.size(); ++i)
    {
        const int row = rows[i];
        const Kalibrierung::Parameter p = static_cast<Kalibrierung::Parameter>(model->data(row, ModelAusruestungHistorie::ColParameter).toInt());
        const int dez = Kalibrierung::dezimalstellen(p);
        const QVariant alt = model->data(row, ModelAusruestungHistorie::ColWertAlt);
        QString methode;
        switch (model->data(row, ModelAusruestungHistorie::ColMethode).toInt())
        {
        case Kalibrierung::Median: methode = tr("Median"); break;
        case Kalibrierung::Mittelwert: methode = tr("Mittelwert"); break;
        case Kalibrierung::Wiederhergestellt: methode = tr("wiederhergestellt"); break;
        default: methode = tr("manuell"); break;
        }
        const QString bemerkung = model->data(row, ModelAusruestungHistorie::ColBemerkung).toString();
        if (!bemerkung.isEmpty())
            methode += QStringLiteral(" – ") + bemerkung;
        const QStringList texte = {locale.toString(model->data(row, ModelAusruestungHistorie::ColDatum).toDateTime(), QLocale::ShortFormat),
                                   Kalibrierung::name(p) + QStringLiteral(" (") + Kalibrierung::einheit(p) + QStringLiteral(")"),
                                   alt.isNull() ? QStringLiteral("–") : locale.toString(alt.toDouble(), 'f', dez),
                                   locale.toString(model->data(row, ModelAusruestungHistorie::ColWertNeu).toDouble(), 'f', dez),
                                   QString::number(model->data(row, ModelAusruestungHistorie::ColAnzahlSude).toInt()),
                                   methode};
        for (int c = 0; c < texte.size(); ++c)
        {
            QTableWidgetItem* item = new QTableWidgetItem(texte[c]);
            item->setData(Qt::UserRole, row);
            tableHistorie->setItem(i, c, item);
        }
    }
    tableHistorie->resizeColumnsToContents();
    tableHistorie->horizontalHeader()->setSectionResizeMode(5, QHeaderView::Stretch);
    btnWiederherstellen->setEnabled(!tableHistorie->selectedItems().isEmpty());
}

void DlgKalibrierung::on_uebernehmen()
{
    if (mErgebnis.anzahl == 0)
        return;
    const Kalibrierung::Parameter p = parameter();
    uebernehmen(mAnlageRow, p, mErgebnis.wert, mErgebnis.anzahl, static_cast<Kalibrierung::Methode>(cbMethode->currentData().toInt()),
                mErgebnis.altbestand > 0 ? (mHefe ? tr("%n ohne Schnellgärprobe", "", mErgebnis.altbestand) : tr("%n Sude Altbestand", "", mErgebnis.altbestand)) : QString());
    aktualisieren();
    aktualisierenHistorie();
}

void DlgKalibrierung::on_wiederherstellen()
{
    QList<QTableWidgetItem*> sel = tableHistorie->selectedItems();
    if (sel.isEmpty())
        return;
    ModelAusruestungHistorie* model = bh->modelAusruestungHistorie();
    const int row = sel.first()->data(Qt::UserRole).toInt();
    const Kalibrierung::Parameter p = static_cast<Kalibrierung::Parameter>(model->data(row, ModelAusruestungHistorie::ColParameter).toInt());
    const QVariant alt = model->data(row, ModelAusruestungHistorie::ColWertAlt);
    if (alt.isNull())
    {
        QMessageBox::information(this, windowTitle(), tr("Für diesen Eintrag ist kein alter Wert gespeichert."));
        return;
    }
    uebernehmen(mAnlageRow, p, alt.toDouble(), 0, Kalibrierung::Wiederhergestellt,
                tr("Stand vom %1").arg(QLocale().toString(model->data(row, ModelAusruestungHistorie::ColDatum).toDateTime(), QLocale::ShortFormat)));
    cbParameter->setCurrentIndex(cbParameter->findData(static_cast<int>(p)));
    aktualisieren();
    aktualisierenHistorie();
}
