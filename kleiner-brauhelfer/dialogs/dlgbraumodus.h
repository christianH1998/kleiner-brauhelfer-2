#ifndef DLGBRAUMODUS_H
#define DLGBRAUMODUS_H

#include "dlgabstract.h"
#include <QDateTime>
#include <QSet>
#include <QTimer>
#include "brauablauf.h"
#include "brauvorbereitung.h"

class SudObject;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QToolButton;
class QFrame;
class QWidget;
class QVBoxLayout;
class QGridLayout;
class QTreeWidget;
class QTreeWidgetItem;
class QButtonGroup;
class QHBoxLayout;

// Interaktiver Braumodus (ext-s16a): fuehrt Schritt fuer Schritt durch den Brautag.
// Hauptansicht = aktueller Schritt mit Sollwerten, Timer und Hauptknopf; Schrittliste/Verlauf als
// aufklappbare Menueseite. Timer starten mit der Quittung des vorigen Schritts. Alle Eintraege
// gehen ueber SetMesswertCommand/AddMesswertCommand ins Brauprotokoll (Undo), Zeiten haengen an
// Zeitstempeln (Fortsetzen nach Neustart ueber Brauablauf::fortsetzen). Nur bei Status Rezept.
class DlgBraumodus : public DlgAbstract
{
    Q_OBJECT

public:
    static DlgBraumodus *Dialog;

    explicit DlgBraumodus(QWidget *parent = nullptr);
    virtual ~DlgBraumodus() Q_DECL_OVERRIDE;
    static void restoreView();
    void setSud(SudObject *sud, bool erzwingen = false);

protected:
    void keyPressEvent(QKeyEvent *event) Q_DECL_OVERRIDE;
    void resizeEvent(QResizeEvent *event) Q_DECL_OVERRIDE;
    void saveSettings() Q_DECL_OVERRIDE;
    void loadSettings() Q_DECL_OVERRIDE;

private slots:
    void aktualisierenSpaeter();
    void aktualisieren();
    void tick();
    void hauptknopf();
    void zurueck();
    void ueberspringen();
    void menuUmschalten();
    void einstellungenBearbeiten();
    void messkarteOk();
    void messkarteSpaeter();
    void menuGeklickt(QTreeWidgetItem *item, int spalte);
    void stummSchalten();
    void verlaengern();
    void vollbildUmschalten();
    void manuelleMessung();
    void neuBeginnen();
    // Startseite (ext-s18b): Uebersicht, Geraete je Brauschritt, Checkliste
    void vorbereitungZeigen();
    // ext-s20: Schritt 1 "Brauanlage und Einstellungen"
    void anlageLeisteAktualisieren();
    void anlageGewaehlt(int index);
    // ext-s21: Hefe am Brautag wechseln bzw. erst spaeter zugeben
    void hefeLeisteAktualisieren();
    void andereHefe();
    void hefeSpaeter();
    void ablaufNeuAufbauen(const QString &schrittId);
    void anlageBearbeiten();
    // Heizquellen-Schalter (ext-s18c)
    void heizUmschalten();

private:
    struct Karte
    {
        bool aktiv = false;
        Brauablauf::Trigger art = Brauablauf::Trigger::Keiner;
        QString text;
        QDateTime faellig;
    };

    void aufbauenUi();
    void starten();
    void aktivieren(int index, const QDateTime &beginn);
    void eingabenAufbauen();
    void nebenaufgabenAufbauen();
    void menuAufbauen();
    // Liste rechts: alle eingetragenen Werte dieses Brautags, neueste oben
    void historieAufbauen();
    void anzeigeAktualisieren();
    void naechsteKontrolleSetzen();
    void karteZeigen(Brauablauf::Trigger art, const QString &text);
    bool quittieren();
    void speichern();
    bool gesperrt() const;
    QDateTime jetzt() const;
    Brauablauf::Einstellungen einstellungen() const;
    bool autoSpeichern() const;
    QVariant eingabeWert(int i, bool *ok) const;
    // Zeile des bei der Quittung eingetragenen Zwischenwerts einer Eingabe (gleiche Bemerkung) oder -1
    int zwischenwertEingabeZeile(const Brauablauf::Eingabe &ein) const;
    void hilfeGeklickt(int i);
    QString uhrzeit(const QDateTime &dt) const;
    QString dauerText(qint64 sekunden, bool vorzeichen = false) const;
    int sudRow() const;
    QVariant sudId() const;
    bool nebenaufgabeErledigt(int k) const;
    bool quittiert(int code) const;
    double sollAktuell() const;
    void ereignisseAktualisieren(const QDateTime &now, bool &faellig);
    void standbySperren(bool an);
    // Weckton (laut, im Programm erzeugt): dauerhaft bis zur Quittung bzw. einmal kurz;
    // messung = eigener Gong fuer "Messung faellig"
    void weckerDauer(bool an);
    void weckerKurz(bool messung = false);
    bool weckerAktiv() const;
    void nebenKopfAktualisieren();
    void abwiegen(int k);
    bool protokollLoeschen();
    QString minutenText(qint64 s, bool in) const;
    QString stueckelungText(int code) const;
    void showEvent(QShowEvent *event) Q_DECL_OVERRIDE;
    void closeEvent(QCloseEvent *event) Q_DECL_OVERRIDE;

private:
    SudObject *mSud;
    QVariant mSudIdGestartet;
    QList<Brauablauf::Schritt> mSchritte;
    QVector<QDateTime> mPlan;
    QList<Brauablauf::Nebenaufgabe> mNeben;
    int mAktuell;
    QDateTime mBeginn;
    QSet<int> mUebersprungen;
    QTimer mTimer;
    QTimer mTimerAnzeige;
    // Alarm
    bool mAlarmQuittiert;
    bool mStumm;
    QDateTime mLetzterTon;
    bool mBlinken;
    bool mWeckerLaeuft = false;
    bool mSollErreichtGemeldet;
    // Getriggerte Messungen
    Karte mKarte;
    QDateTime mNaechsteKontrolle;
    bool mPrognoseErledigt;
    QDateTime mPrognose;
    QString mKarteHinweis;
    // Zeitraffer (nur Debug)
    double mZeitraffer;
    QDateTime mEchtStart;
    QDateTime mVirtStart;
    QDateTime mGespeichert;
    QString mLetzteNebenSignatur;
    QString mSollSignatur;
    QString mHistorieSignatur;
    int mTicks;
    // Erinnerungen (ext-s16b)
    QList<Brauablauf::Ereignis> mEreignisse;
    QString mEreignisSignatur;
    QList<QPair<int, QLabel*>> mEreignisLabels;
    QSet<int> mVorgewarnt;
    QSet<int> mFaellig;
    bool mStandby;
    double mNebenSumme;
    QList<Brauablauf::Hopfenposten> mHopfenStand;
    QVariant mHopfenSudId;
    bool mHopfenAusgleich;

    // Widgets
    QWidget *mInhalt;
    QToolButton *mBtnMenu;
    QLabel *mLblSud;
    QLabel *mLblBrautag;
    QToolButton *mBtnEinstellungen;
    QWidget *mAnlageLeiste = nullptr;
    QWidget *mHefeLeiste = nullptr;
    QPushButton *mBtnAndereHefe = nullptr;
    QPushButton *mBtnHefeSpaeter = nullptr;
    QComboBox *mCbAnlage = nullptr;
    bool mAnlageAufbau = false;
    // Heizquellen-Schalter (ext-s18c): ein Knopf je Stueck einer eingeplanten Heizquelle
    QWidget *mHeizLeiste = nullptr;
    QHBoxLayout *mHeizLayout = nullptr;
    QLabel *mLblHeiz = nullptr;
    QList<QToolButton*> mHeizButtons;
    QList<int> mHeizIndex;                       // Index in mGeraete je Knopf
    QList<Brauvorbereitung::Zuordnung> mGeraete;
    int mAnlageRow = -1;
    QString mHeizHinweis;
    void heizleisteAufbauen();
    QList<int> heizStand() const;
    void heizAnzeigen();
    void heizNeuSchaetzen();
    void heizVorschlagAnwenden();
    QFrame *mRahmen;
    QLabel *mLblPhase;
    QLabel *mLblTitel;
    QFrame *mSollFrame;
    QGridLayout *mSollLayout;
    QLabel *mLblTimer;
    QLabel *mLblTimerInfo;
    QToolButton *mBtnStumm;
    QPushButton *mBtnMessen;
    QLabel *mLblAnweisung;
    QLabel *mLblHinweis;
    QWidget *mEingabenWidget;
    QGridLayout *mEingabenLayout;
    QList<QLineEdit*> mEingabeFelder;
    QFrame *mKarteFrame;
    QLabel *mLblKarte;
    QLineEdit *mEdKarte;
    QLabel *mLblKarteHinweis;
    QWidget *mNebenWidget;
    QVBoxLayout *mNebenLayout;
    QLabel *mLblNebenKopf;
    QLabel *mLblDanach;
    QLabel *mLblNaechstesKopf;
    QWidget *mNaechstesWidget;
    QVBoxLayout *mNaechstesLayout;
    QPushButton *mBtnVerlaengern;
    QToolButton *mBtnVollbild;
    QLabel *mLblGesperrt;
    QPushButton *mBtnZurueck;
    QPushButton *mBtnUeberspringen;
    QPushButton *mBtnHaupt;
    QLabel *mLblStatus;
    // Menueseite
    QFrame *mMenu;
    QTreeWidget *mTree;
    QTreeWidget *mHistorie = nullptr;
    QWidget *mHistorieBox = nullptr;
    QToolButton *mBtnHistorie = nullptr;
    QLabel *mLblZwischen = nullptr;
    QButtonGroup *mFilter;
};

#endif // DLGBRAUMODUS_H
