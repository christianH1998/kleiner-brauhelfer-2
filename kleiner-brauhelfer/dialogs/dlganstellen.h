#ifndef DLGANSTELLEN_H
#define DLGANSTELLEN_H

#include <QDialog>
#include <QDateTime>

class SudObject;
class QDateTimeEdit;
class QLabel;
class DoubleSpinBox;

// ext-s21: "Jetzt anstellen" – Hefe an einem spaeteren Tag als dem Brautag zugeben.
// Erfasst Zeitpunkt, Wuerzemenge und Stammwuerze; das Schreiben uebernimmt anstellen().
class DlgAnstellen : public QDialog
{
    Q_OBJECT

public:
    explicit DlgAnstellen(SudObject *sud, QWidget *parent = nullptr);
    QDateTime zeitpunkt() const;
    double menge() const;
    double stammwuerze() const;

    // Schreibt die Anstellung: Messwerte Anstellen (Volumen, Extrakt, Beginn) und die Anstell-Hefen
    // als zugegeben (ein Undo-Schritt), danach die ersten Gaerverlauf-Eintraege (Zeitstempel =
    // Anstellzeitpunkt, Restextrakt = Stammwuerze) und auf Wunsch den Lagerabzug der Hefe.
    static void anstellen(QWidget *parent, SudObject *sud, const QDateTime &zeitpunkt, double menge, double sw);

public slots:
    void accept() Q_DECL_OVERRIDE;

private:
    void aktualisieren();

private:
    SudObject *mSud;
    QDateTimeEdit *mZeitpunkt;
    DoubleSpinBox *mMenge;
    DoubleSpinBox *mSw;
    QLabel *mLblVerduennung;
};

#endif // DLGANSTELLEN_H
