#ifndef DLGGERAET_H
#define DLGGERAET_H

#include <QDialog>
#include <QList>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QGroupBox;
class QLabel;
class QLineEdit;
class QSpinBox;
class ModelGeraete;

// Eingabe aller Angaben eines Geraets der Brauanlage (ext-s18a). Je nach Art werden nur die
// passenden Felder gezeigt (Behaelter: Masse/Material, Heizquelle: Leistung/Wirkungsgrad).
// Uebernahme erst mit OK; wie der Dialog Ausruestung ohne Undo.
class DlgGeraet : public QDialog
{
    Q_OBJECT

public:
    DlgGeraet(ModelGeraete *model, int row, QWidget *parent = nullptr);

    void accept() Q_DECL_OVERRIDE;

private:
    void artGeaendert();
    void materialGeaendert();
    void updateVolumen();
    QDoubleSpinBox *zahlFeld(double max, int dezimalen, const QString &einheit, const QString &leer);
    static QVariant wert(const QDoubleSpinBox *feld);

private:
    ModelGeraete *mModel;
    int mRow;
    QLineEdit *mBezeichnung;
    QComboBox *mArt;
    QSpinBox *mAnzahl;
    QLineEdit *mBeschreibung;
    QGroupBox *mGrpBehaelter;
    QDoubleSpinBox *mVolumen;
    QDoubleSpinBox *mDurchmesserOben;
    QDoubleSpinBox *mDurchmesserUnten;
    QDoubleSpinBox *mHoehe;
    QLabel *mLblVolumenMasse;
    QComboBox *mMaterial;
    QDoubleSpinBox *mMaxTemperatur;
    QGroupBox *mGrpHeizung;
    QDoubleSpinBox *mLeistung;
    QDoubleSpinBox *mWirkungsgrad;
    QList<QCheckBox*> mEinsatz;
    QDoubleSpinBox *mReinigung;
    QCheckBox *mDesinfizieren;
    int mArtVorher;
};

#endif // DLGGERAET_H
