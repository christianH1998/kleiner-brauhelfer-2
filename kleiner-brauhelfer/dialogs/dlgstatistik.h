#ifndef DLGSTATISTIK_H
#define DLGSTATISTIK_H

#include "dlgabstract.h"
#include <QVariant>

class QTabWidget;
class QComboBox;
class QListWidget;
class QTableWidget;
class QLabel;
class ChartBase;

// Statistik (ext-s15): Verluste je Brauschritt, Gaerverlauf-Vergleich mehrerer Sude,
// Anlagenparameter ueber die Zeit (mit Kalibrier-Historie), CSV-Export der angezeigten Daten.
class DlgStatistik : public DlgAbstract
{
    Q_OBJECT

public:
    static DlgStatistik *Dialog;

public:
    explicit DlgStatistik(QWidget *parent = nullptr);
    ~DlgStatistik();
    void select(const QVariant &sudId);

    // CSV mit Semikolon und Dezimalzeichen der Sprache (Excel); erste Zeile = Kopf
    static bool csvSpeichern(QWidget* parent, const QString &vorschlag, const QList<QStringList> &zeilen);

private slots:
    void updateVerluste();
    void updateGaerverlauf();
    void updateAnlage();
    void updateListen();
    void csvExport();

private:
    void saveSettings() Q_DECL_OVERRIDE;
    void loadSettings() Q_DECL_OVERRIDE;

private:
    QTabWidget* tabs;
    // Verluste
    QComboBox* cbSudVerluste;
    ChartBase* chartVerluste;
    QTableWidget* tableVerluste;
    QLabel* lblVerluste;
    // Gaerverlauf
    QListWidget* listSude;
    QComboBox* cbGroesse;
    ChartBase* chartGaerung;
    // Anlage
    QComboBox* cbAnlage;
    QComboBox* cbParameter;
    ChartBase* chartAnlage;
    QLabel* lblAnlage;
    // Daten fuer CSV
    QList<QStringList> mCsvVerluste;
    QList<QStringList> mCsvGaerung;
    QList<QStringList> mCsvAnlage;
    bool mUpdating = false;
};

#endif // DLGSTATISTIK_H
