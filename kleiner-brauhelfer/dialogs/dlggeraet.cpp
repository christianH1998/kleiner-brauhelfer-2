#include "dlggeraet.h"
#include "plausibel.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QSpinBox>
#include <QVBoxLayout>
#include "modelgeraete.h"

DlgGeraet::DlgGeraet(ModelGeraete *model, int row, QWidget *parent) :
    QDialog(parent),
    mModel(model),
    mRow(row)
{
    setWindowTitle(tr("Gerät bearbeiten"));
    QVBoxLayout *layout = new QVBoxLayout(this);

    QFormLayout *form = new QFormLayout();
    mBezeichnung = new QLineEdit(this);
    form->addRow(tr("Bezeichnung"), mBezeichnung);
    mArt = new QComboBox(this);
    for (int art = 0; art <= static_cast<int>(ModelGeraete::Art::Beutel); ++art)
        mArt->addItem(ModelGeraete::artText(art), art);
    form->addRow(tr("Art"), mArt);
    mAnzahl = new QSpinBox(this);
    mAnzahl->setRange(1, 99);
    mAnzahl->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    mAnzahl->setToolTip(tr("Wie viele gleiche Geräte vorhanden sind, z. B. 4 Gärbottiche oder 2 Tauchsieder."));
    form->addRow(tr("Anzahl vorhanden"), mAnzahl);
    mBeschreibung = new QLineEdit(this);
    mBeschreibung->setPlaceholderText(tr("z. B. mit Hahn und Skala, Deckel mit Gärröhrchen"));
    form->addRow(tr("Beschreibung"), mBeschreibung);
    layout->addLayout(form);

    // Behaelter
    mGrpBehaelter = new QGroupBox(tr("Behälter"), this);
    QFormLayout *formB = new QFormLayout(mGrpBehaelter);
    mVolumen = zahlFeld(2000.0, 1, QStringLiteral(" L"), tr("unbekannt"));
    mVolumen->setToolTip(tr("Nennvolumen. Das nutzbare Volumen ergibt sich aus den Füllgraden der Brauanlage "
                            "(Gärung wegen Kräusen weniger, Umfüllen mehr)."));
    formB->addRow(tr("Volumen"), mVolumen);
    mDurchmesserOben = zahlFeld(500.0, 1, QStringLiteral(" cm"), tr("unbekannt"));
    mDurchmesserOben->setToolTip(tr("Innendurchmesser oben (ohne Griffe/Rand)"));
    formB->addRow(tr("Durchmesser oben"), mDurchmesserOben);
    mDurchmesserUnten = zahlFeld(500.0, 1, QStringLiteral(" cm"), tr("wie oben (Zylinder)"));
    mDurchmesserUnten->setToolTip(tr("Innendurchmesser am Boden; leer bei geradem (zylindrischem) Behälter"));
    formB->addRow(tr("Durchmesser unten"), mDurchmesserUnten);
    mHoehe = zahlFeld(500.0, 1, QStringLiteral(" cm"), tr("unbekannt"));
    mHoehe->setToolTip(tr("Innenhöhe"));
    formB->addRow(tr("Höhe"), mHoehe);
    mLblVolumenMasse = new QLabel(this);
    formB->addRow(QString(), mLblVolumenMasse);
    mMaterial = new QComboBox(this);
    mMaterial->addItem(tr("unbekannt"), QVariant());
    for (int m = 0; m <= static_cast<int>(ModelGeraete::Material::Glas); ++m)
        mMaterial->addItem(ModelGeraete::materialText(m), m);
    mMaterial->setToolTip(tr("Das Material bestimmt die Abkühlung (Wärmestrahlung) und die Hitzefestigkeit. "
                             "Kunststoff: Recycling-Zeichen am Boden, „05 PP“ oder „02 HDPE“."));
    formB->addRow(tr("Material"), mMaterial);
    mMaxTemperatur = zahlFeld(300.0, 0, QStringLiteral(" °C"), tr("unkritisch"));
    mMaxTemperatur->setToolTip(tr("Höchste zulässige Temperatur der Würze beim Befüllen (Herstellerangabe). "
                                  "Vorschlag aus dem Material: HDPE 80 °C, PP 100 °C."));
    formB->addRow(tr("Hitzefest bis"), mMaxTemperatur);
    layout->addWidget(mGrpBehaelter);

    // Heizquelle
    mGrpHeizung = new QGroupBox(tr("Heizquelle"), this);
    QFormLayout *formH = new QFormLayout(mGrpHeizung);
    mLeistung = zahlFeld(100.0, 2, QStringLiteral(" kW"), tr("unbekannt"));
    mLeistung->setToolTip(tr("Nennleistung je Gerät, z. B. Gasbrenner 7 kW, Tauchsieder 1,5 kW"));
    formH->addRow(tr("Leistung je Gerät"), mLeistung);
    mWirkungsgrad = zahlFeld(100.0, 0, QStringLiteral(" %"), tr("Standard"));
    mWirkungsgrad->setToolTip(tr("Anteil der Leistung, der in der Würze ankommt. Richtwerte: Gasbrenner 40 % "
                                 "(stark windabhängig), Kochplatte/Induktion 75 %, Tauchsieder 95 %. "
                                 "Wird später aus den Aufheizzeiten im Brauprotokoll kalibriert."));
    formH->addRow(tr("Wirkungsgrad"), mWirkungsgrad);
    layout->addWidget(mGrpHeizung);

    // Einsatz
    QGroupBox *grpEinsatz = new QGroupBox(tr("Standard-Einsatz (Vorschlag im Braumodus, dort änderbar)"), this);
    QGridLayout *grid = new QGridLayout(grpEinsatz);
    for (int i = 0; i < ModelGeraete::AnzahlEinsatz; ++i)
    {
        QCheckBox *cb = new QCheckBox(ModelGeraete::einsatzText(1 << i), this);
        grid->addWidget(cb, i / 3, i % 3);
        mEinsatz.append(cb);
    }
    layout->addWidget(grpEinsatz);

    // Reinigung
    QFormLayout *formR = new QFormLayout();
    QWidget *wdgReinigung = new QWidget(this);
    QHBoxLayout *hb = new QHBoxLayout(wdgReinigung);
    hb->setContentsMargins(0, 0, 0, 0);
    mReinigung = zahlFeld(240.0, 0, QStringLiteral(" min"), tr("keine Aufgabe"));
    mReinigung->setToolTip(tr("Zeit für die Reinigung nach dem Einsatz; der Braumodus plant sie in Wartezeiten ein."));
    mDesinfizieren = new QCheckBox(tr("vor dem Einsatz desinfizieren"), this);
    hb->addWidget(mReinigung);
    hb->addWidget(mDesinfizieren);
    formR->addRow(tr("Reinigung"), wdgReinigung);
    layout->addLayout(formR);

    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &DlgGeraet::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &DlgGeraet::reject);
    layout->addWidget(buttons);

    // Werte laden
    mBezeichnung->setText(mModel->data(mRow, ModelGeraete::ColBezeichnung).toString());
    mArtVorher = mModel->data(mRow, ModelGeraete::ColArt).toInt();
    mArt->setCurrentIndex(qMax(0, mArt->findData(mArtVorher)));
    mAnzahl->setValue(qMax(1, mModel->data(mRow, ModelGeraete::ColAnzahl).toInt()));
    mBeschreibung->setText(mModel->data(mRow, ModelGeraete::ColBeschreibung).toString());
    mVolumen->setValue(mModel->data(mRow, ModelGeraete::ColVolumen).toDouble());
    mDurchmesserOben->setValue(mModel->data(mRow, ModelGeraete::ColDurchmesserOben).toDouble());
    mDurchmesserUnten->setValue(mModel->data(mRow, ModelGeraete::ColDurchmesserUnten).toDouble());
    mHoehe->setValue(mModel->data(mRow, ModelGeraete::ColHoehe).toDouble());
    const QVariant material = mModel->data(mRow, ModelGeraete::ColMaterial);
    mMaterial->setCurrentIndex(material.isNull() ? 0 : qMax(0, mMaterial->findData(material.toInt())));
    mMaxTemperatur->setValue(mModel->data(mRow, ModelGeraete::ColMaxTemperatur).toDouble());
    mLeistung->setValue(mModel->data(mRow, ModelGeraete::ColLeistung).toDouble());
    mWirkungsgrad->setValue(mModel->data(mRow, ModelGeraete::ColWirkungsgrad).toDouble());
    const int einsatz = mModel->data(mRow, ModelGeraete::ColEinsatz).toInt();
    for (int i = 0; i < mEinsatz.size(); ++i)
        mEinsatz[i]->setChecked(einsatz & (1 << i));
    mReinigung->setValue(mModel->data(mRow, ModelGeraete::ColReinigung).toDouble());
    mDesinfizieren->setChecked(mModel->data(mRow, ModelGeraete::ColDesinfizieren).toBool());

    connect(mArt, &QComboBox::currentIndexChanged, this, &DlgGeraet::artGeaendert);
    connect(mMaterial, &QComboBox::currentIndexChanged, this, &DlgGeraet::materialGeaendert);
    connect(mDurchmesserOben, &QDoubleSpinBox::valueChanged, this, &DlgGeraet::updateVolumen);
    connect(mDurchmesserUnten, &QDoubleSpinBox::valueChanged, this, &DlgGeraet::updateVolumen);
    connect(mHoehe, &QDoubleSpinBox::valueChanged, this, &DlgGeraet::updateVolumen);

    const int art = mArt->currentData().toInt();
    mGrpBehaelter->setVisible(ModelGeraete::istBehaelter(art));
    mGrpHeizung->setVisible(ModelGeraete::istHeizquelle(art));
    updateVolumen();
    mBezeichnung->setFocus();
    mBezeichnung->selectAll();
}

QDoubleSpinBox *DlgGeraet::zahlFeld(double max, int dezimalen, const QString &einheit, const QString &leer)
{
    QDoubleSpinBox *feld = new QDoubleSpinBox(this);
    feld->setRange(0.0, max);
    feld->setDecimals(dezimalen);
    feld->setSuffix(einheit);
    feld->setSpecialValueText(leer);
    feld->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    feld->setMinimumWidth(120);
    return feld;
}

QVariant DlgGeraet::wert(const QDoubleSpinBox *feld)
{
    return feld->value() > 0.0 ? QVariant(feld->value()) : QVariant();
}

void DlgGeraet::artGeaendert()
{
    const int art = mArt->currentData().toInt();
    mGrpBehaelter->setVisible(ModelGeraete::istBehaelter(art));
    mGrpHeizung->setVisible(ModelGeraete::istHeizquelle(art));
    // Vorschlaege: Einsatz nur, wenn er noch dem Standard der bisherigen Art entspricht
    int einsatz = 0;
    for (int i = 0; i < mEinsatz.size(); ++i)
        if (mEinsatz[i]->isChecked())
            einsatz |= (1 << i);
    if (einsatz == 0 || einsatz == ModelGeraete::einsatzStandard(mArtVorher))
    {
        const int neu = ModelGeraete::einsatzStandard(art);
        for (int i = 0; i < mEinsatz.size(); ++i)
            mEinsatz[i]->setChecked(neu & (1 << i));
    }
    const QVariant eta = ModelGeraete::wirkungsgradStandard(mArtVorher);
    if (mWirkungsgrad->value() <= 0.0 || (eta.isValid() && qAbs(mWirkungsgrad->value() - eta.toDouble()) < 0.01))
        mWirkungsgrad->setValue(ModelGeraete::wirkungsgradStandard(art).toDouble());
    mArtVorher = art;
    adjustSize();
}

void DlgGeraet::materialGeaendert()
{
    const QVariant material = mMaterial->currentData();
    const QVariant t = material.isValid() ? ModelGeraete::maxTemperaturStandard(material.toInt()) : QVariant();
    mMaxTemperatur->setValue(t.toDouble());
}

void DlgGeraet::updateVolumen()
{
    const double v = ModelGeraete::volumenAusMassen(mDurchmesserOben->value(), mDurchmesserUnten->value(), mHoehe->value());
    mLblVolumenMasse->setText(v > 0.0 ? tr("Volumen aus den Maßen ≈ %1 L").arg(QLocale().toString(v, 'f', 1)) : QString());
}

void DlgGeraet::accept()
{
    const int art = mArt->currentData().toInt();
    // Plausibilitaet (ext-s18b)
    {
        QStringList z;
        auto pruefe = [&z](const QDoubleSpinBox *feld, const Plausibilitaet::Bereich &b, const QString &name) {
            const QVariant v = wert(feld);
            if (v.isValid())
                z << Plausibilitaet::pruefe(b, v.toDouble(), name);
        };
        if (ModelGeraete::istBehaelter(art))
        {
            pruefe(mVolumen, Plausibilitaet::geraetVolumen(), tr("Volumen"));
            pruefe(mDurchmesserOben, Plausibilitaet::geraetDurchmesser(), tr("Durchmesser oben"));
            pruefe(mDurchmesserUnten, Plausibilitaet::geraetDurchmesser(), tr("Durchmesser unten"));
            pruefe(mHoehe, Plausibilitaet::geraetHoehe(), tr("Höhe"));
        }
        if (ModelGeraete::istHeizquelle(art))
        {
            pruefe(mLeistung, Plausibilitaet::heizLeistung(), tr("Leistung je Gerät"));
            pruefe(mWirkungsgrad, Plausibilitaet::wirkungsgrad(), tr("Wirkungsgrad"));
        }
        z.removeAll(QString());
        if (!Plausibel::bestaetigen(this, z))
            return;
    }
    mModel->setData(mRow, ModelGeraete::ColBezeichnung, mBezeichnung->text().trimmed().isEmpty() ? tr("Gerät") : mBezeichnung->text().trimmed());
    mModel->setData(mRow, ModelGeraete::ColArt, art);
    mModel->setData(mRow, ModelGeraete::ColAnzahl, mAnzahl->value());
    mModel->setData(mRow, ModelGeraete::ColBeschreibung, mBeschreibung->text().trimmed());
    const bool behaelter = ModelGeraete::istBehaelter(art);
    mModel->setData(mRow, ModelGeraete::ColVolumen, behaelter ? wert(mVolumen) : QVariant());
    mModel->setData(mRow, ModelGeraete::ColDurchmesserOben, behaelter ? wert(mDurchmesserOben) : QVariant());
    mModel->setData(mRow, ModelGeraete::ColDurchmesserUnten, behaelter ? wert(mDurchmesserUnten) : QVariant());
    mModel->setData(mRow, ModelGeraete::ColHoehe, behaelter ? wert(mHoehe) : QVariant());
    mModel->setData(mRow, ModelGeraete::ColMaterial, behaelter ? mMaterial->currentData() : QVariant());
    mModel->setData(mRow, ModelGeraete::ColMaxTemperatur, behaelter ? wert(mMaxTemperatur) : QVariant());
    const bool heizung = ModelGeraete::istHeizquelle(art);
    mModel->setData(mRow, ModelGeraete::ColLeistung, heizung ? wert(mLeistung) : QVariant());
    mModel->setData(mRow, ModelGeraete::ColWirkungsgrad, heizung ? wert(mWirkungsgrad) : QVariant());
    int einsatz = 0;
    for (int i = 0; i < mEinsatz.size(); ++i)
        if (mEinsatz[i]->isChecked())
            einsatz |= (1 << i);
    mModel->setData(mRow, ModelGeraete::ColEinsatz, einsatz);
    mModel->setData(mRow, ModelGeraete::ColReinigung, mReinigung->value());
    mModel->setData(mRow, ModelGeraete::ColDesinfizieren, mDesinfizieren->isChecked() ? 1 : 0);
    QDialog::accept();
}
