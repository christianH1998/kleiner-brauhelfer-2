#ifndef DLGBRAUVORBEREITUNG_H
#define DLGBRAUVORBEREITUNG_H

#include <QDialog>
#include "brauablauf.h"
#include "brauvorbereitung.h"

class SudObject;
class QComboBox;
class QLabel;
class QListWidget;
class QListWidgetItem;
class QPushButton;
class QSpinBox;
class QTableWidget;
class QTabWidget;

// Startseite des Braumodus (ext-s18b): Uebersicht (Anlage, Rezeptkennzahlen, Zeitplan),
// Geraete je Brauschritt mit Behaelterzahl und Warnungen, Checkliste "vor Schritt 1".
// Haken der Checkliste gehen sofort ins Brauprotokoll (Undo); die Geraete-Zuordnung wird mit
// "Brautag beginnen" in SudGeraete gespeichert.
class DlgBrauvorbereitung : public QDialog
{
    Q_OBJECT

public:
    DlgBrauvorbereitung(SudObject *sud, const QList<Brauablauf::Schritt> &schritte, const Brauablauf::Einstellungen &e,
                        bool gesperrt, bool anlageWaehlbar, QWidget *parent = nullptr);
    bool anlageGeaendert() const { return mAnlageGeaendert; }

public slots:
    void accept() Q_DECL_OVERRIDE;

private:
    void aufbauen();
    void uebersichtAufbauen();
    void tabelleAufbauen();
    void checklisteAufbauen();
    void auswertungAktualisieren();
    void dmsAktualisieren();
    void deckelGeaendert();
    void anlageGewaehlt(int index);
    void punktGeaendert(QListWidgetItem *item);
    QWidget *seiteUebersicht();
    QWidget *seiteGeraete();
    QWidget *seiteCheckliste();

private:
    SudObject *mSud;
    QList<Brauablauf::Schritt> mSchritte;
    Brauablauf::Einstellungen mEinstellungen;
    bool mGesperrt;
    bool mAnlageWaehlbar;
    bool mAnlageGeaendert;
    bool mAufbau;
    int mAnlageRow;
    QList<Brauvorbereitung::Zuordnung> mZuordnung;
    QList<Brauvorbereitung::Punkt> mPunkte;

    QTabWidget *mTabs;
    QComboBox *mCbAnlage;
    QLabel *mLblAnlage;
    QLabel *mLblRezept;
    QLabel *mLblZeitplan;
    QLabel *mLblBedarf;
    QLabel *mLblBedarfGeraete;
    QTableWidget *mTabelle;
    QListWidget *mListe;
    QLabel *mLblWarnungen;
    QPushButton *mBtnStueckliste;
    // ext-s18c: DMS-Schaetzung, Behaelter nach dem Ausschlagen zu/offen bis °C (nur ohne Kuehler)
    QLabel *mLblDms;
    QWidget *mDeckelZeile;
    QComboBox *mCbDeckel;
    QSpinBox *mSbDeckel;
};

#endif // DLGBRAUVORBEREITUNG_H
