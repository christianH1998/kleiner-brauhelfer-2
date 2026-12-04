#ifndef DLGHOPFENABWIEGEN_H
#define DLGHOPFENABWIEGEN_H

#include <QDialog>
#include <QList>
#include "brauablauf.h"

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QVBoxLayout;
class QLabel;
class Brauhelfer;

// Braumodus (ext-s16): Hopfen abwiegen mit Stueckelung (Resthopfen mit anderem Alpha).
// Rechnung im Core (Brauablauf::stueckeln); Eingaben bleiben im Braumodus erhalten, solange er offen ist.
class DlgHopfenAbwiegen : public QDialog
{
    Q_OBJECT

public:
    DlgHopfenAbwiegen(Brauhelfer *bh, int sudRow, const QList<Brauablauf::Hopfenposten> &stand, bool ausgleich, QWidget *parent = nullptr);
    QList<Brauablauf::Hopfenposten> stand() const { return mPosten; }
    bool ausgleich() const;
    // Kurztext der Stueckelung fuer das Protokoll (leer = wie Rezept)
    QString zusammenfassung() const;

private:
    struct Zeile
    {
        QWidget *widget;
        QLabel *nummer;
        QDoubleSpinBox *menge;
        QDoubleSpinBox *alpha;
        QDoubleSpinBox *oel;
    };
    struct Gruppe
    {
        QComboBox *art;
        QVBoxLayout *chargen;
        QWidget *parent;
        QList<Zeile> zeilen;
        QDoubleSpinBox *alphaRest;
        QDoubleSpinBox *oelRest;
        QWidget *oelRezept;          // Zeile "Gesamtoel der Rezept-Charge"
        QDoubleSpinBox *oelRezeptWert;
        QLabel *ergebnis;
    };
    void chargeHinzufuegen(int i, double menge, double alpha);
    void chargeEntfernen(int i, QWidget *zeile);
    void rechnen();
    void sichtbarkeit(int i);

private:
    QList<Brauablauf::Hopfenposten> mPosten;
    QList<Gruppe> mGruppen;
    QCheckBox *mAusgleich;
    QLabel *mSumme;
    bool mAufbau;
};

#endif // DLGHOPFENABWIEGEN_H
