#ifndef TABABFUELLEN_H
#define TABABFUELLEN_H

#include <QWidget>
#include "settings.h"
#include "modelsud.h"

class SudObject;
class QTableWidget;
class QLabel;
class QPushButton;

namespace Ui {
class TabAbfuellen;
}

class TabAbfuellen : public QWidget
{
    Q_OBJECT

public:
    explicit TabAbfuellen(QWidget *parent = nullptr);
    virtual ~TabAbfuellen() Q_DECL_OVERRIDE;
    void setup(SudObject *sud);
    void saveSettings();
    static QString co2RichtwerteHtml();
    static QString co2RichtwerteKurz();
    void restoreView();
    void modulesChanged(Settings::Modules modules);
    void checkEnabled();

private slots:
    void sudLoaded();
    void updateValues();
    void sudDataChanged(const QModelIndex& index);

    void on_tbAbfuelldatum_dateChanged(const QDate &date);
    void on_tbAbfuelldatumZeit_timeChanged(const QTime &time);
    void on_btnAbfuelldatumHeute_clicked();
    void on_btnAbfuelldatumClear_clicked();
    void on_tbReifung_dateChanged(const QDate &date);
    void on_btnReifungHeute_clicked();
    void on_btnReifungClear_clicked();
    void on_cbSchnellgaerprobeAktiv_clicked(bool checked);
    void on_btnSWSchnellgaerprobe_clicked();
    void on_btnSWJungbier_clicked();
    void on_cbAbfuellart_activated(int index);
    void on_btnZuckerProLiterVorschlag_clicked();
    void on_cbSpundenZucker_clicked(bool checked);
    void on_btnFertigesBier_clicked();
    void on_tbZuckerFaktor_valueChanged(double);
    void on_tbFlaschengroesse_valueChanged(double);
    void on_btnSudAbgefuellt_clicked();
    void on_btnSudAbgefuelltReset_clicked();
    void on_btnSudVerbraucht_clicked();
    void on_btnSudVerbrauchtReset_clicked();

private:
    void showEvent(QShowEvent *event) Q_DECL_OVERRIDE;
    void changeEvent(QEvent *event) Q_DECL_OVERRIDE;

private:
    void setAbfuellart(int art);
    double zuckerProLiterVorschlag() const;
    // ext-s20: abgefuellte Flaschen je Groesse (Spalte Sud.Flaschen)
    void flaschenAufbauen();
    void flaschenAnzeigen();
    void flaschenSpeichern();
    void flaschenSchreiben(const QList<ModelSud::Flasche> &liste);
    QList<ModelSud::Flasche> flaschenAusTabelle() const;

private:
    Ui::TabAbfuellen *ui;
    SudObject *mSud;
    QByteArray mDefaultSplitterState;
    QByteArray mDefaultSplitterChartsState;
    QTableWidget *mTblFlaschen = nullptr;
    QLabel *mLblFlaschenRest = nullptr;
    QLabel *mLblEndvergaerung = nullptr; // ext-s21
    QPushButton *mBtnFlascheNeu = nullptr;
    QPushButton *mBtnFlascheWeg = nullptr;
    QPushButton *mBtnFlaschenVorschlag = nullptr;
    bool mFlaschenAufbau = false;
    double mZuckerProLiterFlasche = 0.0; // g je L fuer die Spalte Zucker je Flasche
    double mSpeiseProLiterFlasche = 0.0; // mL je L fuer die Spalte Speise je Flasche
};

#endif // TABABFUELLEN_H
