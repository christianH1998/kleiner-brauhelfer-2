#ifndef DLGKALIBRIERUNG_H
#define DLGKALIBRIERUNG_H

#include <QDialog>
#include "kalibrierung.h"

class QComboBox;
class QSpinBox;
class QCheckBox;
class QLabel;
class QTableWidget;
class QPushButton;

// Kalibrierung einer Brauanlage aus gebrauten Suden (ext-s14): Vorschau je Sud mit Status,
// Median oder Mittelwert, Ausreisser, Uebernahme per Knopf und Historie (AusruestungHistorie).
class DlgKalibrierung : public QDialog
{
    Q_OBJECT

public:
    // row = Zeile in ModelAusruestung, bei HefeVergaerungsgrad Zeile in ModelHefe
    explicit DlgKalibrierung(int row, Kalibrierung::Parameter parameter, QWidget *parent = nullptr);
    ~DlgKalibrierung();

    // Einstellungen, die auch DlgAusruestung fuer die Schnellanzeige nutzt
    static Kalibrierung::Methode methode();
    static bool nurGemessen();
    static int anlageSpalte(Kalibrierung::Parameter parameter);
    // Wert in die Anlage schreiben und in der Historie vermerken
    static void uebernehmen(int anlageRow, Kalibrierung::Parameter parameter, double wert, int anzahlSude, Kalibrierung::Methode methode,
                            const QString &bemerkung = QString());

private slots:
    void aktualisieren();
    void aktualisierenHistorie();
    void on_uebernehmen();
    void on_wiederherstellen();

private:
    Kalibrierung::Parameter parameter() const;
    void speichern();

private:
    int mAnlageRow;
    bool mHefe;
    QString mAnlage;
    QComboBox* cbParameter;
    QComboBox* cbMethode;
    QSpinBox* sbAnzahl;
    QCheckBox* cbNurGemessen;
    QTableWidget* table;
    QLabel* lblErgebnis;
    QPushButton* btnUebernehmen;
    QTableWidget* tableHistorie;
    QPushButton* btnWiederherstellen;
    Kalibrierung::Ergebnis mErgebnis;
};

#endif // DLGKALIBRIERUNG_H
