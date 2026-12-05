#ifndef DLG_AUSRUESTUNG_H
#define DLG_AUSRUESTUNG_H

#include "dlgabstract.h"
#include <QItemSelection>
#include "settings.h"

namespace Ui {
class DlgAusruestung;
}

class DlgAusruestung : public DlgAbstract
{
    Q_OBJECT

public:
    static DlgAusruestung *Dialog;

public:
    explicit DlgAusruestung(QWidget *parent = nullptr);
    virtual ~DlgAusruestung() Q_DECL_OVERRIDE;
    void saveSettings() Q_DECL_OVERRIDE;
    void loadSettings() Q_DECL_OVERRIDE;
    static void restoreView();
    void select(const QString &name);

private slots:
    void modulesChanged(Settings::Modules modules);
    void anlage_selectionChanged();
    void on_btnNeueAnlage_clicked();
    void on_btnAnlageLoeschen_clicked();
    void on_btnNeuesGeraet_clicked();
    void on_btnGeraetLoeschen_clicked();
    void updateValues();
    void updateDurchschnitt();
    void on_tbName_editingFinished();
    void on_cbTyp_activated(int index);
    void on_btnAusbeuteMittel_clicked();
    void on_btnVerdampfungsrate_clicked();
    void on_btnVerdampfungMittel_clicked();
    void on_tbAusbeute_editingFinished();
    void on_sliderAusbeuteSude_valueChanged(int value);
    void on_tbVerdampfung_editingFinished();
    void on_tbKorrekturNachguss_editingFinished();
    void on_tbTreberaufnahme_editingFinished();
    void on_tbWhirlpoolFaktor_editingFinished();
    void on_btnWhirlpoolKalibrieren_clicked();
    void on_tbKorrekturFarbe_editingFinished();
    void on_tbKorrekturSollmenge_editingFinished();
    void on_tbKosten_editingFinished();
    void on_tbMaischebottichHoehe_editingFinished();
    void on_tbMaischebottichDurchmesser_editingFinished();
    void on_tbMaischebottichMaxFuellhoehe_editingFinished();
    void on_tbSudpfanneHoehe_editingFinished();
    void on_tbSudpfanneDurchmesser_editingFinished();
    void on_tbSudpfanneMaxFuellhoehe_editingFinished();

private:
    void keyPressEvent(QKeyEvent* event) Q_DECL_OVERRIDE;
    bool eventFilter(QObject *obj, QEvent *event) Q_DECL_OVERRIDE;
    void geraetBearbeiten(int proxyRow);
    QVariant data(int col) const;
    int sourceRow() const;
    bool setData(int col, const QVariant &value);

private:
    Ui::DlgAusruestung *ui;
    int mRow;
    int mAnzahlAusbeute = 0;
    class QDoubleSpinBox* mTbHeizleistung = nullptr;
    class QComboBox* mCbVerfahren = nullptr;
    class QComboBox* mCbKuehlart = nullptr;
    class QDoubleSpinBox* mTbFuellgradGaerung = nullptr;
    class QDoubleSpinBox* mTbFuellgradUmfuellen = nullptr;
    class QPlainTextEdit* mTbKurzbeschreibung = nullptr;
    int mAnzahlVerdampfung = 0;
};

#endif // DLG_AUSRUESTUNG_H
