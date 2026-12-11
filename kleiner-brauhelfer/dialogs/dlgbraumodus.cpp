#include "dlgbraumodus.h"
#include <QApplication>
#include <QButtonGroup>
#include <QCheckBox>
#include <QAction>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFontDatabase>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QSet>
#include <QSpinBox>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmsystem.h>
#endif
#include "plausibel.h"
#include "brauhelfer.h"
#include "settings.h"
#include "sudobject.h"
#include "commands/undostack.h"
#include "commands/setmesswertcommand.h"
#include "commands/addmesswertcommand.h"
#include "commands/setmodeldatacommand.h"
#include "dialogs/dlghopfenabwiegen.h"
#include "dialogs/dlgrestextrakt.h"
#include "dialogs/dlgvolumen.h"
#include "dialogs/dlgbrauvorbereitung.h"
#include "hefeanstellen.h"
#include <QInputDialog>

extern Brauhelfer* bh;
extern Settings* gSettings;

DlgBraumodus* DlgBraumodus::Dialog = nullptr;

namespace
{
const char *Gruppe = "DlgBraumodus";

QFont schrift(int punkte, bool fett = false)
{
    QFont f = QApplication::font();
    f.setPointSize(punkte);
    f.setBold(fett);
    return f;
}

// Nebenaufgaben fuer den Einstellungsdialog (Nummer k wie Brauablauf::nebenaufgaben)
const QList<QPair<int, const char*>> nebenaufgabenKatalog = {
    {1, QT_TRANSLATE_NOOP("DlgBraumodus", "Schüttung abwiegen")},
    {2, QT_TRANSLATE_NOOP("DlgBraumodus", "Hopfen und Zutaten abwiegen")},
    {3, QT_TRANSLATE_NOOP("DlgBraumodus", "Läuterbottich vorbereiten")},
    {4, QT_TRANSLATE_NOOP("DlgBraumodus", "Nachguss vorbereiten/aufheizen")},
    {6, QT_TRANSLATE_NOOP("DlgBraumodus", "Messgeräte bereitlegen")},
    {7, QT_TRANSLATE_NOOP("DlgBraumodus", "Treber entsorgen, Geräte reinigen")},
    {8, QT_TRANSLATE_NOOP("DlgBraumodus", "Gärbehälter reinigen/desinfizieren")},
    {9, QT_TRANSLATE_NOOP("DlgBraumodus", "Kühler vorbereiten")},
    {10, QT_TRANSLATE_NOOP("DlgBraumodus", "Hefe vorbereiten")},
    {11, QT_TRANSLATE_NOOP("DlgBraumodus", "Sudpfanne reinigen")},
    {12, QT_TRANSLATE_NOOP("DlgBraumodus", "Behälter für die Gärung ausspülen (Ein-Topf)")}};
}

DlgBraumodus::DlgBraumodus(QWidget *parent) :
    DlgAbstract(staticMetaObject.className(), parent),
    mSud(nullptr),
    mAktuell(0),
    mAlarmQuittiert(false),
    mStumm(false),
    mBlinken(false),
    mSollErreichtGemeldet(false),
    mPrognoseErledigt(false),
    mZeitraffer(1.0),
    mTicks(0),
    mStandby(false),
    mNebenSumme(-1.0),
    mHopfenAusgleich(true)
{
    setWindowTitle(tr("Braumodus"));
    // Zeitraffer fuer Tests: im Debug-Build ueber die Einstellungen, sonst nur per INI ([DlgBraumodus] Zeitraffer)
    mZeitraffer = gSettings->valueInGroup(Gruppe, "Zeitraffer", 1.0).toDouble();
    if (mZeitraffer < 1.0)
        mZeitraffer = 1.0;
    mEchtStart = QDateTime::currentDateTime();
    mVirtStart = mEchtStart;
    aufbauenUi();
    mTimer.setSingleShot(true);
    mTimer.setInterval(0);
    connect(&mTimer, &QTimer::timeout, this, &DlgBraumodus::aktualisieren);
    mTimerAnzeige.setInterval(1000);
    connect(&mTimerAnzeige, &QTimer::timeout, this, &DlgBraumodus::tick);
    mTimerAnzeige.start();
    connect(bh, &Brauhelfer::modified, this, &DlgBraumodus::aktualisierenSpaeter);
    connect(bh, &Brauhelfer::discarded, this, &DlgBraumodus::aktualisierenSpaeter);
}

DlgBraumodus::~DlgBraumodus()
{
    weckerDauer(false);
    standbySperren(false);
}

// Toene als WAV im Speicher, volle Aussteuerung.
// Wecker: 4 kurze Pieptoene (2,7 kHz, Rechteck-aehnlich) + Pause; mit SND_LOOP klingelt er bis zum Stoppen.
// Gong (Temperaturmessung faellig): weicher Zweiklang ding-dong (C6 → G5) mit Ausklingen, zweimal.
enum class Ton { WeckerKurz, WeckerDauer, Gong };
static const QByteArray &tonWav(Ton art)
{
    static QByteArray puffer[3];
    QByteArray &buf = puffer[static_cast<int>(art)];
    if (!buf.isEmpty())
        return buf;
    const int rate = 22050;
    QByteArray pcm;
    auto gong = [&](double sek, double freq) {
        const int n = qRound(sek * rate);
        for (int i = 0; i < n; ++i)
        {
            const double t = static_cast<double>(i) / rate;
            double v = std::sin(2.0 * 3.14159265358979 * freq * t) + 0.35 * std::sin(2.0 * 3.14159265358979 * 2.0 * freq * t);
            const double huell = qMin(1.0, i / (0.005 * rate)) * std::exp(-3.0 * t);
            const qint16 s = static_cast<qint16>(qBound(-1.0, v / 1.35 * huell, 1.0) * 32000.0);
            pcm.append(static_cast<char>(s & 0xff));
            pcm.append(static_cast<char>((s >> 8) & 0xff));
        }
    };
    const bool lang = art == Ton::WeckerDauer;
    auto ton = [&](double sek, double freq) {
        const int n = qRound(sek * rate);
        for (int i = 0; i < n; ++i)
        {
            double v = std::sin(2.0 * 3.14159265358979 * freq * i / rate);
            v = qBound(-1.0, v * 3.0, 1.0);                 // abgeflachter Sinus: lauter, durchdringend
            const double huell = qMin(1.0, qMin(i, n - i) / (0.004 * rate)); // ohne Knacken
            const qint16 s = static_cast<qint16>(v * huell * 32000.0);
            pcm.append(static_cast<char>(s & 0xff));
            pcm.append(static_cast<char>((s >> 8) & 0xff));
        }
    };
    auto pause = [&](double sek) {
        pcm.append(QByteArray(qRound(sek * rate) * 2, '\0'));
    };
    const int folgen = art == Ton::Gong ? 0 : (lang ? 1 : 2);
    if (art == Ton::Gong)
    {
        for (int f = 0; f < 2; ++f)
        {
            gong(0.45, 1046.5);
            gong(0.75, 784.0);
        }
    }
    for (int f = 0; f < folgen; ++f)
    {
        for (int k = 0; k < 4; ++k)
        {
            ton(0.09, 2700.0);
            pause(0.06);
        }
        pause(0.45);
    }
    auto u32 = [&](quint32 v) { for (int i = 0; i < 4; ++i) buf.append(static_cast<char>((v >> (8 * i)) & 0xff)); };
    auto u16 = [&](quint16 v) { buf.append(static_cast<char>(v & 0xff)); buf.append(static_cast<char>(v >> 8)); };
    buf.append("RIFF"); u32(36 + pcm.size()); buf.append("WAVE");
    buf.append("fmt "); u32(16); u16(1); u16(1); u32(rate); u32(rate * 2); u16(2); u16(16);
    buf.append("data"); u32(pcm.size());
    buf.append(pcm);
    return buf;
}

bool DlgBraumodus::weckerAktiv() const
{
    return gSettings->valueInGroup(Gruppe, "Weckton", true).toBool();
}

void DlgBraumodus::weckerDauer(bool an)
{
    if (an == mWeckerLaeuft)
        return;
    mWeckerLaeuft = an;
  #ifdef Q_OS_WIN
    if (an)
        PlaySoundW(reinterpret_cast<LPCWSTR>(tonWav(Ton::WeckerDauer).constData()), nullptr, SND_MEMORY | SND_ASYNC | SND_LOOP | SND_NODEFAULT);
    else
        PlaySoundW(nullptr, nullptr, 0);
  #endif
}

void DlgBraumodus::weckerKurz(bool messung)
{
    if (mWeckerLaeuft)
        return;
  #ifdef Q_OS_WIN
    if (weckerAktiv())
    {
        PlaySoundW(reinterpret_cast<LPCWSTR>(tonWav(messung ? Ton::Gong : Ton::WeckerKurz).constData()), nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
        return;
    }
  #endif
    QApplication::beep();
}

void DlgBraumodus::showEvent(QShowEvent *event)
{
    DlgAbstract::showEvent(event);
}

void DlgBraumodus::closeEvent(QCloseEvent *event)
{
    weckerDauer(false);
    standbySperren(false);
    DlgAbstract::closeEvent(event);
}

void DlgBraumodus::standbySperren(bool an)
{
    // ext-s16b: Bildschirm und Rechner bleiben waehrend des Brautags wach (nur Windows)
    if (an == mStandby)
        return;
    mStandby = an;
  #ifdef Q_OS_WIN
    SetThreadExecutionState(an ? (ES_CONTINUOUS | ES_SYSTEM_REQUIRED | ES_DISPLAY_REQUIRED) : ES_CONTINUOUS);
  #endif
}

void DlgBraumodus::vollbildUmschalten()
{
    if (isFullScreen())
        showNormal();
    else
        showFullScreen();
}

bool DlgBraumodus::quittiert(int code) const
{
    return bh->modelMesswerte()->zeile(sudId(), code, ModelMesswerte::GroesseBeginn) >= 0;
}

double DlgBraumodus::sollAktuell() const
{
    if (mSchritte.isEmpty())
        return 0.0;
    const Brauablauf::Schritt &s = mSchritte[mAktuell];
    return s.solldauer + Brauablauf::verlaengerung(s, bh, sudId());
}

void DlgBraumodus::verlaengern()
{
    if (mSchritte.isEmpty() || gesperrt())
        return;
    const Brauablauf::Schritt &s = mSchritte[mAktuell];
    if (s.art == Brauablauf::Art::Countdown && s.hatTimer())
    {
        const double ext = Brauablauf::verlaengerung(s, bh, sudId()) + 5.0;
        gUndoStack->push(new SetMesswertCommand(bh, sudRow(), s.beginnSchritt, s.beginnGroesse, ModelMesswerte::zeitWert(mBeginn),
                                                ModelMesswerte::MethodeUhr, QString(), ext));
        mLetzterTon = QDateTime();
        naechsteKontrolleSetzen();
        aktualisieren();
        return;
    }
    if (s.id.endsWith(QStringLiteral(".jod")))
    {
        // Nicht jodnormal: zurueck in die letzte Rast und diese um 10 min verlaengern
        int r = mAktuell - 1;
        while (r >= 0 && mSchritte[r].art != Brauablauf::Art::Countdown)
            --r;
        if (r < 0)
            return;
        const Brauablauf::Schritt &rast = mSchritte[r];
        const QDateTime b = Brauablauf::beginn(rast, bh, sudId());
        if (!b.isValid())
            return;
        gUndoStack->beginMacro(tr("Braumodus: Rast verlängern (Jodprobe)"));
        if (rast.dauerSchritt >= 0 && bh->modelMesswerte()->zeile(sudId(), rast.dauerSchritt, rast.dauerGroesse) >= 0)
            gUndoStack->push(new SetMesswertCommand(bh, sudRow(), rast.dauerSchritt, rast.dauerGroesse, QVariant(), 0));
        const double ext = Brauablauf::verlaengerung(rast, bh, sudId()) + 10.0;
        gUndoStack->push(new SetMesswertCommand(bh, sudRow(), rast.beginnSchritt, rast.beginnGroesse, ModelMesswerte::zeitWert(b),
                                                ModelMesswerte::MethodeUhr, tr("nicht jodnormal"), ext));
        gUndoStack->endMacro();
        aktivieren(r, b);
    }
}

void DlgBraumodus::ereignisseAktualisieren(const QDateTime &now, bool &faellig)
{
    faellig = false;
    const Brauablauf::Einstellungen e = einstellungen();
    const double vorwarnung = gSettings->valueInGroup(Gruppe, "Vorwarnzeit", 1.0).toDouble();
    Q_UNUSED(e)
    // aktive (Bezugsschritt erreicht) und offene Erinnerungen mit Knopf, dazu zwei kommende als Vorschau
    QList<Brauablauf::Ereignis> aktiv, vorschau;
    for (const Brauablauf::Ereignis &ev : mEreignisse)
    {
        if (quittiert(ev.schritt))
            continue;
        if (ev.bezug <= mAktuell)
            aktiv.append(ev);
        else if (vorschau.size() < 2)
            vorschau.append(ev);
    }
    QString signatur = QString::number(mAktuell) + (gesperrt() ? QStringLiteral("g") : QString());
    for (const auto &ev : aktiv)
        signatur += QStringLiteral("a%1;").arg(ev.schritt);
    for (const auto &ev : vorschau)
        signatur += QStringLiteral("v%1;").arg(ev.schritt);
    if (signatur != mEreignisSignatur)
    {
        mEreignisSignatur = signatur;
        mEreignisLabels.clear();
        QLayoutItem *item;
        while ((item = mNaechstesLayout->takeAt(0)) != nullptr)
        {
            if (item->layout())
            {
                QLayoutItem *sub;
                while ((sub = item->layout()->takeAt(0)) != nullptr)
                {
                    delete sub->widget();
                    delete sub;
                }
            }
            delete item->widget();
            delete item;
        }
        for (const auto &ev : aktiv)
        {
            QHBoxLayout *zeile = new QHBoxLayout();
            QLabel *lbl = new QLabel(mNaechstesWidget);
            lbl->setFont(schrift(12, true));
            lbl->setWordWrap(true);
            zeile->addWidget(lbl, 1);
            QPushButton *btn = new QPushButton(tr("Erledigt"), mNaechstesWidget);
            btn->setAutoDefault(false);
            btn->setEnabled(!gesperrt());
            const int code = ev.schritt;
            connect(btn, &QPushButton::clicked, this, [this, code]() {
                gUndoStack->push(new SetMesswertCommand(bh, sudRow(), code, ModelMesswerte::GroesseBeginn,
                                                        ModelMesswerte::zeitWert(jetzt()), ModelMesswerte::MethodeUhr));
                speichern();
            });
            zeile->addWidget(btn);
            mNaechstesLayout->addLayout(zeile);
            mEreignisLabels.append({code, lbl});
        }
        for (const auto &ev : vorschau)
        {
            QLabel *lbl = new QLabel(mNaechstesWidget);
            lbl->setEnabled(false);
            mNaechstesLayout->addWidget(lbl);
            mEreignisLabels.append({-ev.schritt - 1, lbl});
        }
        mLblNaechstesKopf->setVisible(!aktiv.isEmpty() || !vorschau.isEmpty());
    }
    // Texte, Vorwarnung und Faelligkeit
    // ext-s22: im Endschritt (z. B. nach "Hefe später zugeben") sind offene Gaben nicht mehr "JETZT
    // fällig", sondern nur noch unbestätigt: kein Alarm, Knopf "Erledigt" bleibt zum Nachtragen
    const bool imEndschritt = mAktuell >= 0 && mAktuell < mSchritte.size() && mSchritte[mAktuell].abschluss;
    QSet<int> neuFaellig;
    for (const auto &paar : mEreignisLabels)
    {
        const bool istVorschau = paar.first < 0;
        const int code = istVorschau ? -paar.first - 1 : paar.first;
        for (const Brauablauf::Ereignis &ev : mEreignisse)
        {
            if (ev.schritt != code)
                continue;
            const qint64 rest = now.secsTo(ev.faellig);
            QString text;
            QString farbe;
            const QString stueck = stueckelungText(code);
            if (istVorschau)
            {
                text = QStringLiteral("≈ %1  %2").arg(uhrzeit(ev.faellig), ev.text);
            }
            else if (rest > 0)
            {
                text = QStringLiteral("%1 (%2)  %3").arg(uhrzeit(ev.faellig), minutenText(rest, true), ev.text);
                if (rest <= qRound64(vorwarnung * 60.0))
                {
                    farbe = QStringLiteral("#e08000");
                    if (!mVorgewarnt.contains(code) && !gesperrt())
                    {
                        mVorgewarnt.insert(code);
                        weckerKurz();
                    }
                }
            }
            else if (imEndschritt)
            {
                text = tr("nicht bestätigt: %1").arg(ev.text);
                farbe = QStringLiteral("#808080");
            }
            else
            {
                text = QStringLiteral("%1  ").arg(tr("JETZT")) + ev.text + QStringLiteral("  (") + tr("fällig seit %1").arg(minutenText(-rest, false)) + QStringLiteral(")");
                farbe = QStringLiteral("#d00000");
                neuFaellig.insert(code);
            }
            if (!stueck.isEmpty())
                text += QStringLiteral("  [") + stueck + QStringLiteral("]");
            paar.second->setText(text);
            paar.second->setStyleSheet(farbe.isEmpty() ? QString() : QStringLiteral("color: %1;").arg(farbe));
            break;
        }
    }
    // neue faellige Erinnerung: Ton wieder an
    for (int c : neuFaellig)
    {
        if (!mFaellig.contains(c))
        {
            mStumm = false;
            mLetzterTon = QDateTime();
        }
    }
    mFaellig = neuFaellig;
    faellig = !neuFaellig.isEmpty() && !gesperrt();
}

void DlgBraumodus::restoreView()
{
    DlgAbstract::restoreView(staticMetaObject.className(), Dialog);
}

void DlgBraumodus::saveSettings()
{
}

void DlgBraumodus::loadSettings()
{
}

QDateTime DlgBraumodus::jetzt() const
{
    const QDateTime echt = QDateTime::currentDateTime();
    if (mZeitraffer <= 1.0)
        return echt;
    return mVirtStart.addMSecs(static_cast<qint64>(mEchtStart.msecsTo(echt) * mZeitraffer));
}

Brauablauf::Einstellungen DlgBraumodus::einstellungen() const
{
    Brauablauf::Einstellungen e;
    e.aufheizrate = gSettings->aufheizrate();
    auto wert = [](const char *key, double standard) { return gSettings->valueInGroup(Gruppe, key, standard).toDouble(); };
    e.leitungswasser = wert("Leitungswasser", e.leitungswasser);
    e.richtzeitHandgriff = wert("RichtzeitHandgriff", e.richtzeitHandgriff);
    e.richtzeitLaeutern = wert("RichtzeitLaeutern", e.richtzeitLaeutern);
    e.richtzeitKuehlen = wert("RichtzeitKuehlen", e.richtzeitKuehlen);
    e.laeuterruhe = wert("Laeuterruhe", e.laeuterruhe);
    e.nachgussTemperatur = wert("Nachgusstemperatur", e.nachgussTemperatur);
    e.anstellTemperatur = wert("Anstelltemperatur", e.anstellTemperatur);
    e.toleranz = wert("Toleranz", e.toleranz);
    e.kontrolleAbstand = wert("Kontrollabstand", e.kontrolleAbstand);
    e.puffer = wert("Puffer", e.puffer);
    e.rehydrierzeit = wert("Rehydrierzeit", e.rehydrierzeit);
    e.nachgussSeparat = gSettings->valueInGroup(Gruppe, "NachgussSeparat", true).toBool();
    e.jodprobe = gSettings->valueInGroup(Gruppe, "Jodprobe", true).toBool();
    e.farbmalzInLaeuterruhe = gSettings->valueInGroup(Gruppe, "FarbmalzLaeuterruhe", true).toBool();
    for (const auto &n : nebenaufgabenKatalog)
        if (!gSettings->valueInGroup(Gruppe, QStringLiteral("Nebenaufgabe%1").arg(n.first), true).toBool())
            e.nebenaufgabenAus.append(n.first);
    return e;
}

bool DlgBraumodus::autoSpeichern() const
{
    return gSettings->valueInGroup(Gruppe, "AutoSpeichern", true).toBool();
}

int DlgBraumodus::sudRow() const
{
    return mSud ? mSud->row() : -1;
}

QVariant DlgBraumodus::sudId() const
{
    return mSud ? QVariant(mSud->id()) : QVariant();
}

bool DlgBraumodus::gesperrt() const
{
    if (!mSud || !mSud->isLoaded())
        return true;
    return static_cast<Brauhelfer::SudStatus>(mSud->getStatus()) != Brauhelfer::SudStatus::Rezept && !gSettings->ForceEnabled;
}

QString DlgBraumodus::uhrzeit(const QDateTime &dt) const
{
    return dt.isValid() ? QLocale().toString(dt.time(), QStringLiteral("HH:mm")) : QStringLiteral("–");
}

QString DlgBraumodus::minutenText(qint64 s, bool in) const
{
    // "in 27 min" / "12 min"; unter einer Minute in Sekunden
    const QString t = s < 60 ? tr("%1 s").arg(s) : tr("%1 min").arg((s + 30) / 60);
    return in ? tr("in %1").arg(t) : t;
}

QString DlgBraumodus::stueckelungText(int code) const
{
    // Hopfen-Erinnerung mit der abgewogenen Stueckelung (Fenster "Hopfen abwiegen")
    if (code < ModelMesswerte::SchrittHopfengabe || code >= ModelMesswerte::SchrittZutat || mHopfenSudId != sudId())
        return QString();
    for (const Brauablauf::Hopfenposten &p : mHopfenStand)
    {
        if (p.index != code - ModelMesswerte::SchrittHopfengabe)
            continue;
        if (p.chargen.isEmpty() && std::fabs(p.mengeRest - p.menge) < 0.05)
            return QString();
        QStringList teile;
        for (const Brauablauf::Charge &t : p.chargen)
            teile << tr("%1 g à %2 %").arg(QLocale().toString(t.menge, 'f', 1), QLocale().toString(t.alpha, 'f', 1));
        if (p.mengeRest > 0.0)
            teile << tr("%1 g à %2 %").arg(QLocale().toString(p.mengeRest, 'f', 1), QLocale().toString(p.alphaRest, 'f', 1));
        return teile.join(QStringLiteral(" + "));
    }
    return QString();
}

QString DlgBraumodus::dauerText(qint64 s, bool vorzeichen) const
{
    const bool neg = s < 0;
    s = std::llabs(s);
    const qint64 h = s / 3600, m = (s / 60) % 60, sek = s % 60;
    QString t = h > 0 ? QStringLiteral("%1:%2:%3").arg(h).arg(m, 2, 10, QLatin1Char('0')).arg(sek, 2, 10, QLatin1Char('0'))
                      : QStringLiteral("%1:%2").arg(m, 2, 10, QLatin1Char('0')).arg(sek, 2, 10, QLatin1Char('0'));
    if (vorzeichen)
        t.prepend(neg ? QStringLiteral("−") : QStringLiteral("+"));
    return t;
}

void DlgBraumodus::aufbauenUi()
{
    resize(1000, 760);
    QVBoxLayout *haupt = new QVBoxLayout(this);
    haupt->setContentsMargins(6, 6, 6, 6);

    // Kopfzeile
    QHBoxLayout *kopf = new QHBoxLayout();
    mBtnMenu = new QToolButton(this);
    mBtnMenu->setText(QStringLiteral("☰"));
    mBtnMenu->setFont(schrift(16, true));
    mBtnMenu->setToolTip(tr("Ablauf: Verlauf und weitere Schritte (F2)"));
    mBtnMenu->setCheckable(true);
    connect(mBtnMenu, &QToolButton::clicked, this, &DlgBraumodus::menuUmschalten);
    kopf->addWidget(mBtnMenu);
    mLblSud = new QLabel(this);
    mLblSud->setFont(schrift(12, true));
    kopf->addWidget(mLblSud, 1);
    mLblBrautag = new QLabel(this);
    kopf->addWidget(mLblBrautag);
    mBtnHistorie = new QToolButton(this);
    mBtnHistorie->setText(tr("Werte ▸"));
    mBtnHistorie->setFont(schrift(12));
    mBtnHistorie->setCheckable(true);
    mBtnHistorie->setToolTip(tr("Liste aller eingetragenen Werte dieses Brautags ein-/ausklappen"));
    connect(mBtnHistorie, &QToolButton::toggled, this, [this](bool an) {
        mBtnHistorie->setText(an ? tr("Werte ◂") : tr("Werte ▸"));
        mHistorieBox->setVisible(an);
        // Fenster verbreitern statt die Hauptansicht zu stauchen
        if (!isMaximized() && !isFullScreen())
            resize(width() + (an ? 320 : -320), height());
        historieAufbauen();
    });
    kopf->addWidget(mBtnHistorie);
    mBtnVollbild = new QToolButton(this);
    mBtnVollbild->setText(QStringLiteral("⛶"));
    mBtnVollbild->setFont(schrift(14));
    mBtnVollbild->setToolTip(tr("Vollbild ein/aus (F11)"));
    connect(mBtnVollbild, &QToolButton::clicked, this, &DlgBraumodus::vollbildUmschalten);
    kopf->addWidget(mBtnVollbild);
    mBtnEinstellungen = new QToolButton(this);
    mBtnEinstellungen->setText(QStringLiteral("⚙"));
    mBtnEinstellungen->setFont(schrift(14));
    mBtnEinstellungen->setToolTip(tr("Einstellungen des Braumodus"));
    connect(mBtnEinstellungen, &QToolButton::clicked, this, &DlgBraumodus::einstellungenBearbeiten);
    kopf->addWidget(mBtnEinstellungen);
    haupt->addLayout(kopf);

    // Heizquellen-Schalter (ext-s18c)
    mHeizLeiste = new QWidget(this);
    mHeizLayout = new QHBoxLayout(mHeizLeiste);
    mHeizLayout->setContentsMargins(0, 0, 0, 0);
    mLblHeiz = new QLabel(mHeizLeiste);
    mLblHeiz->setWordWrap(true);
    mHeizLeiste->setVisible(false);
    haupt->addWidget(mHeizLeiste);

    // Inhalt (Hauptansicht + ueberlagernde Menueseite)
    mInhalt = new QWidget(this);
    haupt->addWidget(mInhalt, 1);
    QHBoxLayout *inhalt = new QHBoxLayout(mInhalt);
    inhalt->setContentsMargins(0, 0, 0, 0);
    QScrollArea *scroll = new QScrollArea(mInhalt);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    inhalt->addWidget(scroll, 3);

    // rechts, ausklappbar: alle eingetragenen Werte (Historie)
    mHistorieBox = new QWidget(mInhalt);
    QVBoxLayout *rechts = new QVBoxLayout(mHistorieBox);
    rechts->setContentsMargins(0, 0, 0, 0);
    QLabel *lblHist = new QLabel(tr("Eingetragene Werte"), mHistorieBox);
    lblHist->setFont(schrift(11, true));
    rechts->addWidget(lblHist);
    mHistorie = new QTreeWidget(mHistorieBox);
    mHistorie->setColumnCount(3);
    mHistorie->setHeaderLabels({tr("Uhrzeit"), tr("Was"), tr("Wert")});
    mHistorie->setRootIsDecorated(false);
    mHistorie->setSelectionMode(QAbstractItemView::NoSelection);
    mHistorie->setFocusPolicy(Qt::NoFocus);
    mHistorie->setFont(schrift(10));
    mHistorie->setMinimumWidth(280);
    mHistorie->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    mHistorie->header()->setSectionResizeMode(1, QHeaderView::Stretch);
    mHistorie->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    mHistorie->header()->setStretchLastSection(false);
    mHistorie->setToolTip(tr("Alle in diesem Brautag eingetragenen Messwerte, neueste oben. Korrigieren: ☰ → Doppelklick auf den Schritt (Brauprotokoll)."));
    rechts->addWidget(mHistorie, 1);
    inhalt->addWidget(mHistorieBox, 1);
    mHistorieBox->hide();
    mRahmen = new QFrame();
    mRahmen->setObjectName(QStringLiteral("rahmen"));
    scroll->setWidget(mRahmen);
    QVBoxLayout *v = new QVBoxLayout(mRahmen);
    v->setSpacing(10);

    mLblGesperrt = new QLabel(mRahmen);
    mLblGesperrt->setWordWrap(true);
    mLblGesperrt->setStyleSheet(QStringLiteral("color: #b00020; font-weight: bold;"));
    v->addWidget(mLblGesperrt);

    mLblPhase = new QLabel(mRahmen);
    mLblPhase->setFont(schrift(11, true));
    v->addWidget(mLblPhase);
    mLblTitel = new QLabel(mRahmen);
    mLblTitel->setFont(schrift(24, true));
    mLblTitel->setWordWrap(true);
    v->addWidget(mLblTitel);

    // Soll + Timer nebeneinander
    QHBoxLayout *mitte = new QHBoxLayout();
    QVBoxLayout *timerBox = new QVBoxLayout();
    mLblTimer = new QLabel(mRahmen);
    QFont tf = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    tf.setPointSize(44);
    tf.setBold(true);
    mLblTimer->setFont(tf);
    mLblTimer->setAlignment(Qt::AlignCenter);
    mLblTimer->setMinimumWidth(260);
    timerBox->addWidget(mLblTimer);
    QHBoxLayout *timerInfo = new QHBoxLayout();
    mLblTimerInfo = new QLabel(mRahmen);
    mLblTimerInfo->setAlignment(Qt::AlignCenter);
    mLblTimerInfo->setWordWrap(true);
    timerInfo->addWidget(mLblTimerInfo, 1);
    mBtnStumm = new QToolButton(mRahmen);
    mBtnStumm->setText(tr("Ton aus"));
    mBtnStumm->setToolTip(tr("Alarmton für diesen Schritt stumm schalten (die Anzeige bleibt)"));
    connect(mBtnStumm, &QToolButton::clicked, this, &DlgBraumodus::stummSchalten);
    timerInfo->addWidget(mBtnStumm);
    mBtnMessen = new QPushButton(tr("🌡 Temperatur eintragen"), mRahmen);
    mBtnMessen->setAutoDefault(false);
    mBtnMessen->setToolTip(tr("Jederzeit eine Zwischenmessung eintragen (setzt die nächste Kontrolle neu)"));
    connect(mBtnMessen, &QPushButton::clicked, this, &DlgBraumodus::manuelleMessung);
    timerInfo->addWidget(mBtnMessen);
    timerBox->addLayout(timerInfo);
    mitte->addLayout(timerBox, 1);
    mSollFrame = new QFrame(mRahmen);
    mSollFrame->setFrameShape(QFrame::StyledPanel);
    mSollLayout = new QGridLayout(mSollFrame);
    mitte->addWidget(mSollFrame, 1);
    v->addLayout(mitte);

    mLblAnweisung = new QLabel(mRahmen);
    mLblAnweisung->setFont(schrift(13));
    mLblAnweisung->setWordWrap(true);
    v->addWidget(mLblAnweisung);
    mLblHinweis = new QLabel(mRahmen);
    mLblHinweis->setWordWrap(true);
    mLblHinweis->setStyleSheet(QStringLiteral("font-style: italic;"));
    v->addWidget(mLblHinweis);

    // ext-s20: Schritt 1 "Brauanlage und Einstellungen": Anlage waehlen, bearbeiten, Einstellungen
    mAnlageLeiste = new QWidget(mRahmen);
    {
        QHBoxLayout *al = new QHBoxLayout(mAnlageLeiste);
        al->setContentsMargins(0, 0, 0, 0);
        QLabel *lbl = new QLabel(tr("Brauanlage:"), mAnlageLeiste);
        lbl->setFont(schrift(12));
        al->addWidget(lbl);
        mCbAnlage = new QComboBox(mAnlageLeiste);
        mCbAnlage->setFont(schrift(12));
        mCbAnlage->setMinimumWidth(260);
        mCbAnlage->setToolTip(tr("Eine andere Anlage rechnet das Rezept mit deren Werten neu."));
        connect(mCbAnlage, &QComboBox::currentIndexChanged, this, &DlgBraumodus::anlageGewaehlt);
        al->addWidget(mCbAnlage);
        QPushButton *bearbeiten = new QPushButton(tr("Anlage bearbeiten…"), mAnlageLeiste);
        bearbeiten->setFont(schrift(12));
        bearbeiten->setAutoDefault(false);
        bearbeiten->setToolTip(tr("Öffnet die Ausrüstung (Kennwerte, Geräte). Änderungen erscheinen hier sofort."));
        connect(bearbeiten, &QPushButton::clicked, this, &DlgBraumodus::anlageBearbeiten);
        al->addWidget(bearbeiten);
        QPushButton *einst = new QPushButton(tr("Einstellungen…"), mAnlageLeiste);
        einst->setFont(schrift(12));
        einst->setAutoDefault(false);
        connect(einst, &QPushButton::clicked, this, &DlgBraumodus::einstellungenBearbeiten);
        al->addWidget(einst);
        al->addStretch(1);
    }
    mAnlageLeiste->hide();
    v->addWidget(mAnlageLeiste);

    // ext-s21: Anstellen: andere Hefe waehlen, Hefe erst an einem spaeteren Tag zugeben
    mHefeLeiste = new QWidget(mRahmen);
    {
        QHBoxLayout *hl = new QHBoxLayout(mHefeLeiste);
        hl->setContentsMargins(0, 0, 0, 0);
        mBtnAndereHefe = new QPushButton(tr("Andere Hefe…"), mHefeLeiste);
        mBtnAndereHefe->setFont(schrift(12));
        mBtnAndereHefe->setAutoDefault(false);
        mBtnAndereHefe->setToolTip(tr("Eine andere Hefe aus den Rohstoffen wählen (gleiche Art zuerst). Gilt auch für das Rezept. "
                                      "Bei Trockenhefe entfällt der Hefestarter."));
        connect(mBtnAndereHefe, &QPushButton::clicked, this, &DlgBraumodus::andereHefe);
        hl->addWidget(mBtnAndereHefe);
        mBtnHefeSpaeter = new QPushButton(tr("Hefe später zugeben…"), mHefeLeiste);
        mBtnHefeSpaeter->setFont(schrift(12));
        mBtnHefeSpaeter->setAutoDefault(false);
        mBtnHefeSpaeter->setToolTip(tr("Die Hefe erst an einem späteren Tag zugeben. Der Brautag endet ohne Anstellen; "
                                       "angestellt wird im Reiter Gärverlauf mit „Jetzt anstellen…“."));
        connect(mBtnHefeSpaeter, &QPushButton::clicked, this, &DlgBraumodus::hefeSpaeter);
        hl->addWidget(mBtnHefeSpaeter);
        hl->addStretch(1);
    }
    mHefeLeiste->hide();
    v->addWidget(mHefeLeiste);

    // Messkarte (getriggerte Zwischenmessung)
    mKarteFrame = new QFrame(mRahmen);
    mKarteFrame->setObjectName(QStringLiteral("karte"));
    mKarteFrame->setStyleSheet(QStringLiteral("QFrame#karte { border: 2px solid #e08000; border-radius: 6px; background: rgba(224,128,0,40); }"));
    QHBoxLayout *k = new QHBoxLayout(mKarteFrame);
    mLblKarte = new QLabel(mKarteFrame);
    mLblKarte->setFont(schrift(13, true));
    k->addWidget(mLblKarte);
    mEdKarte = new QLineEdit(mKarteFrame);
    mEdKarte->setFont(schrift(13));
    mEdKarte->setMaximumWidth(120);
    connect(mEdKarte, &QLineEdit::returnPressed, this, &DlgBraumodus::messkarteOk);
    k->addWidget(mEdKarte);
    k->addWidget(new QLabel(QStringLiteral("°C"), mKarteFrame));
    QPushButton *ok = new QPushButton(tr("Eintragen"), mKarteFrame);
    ok->setAutoDefault(false);
    connect(ok, &QPushButton::clicked, this, &DlgBraumodus::messkarteOk);
    k->addWidget(ok);
    QPushButton *spaeter = new QPushButton(tr("Später (2 min)"), mKarteFrame);
    spaeter->setAutoDefault(false);
    connect(spaeter, &QPushButton::clicked, this, &DlgBraumodus::messkarteSpaeter);
    k->addWidget(spaeter);
    k->addStretch(1);
    v->addWidget(mKarteFrame);
    mLblKarteHinweis = new QLabel(mRahmen);
    mLblKarteHinweis->setWordWrap(true);
    mLblKarteHinweis->setStyleSheet(QStringLiteral("color: #e08000; font-weight: bold;"));
    v->addWidget(mLblKarteHinweis);

    // Eingaben
    mEingabenWidget = new QWidget(mRahmen);
    mEingabenLayout = new QGridLayout(mEingabenWidget);
    mEingabenLayout->setContentsMargins(0, 0, 0, 0);
    v->addWidget(mEingabenWidget);

    // Nebenaufgaben
    mLblNebenKopf = new QLabel(mRahmen);
    mLblNebenKopf->setFont(schrift(11, true));
    v->addWidget(mLblNebenKopf);
    mNebenWidget = new QWidget(mRahmen);
    mNebenLayout = new QVBoxLayout(mNebenWidget);
    mNebenLayout->setContentsMargins(12, 0, 0, 0);
    v->addWidget(mNebenWidget);

    mLblNaechstesKopf = new QLabel(tr("Als Nächstes:"), mRahmen);
    mLblNaechstesKopf->setFont(schrift(11, true));
    mLblNaechstesKopf->hide();
    v->addWidget(mLblNaechstesKopf);
    mNaechstesWidget = new QWidget(mRahmen);
    mNaechstesLayout = new QVBoxLayout(mNaechstesWidget);
    mNaechstesLayout->setContentsMargins(12, 0, 0, 0);
    v->addWidget(mNaechstesWidget);

    mLblDanach = new QLabel(mRahmen);
    mLblDanach->setWordWrap(true);
    v->addWidget(mLblDanach);
    v->addStretch(1);

    // ueber den Knoepfen: Zwischenmessungen des aktiven Schritts
    mLblZwischen = new QLabel(mRahmen);
    mLblZwischen->setFont(schrift(12));
    mLblZwischen->setWordWrap(true);
    mLblZwischen->setTextFormat(Qt::RichText);
    mLblZwischen->hide();
    v->addWidget(mLblZwischen);

    // Knoepfe
    QHBoxLayout *knoepfe = new QHBoxLayout();
    mBtnZurueck = new QPushButton(QStringLiteral("◀ ") + tr("Zurück"), this);
    mBtnZurueck->setAutoDefault(false);
    mBtnZurueck->setMinimumHeight(48);
    connect(mBtnZurueck, &QPushButton::clicked, this, &DlgBraumodus::zurueck);
    knoepfe->addWidget(mBtnZurueck);
    mBtnUeberspringen = new QPushButton(tr("Überspringen"), this);
    mBtnUeberspringen->setAutoDefault(false);
    mBtnUeberspringen->setMinimumHeight(48);
    connect(mBtnUeberspringen, &QPushButton::clicked, this, &DlgBraumodus::ueberspringen);
    knoepfe->addWidget(mBtnUeberspringen);
    mBtnVerlaengern = new QPushButton(this);
    mBtnVerlaengern->setAutoDefault(false);
    mBtnVerlaengern->setMinimumHeight(48);
    connect(mBtnVerlaengern, &QPushButton::clicked, this, &DlgBraumodus::verlaengern);
    knoepfe->addWidget(mBtnVerlaengern);
    knoepfe->addStretch(1);
    mBtnHaupt = new QPushButton(this);
    mBtnHaupt->setFont(schrift(16, true));
    mBtnHaupt->setMinimumHeight(64);
    mBtnHaupt->setMinimumWidth(320);
    mBtnHaupt->setDefault(true);
    connect(mBtnHaupt, &QPushButton::clicked, this, &DlgBraumodus::hauptknopf);
    knoepfe->addWidget(mBtnHaupt);
    haupt->addLayout(knoepfe);
    mLblStatus = new QLabel(this);
    mLblStatus->setAlignment(Qt::AlignCenter);
    haupt->addWidget(mLblStatus);

    // Menueseite (ueberlagert den Inhalt, links)
    mMenu = new QFrame(mInhalt);
    mMenu->setFrameShape(QFrame::StyledPanel);
    mMenu->setAutoFillBackground(true);
    QVBoxLayout *m = new QVBoxLayout(mMenu);
    QHBoxLayout *filter = new QHBoxLayout();
    mFilter = new QButtonGroup(mMenu);
    const QStringList filterTexte = {tr("Verlauf"), tr("Weitere Schritte"), tr("Alle")};
    for (int i = 0; i < filterTexte.size(); ++i)
    {
        QRadioButton *rb = new QRadioButton(filterTexte[i], mMenu);
        mFilter->addButton(rb, i);
        filter->addWidget(rb);
    }
    mFilter->button(2)->setChecked(true);
    connect(mFilter, &QButtonGroup::idClicked, this, [this](int) { menuAufbauen(); });
    m->addLayout(filter);
    mTree = new QTreeWidget(mMenu);
    mTree->setColumnCount(4);
    mTree->setHeaderLabels({QString(), tr("Schritt"), tr("Uhrzeit"), tr("Werte")});
    mTree->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
    mTree->setRootIsDecorated(true);
    connect(mTree, &QTreeWidget::itemDoubleClicked, this, &DlgBraumodus::menuGeklickt);
    m->addWidget(mTree);
    QPushButton *btnNeu = new QPushButton(tr("Protokoll löschen und neu beginnen…"), mMenu);
    btnNeu->setAutoDefault(false);
    btnNeu->setToolTip(tr("Alle Einträge dieses Suds im Brauprotokoll löschen und bei Schritt 1 beginnen (rückgängig machbar)"));
    connect(btnNeu, &QPushButton::clicked, this, &DlgBraumodus::neuBeginnen);
    m->addWidget(btnNeu);
    QLabel *menuHilfe = new QLabel(tr("Doppelklick: erledigter Schritt → Brauprotokoll zum Korrigieren; kommender Schritt → hierhin springen. F11 = Vollbild."), mMenu);
    menuHilfe->setWordWrap(true);
    m->addWidget(menuHilfe);
    mMenu->hide();
}

void DlgBraumodus::resizeEvent(QResizeEvent *event)
{
    DlgAbstract::resizeEvent(event);
    if (mMenu && mInhalt)
        mMenu->setGeometry(0, 0, qMin(mInhalt->width(), qMax(520, mInhalt->width() * 2 / 3)), mInhalt->height());
}

void DlgBraumodus::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_F11)
    {
        vollbildUmschalten();
        return;
    }
    if (event->key() == Qt::Key_F2)
    {
        mBtnMenu->click();
        return;
    }
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
    {
        // Enter im Messfeld traegt nur den Wert ein (returnPressed); Countdown-Schritte
        // (Rast, Kochen, Laeuterruhe …) enden nur per Klick auf den Hauptknopf
        if (mEdKarte->hasFocus() || (!mSchritte.isEmpty() && mSchritte[mAktuell].art == Brauablauf::Art::Countdown))
        {
            event->accept();
            return;
        }
    }
    if (event->key() == Qt::Key_Escape)
    {
        // Esc schliesst nur die Menueseite, nie versehentlich den Braumodus
        if (mMenu->isVisible())
            mBtnMenu->click();
        return;
    }
    DlgAbstract::keyPressEvent(event);
}

void DlgBraumodus::menuUmschalten()
{
    const bool zeigen = !mMenu->isVisible();
    mBtnMenu->setChecked(zeigen);
    if (zeigen)
    {
        resizeEvent(nullptr);
        menuAufbauen();
        mMenu->show();
        mMenu->raise();
    }
    else
    {
        mMenu->hide();
    }
}

void DlgBraumodus::setSud(SudObject *sud, bool erzwingen)
{
    if (mSud != sud)
    {
        if (mSud)
            disconnect(mSud, nullptr, this, nullptr);
        mSud = sud;
        if (mSud)
            connect(mSud, &SudObject::loadedChanged, this, &DlgBraumodus::aktualisierenSpaeter);
    }
    if (!mSud || !mSud->isLoaded())
    {
        mSchritte.clear();
        anzeigeAktualisieren();
        return;
    }
    if (mSudIdGestartet != sudId() || erzwingen)
        starten();
}

void DlgBraumodus::aktualisierenSpaeter()
{
    mTimer.start();
}

void DlgBraumodus::starten()
{
    mSudIdGestartet = sudId();
    mUebersprungen.clear();
    mSchritte = Brauablauf::erzeugen(bh, sudRow(), einstellungen());
    mLblSud->setText(tr("Braumodus: %1").arg(mSud->getSudname()));
    if (mSchritte.isEmpty())
    {
        anzeigeAktualisieren();
        return;
    }
    const Brauablauf::Stand st = Brauablauf::fortsetzen(mSchritte, bh, sudId());
    // ext-s20: Schritt 1 = Brauanlage und Einstellungen, die Vorbereitung folgt nach dessen Quittung
    heizleisteAufbauen();
    int index = 0;
    QDateTime beginn;
    bool geloescht = false;
    if (st.hatProtokoll && !gesperrt())
    {
        const QString text = st.laeuft
                ? tr("Für diesen Sud gibt es schon Einträge im Brauprotokoll.\n\nFortsetzen ab „%1“ (läuft seit %2)?")
                      .arg(mSchritte[st.aktuell].titel, uhrzeit(st.beginn))
                : tr("Für diesen Sud gibt es schon Einträge im Brauprotokoll.\n\nFortsetzen ab „%1“?").arg(mSchritte[st.aktuell].titel);
        QMessageBox box(QMessageBox::Question, tr("Braumodus fortsetzen?"), text, QMessageBox::NoButton, this);
        box.setInformativeText(tr("„Von vorn“ behält die eingetragenen Werte zum Überschreiben. "
                                  "„Neu beginnen“ löscht das Brauprotokoll dieses Suds (mit Rückfrage; rückgängig bis zum nächsten Schritt)."));
        QPushButton *weiter = box.addButton(tr("Fortsetzen"), QMessageBox::AcceptRole);
        QPushButton *vorn = box.addButton(tr("Von vorn, Werte behalten"), QMessageBox::RejectRole);
        QPushButton *neu = box.addButton(tr("Neu beginnen, Protokoll löschen"), QMessageBox::DestructiveRole);
        box.setDefaultButton(weiter);
        box.exec();
        if (box.clickedButton() == weiter)
        {
            index = st.aktuell;
            beginn = st.beginn;
        }
        else if (box.clickedButton() == neu)
        {
            // bei "Nein" in der Sicherheitsabfrage: von vorn mit Werten
            geloescht = protokollLoeschen();
        }
        Q_UNUSED(vorn)
    }
    else if (st.hatProtokoll)
    {
        index = st.aktuell;
        beginn = st.beginn;
    }
    if (!gesperrt() && autoSpeichern() && bh->isDirty() && !geloescht)
        QMessageBox::information(this, tr("Braumodus"),
                                 tr("Es gibt ungespeicherte Änderungen. Der Braumodus speichert nach jedem Schritt automatisch; "
                                    "dabei werden auch diese Änderungen gespeichert."));
    aktivieren(index, beginn);
    // Fortsetzen direkt nach der Quittung von Schritt 1: Vorbereitung noch zeigen
    if (index == 1 && mSchritte.size() > 1 && mSchritte[0].id == QStringLiteral("start.anlage") && !gesperrt())
        vorbereitungZeigen();
}

void DlgBraumodus::aktivieren(int index, const QDateTime &beginn)
{
    if (mSchritte.isEmpty())
        return;
    mAktuell = qBound(0, index, static_cast<int>(mSchritte.size()) - 1);
    const Brauablauf::Schritt &s = mSchritte[mAktuell];
    mBeginn = beginn.isValid() ? beginn : (s.hatTimer() ? Brauablauf::beginn(s, bh, sudId()) : QDateTime());
    if (!mBeginn.isValid())
        mBeginn = jetzt();
    mAlarmQuittiert = false;
    mStumm = false;
    mSollErreichtGemeldet = false;
    mLetzterTon = QDateTime();
    mPrognoseErledigt = false;
    mPrognose = QDateTime();
    mKarte = Karte();
    mKarteHinweis.clear();
    mEreignisSignatur.clear();
    naechsteKontrolleSetzen();
    // Nachguss-Temperatur beim Start des Laeuterns abfragen
    if (s.trigger == Brauablauf::Trigger::Nachguss && !gesperrt() &&
        !bh->modelMesswerte()->wert(sudId(), ModelMesswerte::SchrittNachguss, ModelMesswerte::GroesseTemperatur).isValid())
        karteZeigen(Brauablauf::Trigger::Nachguss, tr("Temperatur des Nachgusses:"));
    eingabenAufbauen();
    mLetzteNebenSignatur.clear();
    aktualisieren();
}

void DlgBraumodus::naechsteKontrolleSetzen()
{
    mNaechsteKontrolle = QDateTime();
    if (mSchritte.isEmpty())
        return;
    const Brauablauf::Schritt &s = mSchritte[mAktuell];
    const Brauablauf::Einstellungen e = einstellungen();
    if (s.trigger == Brauablauf::Trigger::Rast && e.kontrolleAbstand > 0.0)
    {
        // erste Kontrolle nach dem eingestellten Abstand, spaetestens 5 min nach Rastbeginn
        QDateTime t = mBeginn.addSecs(qRound64(qMin(5.0, e.kontrolleAbstand) * 60.0));
        const QList<int> zw = bh->modelMesswerte()->zwischenwerte(sudId(), s.kontrollSchritt);
        for (int r : zw)
        {
            const QDateTime z = bh->modelMesswerte()->data(r, ModelMesswerte::ColZeitstempel).toDateTime();
            if (z >= mBeginn)
                t = qMax(t, z.addSecs(qRound64(e.kontrolleAbstand * 60.0)));
        }
        const QDateTime ende = mBeginn.addSecs(qRound64(sollAktuell() * 60.0));
        // letzte Kontrolle 2 min vor Rastende
        if (t > ende.addSecs(-120))
            t = ende.addSecs(-120) > jetzt() ? ende.addSecs(-120) : QDateTime();
        mNaechsteKontrolle = t;
    }
    else if (s.trigger == Brauablauf::Trigger::Kuehlen)
    {
        mNaechsteKontrolle = mBeginn.addSecs(5 * 60);
        const QList<int> zw = bh->modelMesswerte()->zwischenwerte(sudId(), s.kontrollSchritt);
        if (!zw.isEmpty())
            mNaechsteKontrolle = qMax(mNaechsteKontrolle, bh->modelMesswerte()->data(zw.last(), ModelMesswerte::ColZeitstempel).toDateTime().addSecs(300));
    }
}

void DlgBraumodus::karteZeigen(Brauablauf::Trigger art, const QString &text)
{
    mKarte.aktiv = true;
    mKarte.art = art;
    mKarte.text = text;
    mEdKarte->clear();
    if (!mStumm)
        weckerKurz(true);
    QApplication::alert(this);
    anzeigeAktualisieren();
    mEdKarte->setFocus();
}

void DlgBraumodus::manuelleMessung()
{
    if (mSchritte.isEmpty() || gesperrt())
        return;
    const Brauablauf::Schritt &s = mSchritte[mAktuell];
    if (s.kontrollSchritt < 0)
        return;
    Brauablauf::Trigger art = s.trigger;
    if (art == Brauablauf::Trigger::Keiner || art == Brauablauf::Trigger::Nachguss)
        art = s.art == Brauablauf::Art::Aufheizen ? Brauablauf::Trigger::Aufheizen : Brauablauf::Trigger::Rast;
    mKarte.aktiv = true;
    mKarte.art = art;
    mKarte.text = s.trigger == Brauablauf::Trigger::Kuehlen ? tr("Temperatur der Würze:") : tr("Temperatur:");
    mEdKarte->clear();
    anzeigeAktualisieren();
    mEdKarte->setFocus();
}

void DlgBraumodus::messkarteSpaeter()
{
    mKarte.aktiv = false;
    mNaechsteKontrolle = jetzt().addSecs(120);
    if (mKarte.art == Brauablauf::Trigger::Aufheizen)
        mPrognoseErledigt = false;
    anzeigeAktualisieren();
}

void DlgBraumodus::messkarteOk()
{
    if (!mKarte.aktiv || mSchritte.isEmpty() || gesperrt())
        return;
    bool ok = false;
    double t = QLocale().toDouble(mEdKarte->text().trimmed(), &ok);
    if (!ok)
        t = QLocale::c().toDouble(mEdKarte->text().trimmed(), &ok);
    if (!ok)
    {
        mEdKarte->selectAll();
        return;
    }
    if (!Plausibel::bestaetigen(this, Plausibilitaet::temperaturHeiss(), t, mKarte.text.isEmpty() ? tr("Temperatur") : mKarte.text.chopped(1)))
    {
        mEdKarte->setFocus();
        mEdKarte->selectAll();
        return;
    }
    const Brauablauf::Schritt &s = mSchritte[mAktuell];
    const Brauablauf::Einstellungen e = einstellungen();
    const QDateTime now = jetzt();
    mKarteHinweis.clear();
    switch (mKarte.art)
    {
    case Brauablauf::Trigger::Nachguss:
        gUndoStack->push(new SetMesswertCommand(bh, sudRow(), ModelMesswerte::SchrittNachguss, ModelMesswerte::GroesseTemperatur, t,
                                                ModelMesswerte::MethodeThermometer, QString(), e.nachgussTemperatur));
        if (t < e.nachgussTemperatur - 5.0)
            mKarteHinweis = tr("Nachguss deutlich unter %1: eher langsam läutern.").arg(QLocale().toString(e.nachgussTemperatur, 'f', 0) + QStringLiteral(" °C"));
        break;
    case Brauablauf::Trigger::Aufheizen:
    {
        gUndoStack->push(new AddMesswertCommand(bh, sudId(), s.kontrollSchritt, t, ModelMesswerte::MethodeThermometer, now, tr("Aufheizen")));
        const double minuten = mBeginn.secsTo(now) / 60.0;
        if (s.starttemperatur >= 0.0 && minuten > 0.5 && t > s.starttemperatur)
        {
            const double rate = (t - s.starttemperatur) / minuten;
            const double rest = (s.zieltemperatur - t) / rate;
            mPrognose = rest > 0.0 ? now.addSecs(qRound64(rest * 60.0)) : now;
            mKarteHinweis = tr("Aufheizrate %1 K/min, Ziel ≈ %2").arg(QLocale().toString(rate, 'f', 2), uhrzeit(mPrognose));
        }
        mPrognoseErledigt = true;
        break;
    }
    case Brauablauf::Trigger::Rast:
    case Brauablauf::Trigger::Kuehlen:
    {
        gUndoStack->push(new AddMesswertCommand(bh, sudId(), s.kontrollSchritt, t, ModelMesswerte::MethodeThermometer, now, tr("Kontrolle")));
        if (mKarte.art == Brauablauf::Trigger::Rast && s.zieltemperatur > 0.0)
        {
            if (t < s.zieltemperatur - e.toleranz)
                mKarteHinweis = tr("Zu kalt (%1 K): kurz unter Rühren nachheizen.").arg(QLocale().toString(t - s.zieltemperatur, 'f', 1));
            else if (t > s.zieltemperatur + e.toleranz)
                mKarteHinweis = tr("Zu warm (+%1 K): Deckel ab, rühren, ggf. etwas kaltes Wasser.").arg(QLocale().toString(t - s.zieltemperatur, 'f', 1));
            else
                mKarteHinweis = tr("Temperatur im Soll.");
        }
        break;
    }
    default:
        break;
    }
    mKarte.aktiv = false;
    naechsteKontrolleSetzen();
    if (mKarte.art == Brauablauf::Trigger::Kuehlen)
        mNaechsteKontrolle = now.addSecs(300);
    anzeigeAktualisieren();
}

void DlgBraumodus::stummSchalten()
{
    mStumm = true;
    anzeigeAktualisieren();
}

void DlgBraumodus::eingabenAufbauen()
{
    QLayoutItem *item;
    while ((item = mEingabenLayout->takeAt(0)) != nullptr)
    {
        delete item->widget();
        delete item;
    }
    mEingabeFelder.clear();
    if (mSchritte.isEmpty())
        return;
    const Brauablauf::Schritt &s = mSchritte[mAktuell];
    ModelMesswerte *mw = bh->modelMesswerte();
    for (int i = 0; i < s.eingaben.size(); ++i)
    {
        const Brauablauf::Eingabe &ein = s.eingaben[i];
        QLabel *lbl = new QLabel(ein.text + QStringLiteral(":"), mEingabenWidget);
        lbl->setFont(schrift(12));
        mEingabenLayout->addWidget(lbl, i, 0);
        QLineEdit *ed = new QLineEdit(mEingabenWidget);
        ed->setFont(schrift(13));
        ed->setMaximumWidth(140);
        const bool hatSoll = ein.soll.isValid() && !ein.soll.isNull();
        if (hatSoll)
            ed->setPlaceholderText(QLocale().toString(ein.soll.toDouble(), 'f', ein.dezimalen));
        ed->setToolTip(hatSoll ? tr("Grau = Sollwert. Gespeichert wird nur ein eingetragener oder bestätigter Wert.") : QString());
        // bereits gemessener Wert (z. B. nach Zurueck oder aus dem Protokoll)
        QVariant w;
        if (!ein.zwischenwert)
        {
            w = mw->wert(sudId(), ein.schritt, ein.groesse);
        }
        else
        {
            const int zr = zwischenwertEingabeZeile(ein);
            if (zr >= 0)
                w = mw->data(zr, ModelMesswerte::ColWert);
        }
        if (w.isValid() && !w.isNull())
            ed->setText(QLocale().toString(w.toDouble(), 'f', ein.dezimalen + (ein.dezimalen > 0 ? 1 : 0)));
        ed->setEnabled(!gesperrt());
        mEingabenLayout->addWidget(ed, i, 1);
        mEingabenLayout->addWidget(new QLabel(ein.einheit, mEingabenWidget), i, 2);
        if (ein.hilfe != Brauablauf::HilfeKeine)
        {
            QToolButton *btn = new QToolButton(mEingabenWidget);
            btn->setText(QStringLiteral("..."));
            btn->setToolTip(ein.hilfe == Brauablauf::HilfeExtrakt ? tr("Messung mit Spindel/Refraktometer umrechnen") : tr("Volumen aus Füllhöhe berechnen"));
            btn->setEnabled(!gesperrt());
            connect(btn, &QToolButton::clicked, this, [this, i]() { hilfeGeklickt(i); });
            mEingabenLayout->addWidget(btn, i, 3);
        }
        mEingabeFelder.append(ed);
    }
    mEingabenLayout->setColumnStretch(4, 1);
    if (!mEingabeFelder.isEmpty() && !gesperrt())
        mEingabeFelder.first()->setFocus();
}

void DlgBraumodus::hilfeGeklickt(int i)
{
    if (mSchritte.isEmpty() || i >= mEingabeFelder.size())
        return;
    const Brauablauf::Eingabe &ein = mSchritte[mAktuell].eingaben[i];
    bool ok = false;
    QVariant w = eingabeWert(i, &ok);
    const double start = ok && w.isValid() ? w.toDouble() : (ein.soll.isValid() ? ein.soll.toDouble() : 0.0);
    if (ein.hilfe == Brauablauf::HilfeExtrakt)
    {
        DlgRestextrakt dlg(start, 0.0, -1, QDateTime(), this);
        if (dlg.exec() == QDialog::Accepted)
            mEingabeFelder[i]->setText(QLocale().toString(dlg.value(), 'f', 2));
    }
    else
    {
        double d = 0, h = 0;
        if (ein.hilfe == Brauablauf::HilfeVolumenSudpfanne && gSettings->isModuleEnabled(Settings::ModuleAusruestung))
        {
            d = mSud->getAnlageData(ModelAusruestung::ColSudpfanne_Durchmesser).toDouble();
            h = mSud->getAnlageData(ModelAusruestung::ColSudpfanne_Hoehe).toDouble();
        }
        DlgVolumen dlg(d, h, this);
        dlg.setValue(start);
        if (dlg.exec() == QDialog::Accepted)
            mEingabeFelder[i]->setText(QLocale().toString(dlg.value(), 'f', 2));
    }
}

QVariant DlgBraumodus::eingabeWert(int i, bool *ok) const
{
    *ok = true;
    const QString text = mEingabeFelder[i]->text().trimmed();
    if (text.isEmpty())
        return QVariant();
    double w = QLocale().toDouble(text, ok);
    if (!*ok)
        w = QLocale::c().toDouble(text, ok);
    return *ok ? QVariant(w) : QVariant();
}

int DlgBraumodus::zwischenwertEingabeZeile(const Brauablauf::Eingabe &ein) const
{
    ModelMesswerte *mw = bh->modelMesswerte();
    const QList<int> zw = mw->zwischenwerte(sudId(), ein.schritt);
    for (int i = zw.size() - 1; i >= 0; --i)
        if (mw->data(zw[i], ModelMesswerte::ColBemerkung).toString() == ein.bemerkung)
            return zw[i];
    return -1;
}

bool DlgBraumodus::nebenaufgabeErledigt(int k) const
{
    return bh->modelMesswerte()->zeile(sudId(), ModelMesswerte::SchrittNebenaufgabe + k, ModelMesswerte::GroesseBeginn) >= 0;
}

bool DlgBraumodus::quittieren()
{
    const Brauablauf::Schritt &s = mSchritte[mAktuell];
    const QDateTime now = jetzt();
    // Eingaben pruefen
    QList<QVariant> werte;
    QStringList leer, leerOhneSoll, ungueltig;
    for (int i = 0; i < s.eingaben.size() && i < mEingabeFelder.size(); ++i)
    {
        bool ok = false;
        const QVariant w = eingabeWert(i, &ok);
        if (!ok)
            ungueltig << s.eingaben[i].text;
        else if (!w.isValid() && !s.eingaben[i].text.contains(tr("optional")))
        {
            leer << s.eingaben[i].text;
            if (!s.eingaben[i].soll.isValid() || s.eingaben[i].soll.isNull())
                leerOhneSoll << s.eingaben[i].text;
        }
        werte.append(w);
    }
    if (!ungueltig.isEmpty())
    {
        QMessageBox::warning(this, tr("Braumodus"), tr("Keine gültige Zahl: %1").arg(ungueltig.join(QStringLiteral(", "))));
        return false;
    }
    // Plausibilitaet (ext-s18b): Rueckfrage bei ungewoehnlichen Werten, erstes Feld zum Korrigieren
    {
        QStringList unplausibel;
        int erstes = -1;
        const double vmax = Plausibel::maxVolumen(mSud);
        for (int i = 0; i < werte.size(); ++i)
        {
            if (!werte[i].isValid())
                continue;
            const Brauablauf::Eingabe &ein = s.eingaben[i];
            const QString z = Plausibilitaet::pruefe(Plausibilitaet::messwert(ein.schritt, ein.groesse, vmax), werte[i].toDouble(), ein.text, ein.soll);
            if (!z.isEmpty())
            {
                unplausibel << z;
                if (erstes < 0)
                    erstes = i;
            }
        }
        if (!Plausibel::bestaetigen(this, unplausibel))
        {
            mEingabeFelder[erstes]->setFocus();
            mEingabeFelder[erstes]->selectAll();
            return false;
        }
    }
    bool sollUebernehmen = false;
    if (!leer.isEmpty())
    {
        QMessageBox box(QMessageBox::Question, tr("Ohne Messwert weiter?"),
                        tr("Nicht eingetragen: %1.\n\nFehlende Werte bleiben im Protokoll leer (nie 0).").arg(leer.join(QStringLiteral(", "))) +
                        (leerOhneSoll.isEmpty() || leerOhneSoll.size() == leer.size() ? QString() :
                         QStringLiteral("\n") + tr("Ohne Sollwert, bleibt auch bei „Sollwerte übernehmen“ leer: %1.").arg(leerOhneSoll.join(QStringLiteral(", ")))),
                        QMessageBox::NoButton, this);
        QPushButton *ohne = box.addButton(tr("Ohne Wert weiter"), QMessageBox::AcceptRole);
        QPushButton *soll = leerOhneSoll.size() < leer.size() ? box.addButton(tr("Sollwerte übernehmen"), QMessageBox::AcceptRole) : nullptr;
        box.addButton(QMessageBox::Cancel);
        box.setDefaultButton(ohne);
        box.exec();
        if (box.clickedButton() == soll)
            sollUebernehmen = true;
        else if (box.clickedButton() != ohne)
            return false;
    }
    // Offene Nebenaufgaben, die vor dem naechsten Schritt erledigt sein muessen
    const int naechster = mAktuell + 1;
    QStringList offen;
    for (const Brauablauf::Nebenaufgabe &n : mNeben)
        if (n.bis == naechster && !nebenaufgabeErledigt(n.k))
            offen << n.text;
    if (!offen.isEmpty() && naechster < mSchritte.size())
    {
        if (QMessageBox::question(this, tr("Noch offen"), tr("Noch offen:\n• %1\n\nTrotzdem weiter?").arg(offen.join(QStringLiteral("\n• "))),
                                  QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes)
            return false;
    }

    gUndoStack->beginMacro(tr("Braumodus: %1").arg(s.titel));
    for (int i = 0; i < s.eingaben.size() && i < werte.size(); ++i)
    {
        const Brauablauf::Eingabe &ein = s.eingaben[i];
        QVariant w = werte[i];
        if (!w.isValid() && sollUebernehmen && ein.soll.isValid() && !ein.soll.isNull())
            w = ein.soll.toDouble();
        if (!w.isValid())
            continue;
        if (ein.zwischenwert)
        {
            // nach "Zurueck" den bei der Quittung eingetragenen Wert ersetzen statt einen zweiten anzuhaengen
            const int zr = zwischenwertEingabeZeile(ein);
            if (zr < 0)
                gUndoStack->push(new AddMesswertCommand(bh, sudId(), ein.schritt, w.toDouble(), ein.methode, now, ein.bemerkung));
            else if (std::fabs(bh->modelMesswerte()->data(zr, ModelMesswerte::ColWert).toDouble() - w.toDouble()) > 1e-9)
                gUndoStack->push(new SetModelDataCommand(bh->modelMesswerte(), zr, ModelMesswerte::ColWert, w.toDouble()));
        }
        else
        {
            const QVariant alt = bh->modelMesswerte()->wert(sudId(), ein.schritt, ein.groesse);
            if (!alt.isValid() || std::fabs(alt.toDouble() - w.toDouble()) > 1e-9)
                gUndoStack->push(new SetMesswertCommand(bh, sudRow(), ein.schritt, ein.groesse, w, ein.methode, QString(),
                                                        ein.soll.isValid() && !ein.soll.isNull() ? ein.soll : QVariant()));
        }
    }
    if (s.quittungSchritt >= 0)
        gUndoStack->push(new SetMesswertCommand(bh, sudRow(), s.quittungSchritt, ModelMesswerte::GroesseBeginn, ModelMesswerte::zeitWert(now),
                                                ModelMesswerte::MethodeUhr));
    if (s.dauerSchritt >= 0 && s.hatTimer())
    {
        const double dauer = qMax(0, qRound(mBeginn.secsTo(now) / 60.0));
        gUndoStack->push(new SetMesswertCommand(bh, sudRow(), s.dauerSchritt, s.dauerGroesse, dauer, ModelMesswerte::MethodeUhr, QString(),
                                                s.solldauer > 0.0 ? QVariant(s.solldauer) : QVariant()));
    }
    // Zugabe waehrend des Schritts (Farbmalz in der Laeuterruhe): Kontaktzeit bis jetzt als Rastdauer der Maischplan-Zeile
    if (s.zugabeSchritt >= 0)
    {
        const int zr = bh->modelMesswerte()->zeile(sudId(), s.zugabeSchritt, ModelMesswerte::GroesseBeginn);
        if (zr >= 0)
        {
            const QDateTime zb = ModelMesswerte::wertZeit(bh->modelMesswerte()->data(zr, ModelMesswerte::ColWert));
            if (zb.isValid())
                gUndoStack->push(new SetMesswertCommand(bh, sudRow(), s.zugabeSchritt, ModelMesswerte::GroesseDauerRast,
                                                        qMax(0, qRound(zb.secsTo(now) / 60.0)), ModelMesswerte::MethodeUhr, QString(),
                                                        s.solldauer - s.zugabeNach));
        }
    }
    if (naechster < mSchritte.size() && mSchritte[naechster].hatTimer())
    {
        const Brauablauf::Schritt &n = mSchritte[naechster];
        gUndoStack->push(new SetMesswertCommand(bh, sudRow(), n.beginnSchritt, n.beginnGroesse, ModelMesswerte::zeitWert(now), ModelMesswerte::MethodeUhr));
    }
    gUndoStack->endMacro();
    return true;
}

void DlgBraumodus::speichern()
{
    if (!autoSpeichern())
        return;
    QAction *action = parentWidget() ? parentWidget()->findChild<QAction*>(QStringLiteral("actionSpeichern")) : nullptr;
    if (action && action->isEnabled())
    {
        action->trigger();
        if (!bh->isDirty())
            mGespeichert = jetzt();
    }
}

void DlgBraumodus::hauptknopf()
{
    if (mSchritte.isEmpty() || gesperrt())
        return;
    if (mKarte.aktiv && !mEdKarte->text().trimmed().isEmpty())
        messkarteOk();
    const Brauablauf::Schritt s = mSchritte[mAktuell];
    if (!quittieren())
        return;
    if (s.abschluss)
    {
        speichern();
        QPushButton *btn = parentWidget() ? parentWidget()->findChild<QPushButton*>(QStringLiteral("btnSudGebraut")) : nullptr;
        if (btn && btn->isEnabled())
            btn->click();
        speichern();
        aktualisieren();
        return;
    }
    const QDateTime now = jetzt();
    aktivieren(mAktuell + 1, mSchritte[qMin(mAktuell + 1, static_cast<int>(mSchritte.size()) - 1)].hatTimer() ? now : QDateTime());
    heizVorschlagAnwenden();
    speichern();
    anzeigeAktualisieren();
    if (s.id == QStringLiteral("start.anlage"))
        vorbereitungZeigen();
}

void DlgBraumodus::zurueck()
{
    if (mSchritte.isEmpty() || gesperrt() || mAktuell == 0)
        return;
    const Brauablauf::Schritt &s = mSchritte[mAktuell];
    const Brauablauf::Schritt &v = mSchritte[mAktuell - 1];
    gUndoStack->beginMacro(tr("Braumodus: zurück zu %1").arg(v.titel));
    if (s.hatTimer() && bh->modelMesswerte()->zeile(sudId(), s.beginnSchritt, s.beginnGroesse) >= 0)
        gUndoStack->push(new SetMesswertCommand(bh, sudRow(), s.beginnSchritt, s.beginnGroesse, QVariant(), 0));
    if (v.dauerSchritt >= 0 && bh->modelMesswerte()->zeile(sudId(), v.dauerSchritt, v.dauerGroesse) >= 0)
        gUndoStack->push(new SetMesswertCommand(bh, sudRow(), v.dauerSchritt, v.dauerGroesse, QVariant(), 0));
    if (v.quittungSchritt >= 0 && bh->modelMesswerte()->zeile(sudId(), v.quittungSchritt, ModelMesswerte::GroesseBeginn) >= 0)
        gUndoStack->push(new SetMesswertCommand(bh, sudRow(), v.quittungSchritt, ModelMesswerte::GroesseBeginn, QVariant(), 0));
    gUndoStack->endMacro();
    mUebersprungen.remove(mAktuell - 1);
    aktivieren(mAktuell - 1, QDateTime());
}

void DlgBraumodus::ueberspringen()
{
    if (mSchritte.isEmpty() || gesperrt() || mAktuell >= mSchritte.size() - 1)
        return;
    mUebersprungen.insert(mAktuell);
    const int naechster = mAktuell + 1;
    const QDateTime now = jetzt();
    if (mSchritte[naechster].hatTimer())
    {
        const Brauablauf::Schritt &n = mSchritte[naechster];
        gUndoStack->push(new SetMesswertCommand(bh, sudRow(), n.beginnSchritt, n.beginnGroesse, ModelMesswerte::zeitWert(now), ModelMesswerte::MethodeUhr));
    }
    const bool vonAnlage = mSchritte[mAktuell].id == QStringLiteral("start.anlage");
    aktivieren(naechster, now);
    speichern();
    if (vonAnlage)
        vorbereitungZeigen();
}

void DlgBraumodus::aktualisieren()
{
    if (!mSud || !mSud->isLoaded())
    {
        mSchritte.clear();
        anzeigeAktualisieren();
        return;
    }
    if (mSudIdGestartet != sudId())
    {
        starten();
        return;
    }
    const int anzahl = mSchritte.size();
    mSchritte = Brauablauf::erzeugen(bh, sudRow(), einstellungen());
    if (mSchritte.size() != anzahl)
        mAktuell = qMin(mAktuell, static_cast<int>(mSchritte.size()) - 1);
    if (mSchritte.isEmpty())
    {
        anzeigeAktualisieren();
        return;
    }
    mPlan = Brauablauf::zeitplan(mSchritte, bh, sudId(), mAktuell, mBeginn, jetzt());
    mNeben = Brauablauf::nebenaufgaben(mSchritte, mPlan, bh, sudRow(), einstellungen());
    mEreignisse = Brauablauf::ereignisse(mSchritte, mPlan, mNeben, bh, sudRow());
    nebenaufgabenAufbauen();
    if (mMenu->isVisible())
        menuAufbauen();
    heizAnzeigen();
    anzeigeAktualisieren();
}

void DlgBraumodus::nebenaufgabenAufbauen()
{
    // Aufgaben des aktiven Fensters und offene Aufgaben frueherer Fenster, deren Frist noch nicht vorbei ist
    QList<Brauablauf::Nebenaufgabe> liste;
    for (const Brauablauf::Nebenaufgabe &n : mNeben)
    {
        const bool erledigt = nebenaufgabeErledigt(n.k);
        if (n.fenster == mAktuell || (n.fenster < mAktuell && n.bis >= mAktuell && !erledigt))
            liste.append(n);
    }
    QString signatur;
    for (const auto &n : liste)
        signatur += QStringLiteral("%1:%2:%3;").arg(n.k).arg(nebenaufgabeErledigt(n.k)).arg(n.text);
    signatur += QString::number(mAktuell) + (gesperrt() ? QStringLiteral("g") : QString());
    if (signatur == mLetzteNebenSignatur)
        return;
    mLetzteNebenSignatur = signatur;
    QLayoutItem *item;
    while ((item = mNebenLayout->takeAt(0)) != nullptr)
    {
        if (item->layout())
        {
            QLayoutItem *sub;
            while ((sub = item->layout()->takeAt(0)) != nullptr)
            {
                delete sub->widget();
                delete sub;
            }
        }
        delete item->widget();
        delete item;
    }
    double summe = 0.0;
    for (const Brauablauf::Nebenaufgabe &n : liste)
    {
        const bool erledigt = nebenaufgabeErledigt(n.k);
        // zeitgebundene Aufgaben (Aufheizen) laufen nebenher und zaehlen nicht als Arbeitszeit
        if (!erledigt && !n.zeitgebunden)
            summe += n.dauer;
        QString text = n.text;
        if (n.zeitgebunden)
            text += QStringLiteral("  ⏰ ") + tr("ab %1").arg(uhrzeit(n.faellig));
        else
            text += QStringLiteral("  (%1 min)").arg(n.dauer, 0, 'f', 0);
        if (n.knapp)
            text += QStringLiteral("  – ") + tr("knapp, jetzt beginnen");
        QHBoxLayout *zeile = new QHBoxLayout();
        QCheckBox *cb = new QCheckBox(text, mNebenWidget);
        cb->setFont(schrift(12));
        cb->setChecked(erledigt);
        cb->setEnabled(!gesperrt());
        const int k = n.k;
        connect(cb, &QCheckBox::toggled, this, [this, k](bool an) {
            gUndoStack->push(new SetMesswertCommand(bh, sudRow(), ModelMesswerte::SchrittNebenaufgabe + k, ModelMesswerte::GroesseBeginn,
                                                    an ? QVariant(ModelMesswerte::zeitWert(jetzt())) : QVariant(), ModelMesswerte::MethodeUhr));
        });
        zeile->addWidget(cb);
        // Was genau? Liste zum Abwiegen (Hopfen mit Stueckelung)
        if (k == 1 || k == 2 || k == 10)
        {
            QPushButton *btn = new QPushButton(k == 2 ? tr("Liste / Stückelung…") : tr("Liste…"), mNebenWidget);
            btn->setAutoDefault(false);
            btn->setToolTip(k == 2 ? tr("Was abzuwiegen ist; Hopfen-Stückelung bei Resthopfen mit anderem Alpha") : tr("Was abzuwiegen bzw. bereitzustellen ist"));
            connect(btn, &QPushButton::clicked, this, [this, k]() { abwiegen(k); });
            zeile->addWidget(btn);
        }
        zeile->addStretch(1);
        mNebenLayout->addLayout(zeile);
    }
    mNebenSumme = liste.isEmpty() ? -1.0 : summe;
    nebenKopfAktualisieren();
}

void DlgBraumodus::abwiegen(int k)
{
    if (mSchritte.isEmpty())
        return;
    const int code = ModelMesswerte::SchrittNebenaufgabe + k;
    if (k == 2)
    {
        if (mHopfenSudId != sudId())
        {
            mHopfenStand.clear();
            mHopfenSudId = sudId();
        }
        DlgHopfenAbwiegen dlg(bh, sudRow(), mHopfenStand, mHopfenAusgleich, this);
        const int ret = dlg.exec();
        mHopfenStand = dlg.stand();
        mHopfenAusgleich = dlg.ausgleich();
        if (ret == QDialog::Accepted && !gesperrt())
        {
            gUndoStack->push(new SetMesswertCommand(bh, sudRow(), code, ModelMesswerte::GroesseBeginn, ModelMesswerte::zeitWert(jetzt()),
                                                    ModelMesswerte::MethodeUhr, dlg.zusammenfassung()));
            speichern();
        }
        return;
    }
    const QString liste = Brauablauf::abwiegeliste(bh, sudRow(), k);
    QMessageBox box(QMessageBox::NoIcon, Brauablauf::nebenaufgabeText(k), liste.isEmpty() ? tr("Keine Einträge im Rezept.") : liste,
                    QMessageBox::NoButton, this);
    QPushButton *erledigt = box.addButton(tr("Erledigt – abhaken"), QMessageBox::AcceptRole);
    box.addButton(tr("Schließen"), QMessageBox::RejectRole);
    box.exec();
    if (box.clickedButton() == erledigt && !gesperrt() && !nebenaufgabeErledigt(k))
    {
        gUndoStack->push(new SetMesswertCommand(bh, sudRow(), code, ModelMesswerte::GroesseBeginn, ModelMesswerte::zeitWert(jetzt()),
                                                ModelMesswerte::MethodeUhr));
        speichern();
    }
}

bool DlgBraumodus::protokollLoeschen()
{
    if (!mSud || gesperrt())
        return false;
    ModelMesswerte *mw = bh->modelMesswerte();
    const QVariant id = sudId();
    // alle Eintraege des Suds ausser Abfuellen (gehoert nicht zum Brautag)
    struct Eintrag { int schritt; int groesse; QDateTime zeit; };
    QList<Eintrag> liste;
    for (int r = 0; r < mw->rowCount(); ++r)
    {
        if (mw->data(r, ModelMesswerte::ColSudID) != id || mw->data(r, ModelMesswerte::ColDeleted).toBool())
            continue;
        const int schritt = mw->data(r, ModelMesswerte::ColSchritt).toInt();
        if (schritt == ModelMesswerte::SchrittAbfuellen)
            continue;
        liste.append({schritt, mw->data(r, ModelMesswerte::ColGroesse).toInt(), mw->data(r, ModelMesswerte::ColZeitstempel).toDateTime()});
    }
    if (liste.isEmpty())
        return true;
    if (QMessageBox::warning(this, tr("Protokoll löschen?"),
                             tr("Alle Einträge dieses Suds im Brauprotokoll (%1) werden gelöscht "
                                "(Messwerte, Zeiten, erledigte Nebenaufgaben und Gaben). "
                                "Die Ist-Werte des Suds gehen auf die Vorbelegung zurück.\n\n"
                                "Rückgängig (Strg+Z im Hauptfenster) ist möglich, bis der nächste Schritt quittiert wird – dann speichert der Braumodus automatisch.")
                                 .arg(liste.size()),
                             QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return false;
    gUndoStack->beginMacro(tr("Braumodus: Protokoll löschen"));
    for (const Eintrag &e : liste)
    {
        if (e.groesse == ModelMesswerte::GroesseZwischenwert)
            gUndoStack->push(new RemoveMesswertCommand(bh, id, e.schritt, e.zeit));
        else
            gUndoStack->push(new SetMesswertCommand(bh, sudRow(), e.schritt, e.groesse, QVariant(), 0));
    }
    gUndoStack->endMacro();
    mHopfenStand.clear();
    mUebersprungen.clear();
    // bewusst nicht sofort speichern: Speichern leert den Undo-Stack. Gespeichert wird mit der
    // naechsten Quittung; bis dahin ist Rueckgaengig (Strg+Z) bzw. Verwerfen moeglich.
    return true;
}

void DlgBraumodus::neuBeginnen()
{
    if (mSchritte.isEmpty() || gesperrt())
        return;
    if (!protokollLoeschen())
        return;
    if (mMenu->isVisible())
        mBtnMenu->click();
    aktivieren(0, QDateTime());
}

void DlgBraumodus::vorbereitungZeigen()
{
    if (!mSud || !mSud->isLoaded() || mSchritte.isEmpty())
        return;
    // ext-s20: nur noch beim Start nach Schritt 1; die Anlage wurde dort festgelegt
    DlgBrauvorbereitung dlg(mSud, mSchritte, einstellungen(), gesperrt(), false, this);
    if (isFullScreen() || isMaximized())
        dlg.setWindowState(Qt::WindowMaximized);
    dlg.exec();
    if (dlg.anlageGeaendert())
    {
        mSchritte = Brauablauf::erzeugen(bh, sudRow(), einstellungen());
        if (mSchritte.isEmpty())
        {
            anzeigeAktualisieren();
            return;
        }
        aktivieren(0, QDateTime());
    }
    else
    {
        mLetzteNebenSignatur.clear();
        aktualisieren();
    }
}

void DlgBraumodus::nebenKopfAktualisieren()
{
    if (mNebenSumme < 0.0 || mSchritte.isEmpty())
    {
        mLblNebenKopf->clear();
        return;
    }
    const Brauablauf::Schritt &s = mSchritte[mAktuell];
    const double soll = s.solldauer > 0.0 ? sollAktuell() : s.planDauer();
    const qint64 rest = soll > 0.0 ? qMax<qint64>(0, jetzt().secsTo(mBeginn.addSecs(qRound64(soll * 60.0)))) : 0;
    mLblNebenKopf->setText(s.fenster ? tr("Nebenher erledigen (%1 min offen, %2 min Restzeit):").arg(mNebenSumme, 0, 'f', 0).arg(rest / 60)
                                     : tr("Nebenher erledigen (%1 min offen):").arg(mNebenSumme, 0, 'f', 0));
}

void DlgBraumodus::menuAufbauen()
{
    mTree->clear();
    if (mSchritte.isEmpty())
        return;
    const int filter = mFilter->checkedId();
    ModelMesswerte *mw = bh->modelMesswerte();
    QTreeWidgetItem *phaseItem = nullptr;
    Brauablauf::Phase phase = Brauablauf::Phase::Abschluss;
    bool ersteGruppe = true;
    for (int i = 0; i < mSchritte.size(); ++i)
    {
        const Brauablauf::Schritt &s = mSchritte[i];
        const bool erledigt = i < mAktuell;
        if ((filter == 0 && i > mAktuell) || (filter == 1 && i < mAktuell))
            continue;
        if (ersteGruppe || s.phase != phase)
        {
            phaseItem = new QTreeWidgetItem(mTree);
            phaseItem->setText(1, Brauablauf::phaseText(s.phase));
            phaseItem->setFont(1, schrift(11, true));
            phaseItem->setText(2, (i >= mAktuell && i < mPlan.size()) ? QStringLiteral("≈ ") + uhrzeit(mPlan[i]) : QString());
            phaseItem->setExpanded(true);
            phase = s.phase;
            ersteGruppe = false;
        }
        QTreeWidgetItem *it = new QTreeWidgetItem(phaseItem);
        it->setData(0, Qt::UserRole, i);
        QString status = i == mAktuell ? QStringLiteral("●") : (mUebersprungen.contains(i) ? QStringLiteral("⤼") : (erledigt ? QStringLiteral("✓") : QStringLiteral("○")));
        it->setText(0, status);
        it->setText(1, s.titel);
        const QDateTime b = Brauablauf::beginn(s, bh, sudId());
        it->setText(2, erledigt ? (b.isValid() ? uhrzeit(b) : QString()) : (i < mPlan.size() ? QStringLiteral("≈ ") + uhrzeit(mPlan[i]) : QString()));
        QStringList werte;
        if (s.dauerSchritt >= 0)
        {
            const QVariant d = mw->wert(sudId(), s.dauerSchritt, s.dauerGroesse);
            if (d.isValid())
                werte << tr("%1'/%2'").arg(d.toInt()).arg(qRound(s.planDauer()));
            else if (!erledigt && s.planDauer() > 0.0)
                werte << tr("%1'").arg(qRound(s.planDauer()));
        }
        for (const Brauablauf::Eingabe &ein : s.eingaben)
        {
            if (ein.zwischenwert)
                continue;
            const QVariant w = mw->wert(sudId(), ein.schritt, ein.groesse);
            if (w.isValid())
                werte << QLocale().toString(w.toDouble(), 'f', ein.dezimalen) + QStringLiteral(" ") + ein.einheit;
        }
        if (s.kontrollSchritt >= 0)
        {
            QStringList zw;
            for (int r : mw->zwischenwerte(sudId(), s.kontrollSchritt))
            {
                const QDateTime z = mw->data(r, ModelMesswerte::ColZeitstempel).toDateTime();
                if (b.isValid() && z < b)
                    continue;
                zw << uhrzeit(z) + QStringLiteral(" ") + QLocale().toString(mw->data(r, ModelMesswerte::ColWert).toDouble(), 'f', 1);
            }
            if (!zw.isEmpty())
                werte << QStringLiteral("[") + zw.join(QStringLiteral(" · ")) + QStringLiteral("]");
        }
        it->setText(3, werte.join(QStringLiteral(" · ")));
        if (i == mAktuell)
            for (int c = 0; c < 4; ++c)
                it->setFont(c, schrift(10, true));
        for (const Brauablauf::Nebenaufgabe &n : mNeben)
        {
            if (n.fenster != i)
                continue;
            QTreeWidgetItem *ni = new QTreeWidgetItem(it);
            ni->setText(0, nebenaufgabeErledigt(n.k) ? QStringLiteral("☑") : QStringLiteral("☐"));
            ni->setText(1, n.text);
            ni->setText(2, n.zeitgebunden ? tr("ab %1").arg(uhrzeit(n.faellig)) : QString());
            it->setExpanded(i >= mAktuell);
        }
    }
}

void DlgBraumodus::historieAufbauen()
{
    if (!mHistorie)
        return;

    // Zwischenmessungen des aktiven Schritts (ueber den Knoepfen)
    if (mLblZwischen)
    {
        QStringList teile;
        if (!mSchritte.isEmpty() && mBeginn.isValid())
        {
            const Brauablauf::Schritt &s = mSchritte[mAktuell];
            if (s.kontrollSchritt >= 0)
            {
                ModelMesswerte *mw = bh->modelMesswerte();
                const double tol = einstellungen().toleranz;
                for (int r : mw->zwischenwerte(sudId(), s.kontrollSchritt))
                {
                    const QDateTime z = mw->data(r, ModelMesswerte::ColZeitstempel).toDateTime();
                    if (z.addSecs(1) < mBeginn)
                        continue;
                    const double w = mw->data(r, ModelMesswerte::ColWert).toDouble();
                    QString t = QLocale().toString(w, 'f', 1) + QStringLiteral(" °C");
                    if (s.trigger == Brauablauf::Trigger::Rast && s.zieltemperatur > 0.0)
                    {
                        if (w > s.zieltemperatur + tol)
                            t = QStringLiteral("<span style='color:#d00000;'>") + t + QStringLiteral("</span>");
                        else if (w < s.zieltemperatur - tol)
                            t = QStringLiteral("<span style='color:#0050d0;'>") + t + QStringLiteral("</span>");
                    }
                    teile << QStringLiteral("%1&nbsp;<b>%2</b>").arg(uhrzeit(z), t);
                }
            }
        }
        if (teile.isEmpty())
        {
            mLblZwischen->hide();
        }
        else
        {
            mLblZwischen->setText(tr("Messungen in diesem Schritt:") + QStringLiteral("&nbsp;&nbsp; ") +
                                  teile.join(QStringLiteral("&nbsp;&nbsp;·&nbsp;&nbsp; ")));
            mLblZwischen->show();
        }
    }

    if (!mHistorieBox || !mHistorieBox->isVisible())
        return;
    struct Eintrag { QDateTime zeit; QString was; QString wert; };
    QList<Eintrag> liste;
    if (!mSchritte.isEmpty())
    {
        ModelMesswerte *mw = bh->modelMesswerte();
        QSet<int> gesehen;
        auto zahl = [](double w, int dez) { return QLocale().toString(w, 'f', dez); };
        // rueckwaerts: Zwischenwerte gehoeren zum spaetesten Schritt, in dem sie gemessen wurden
        for (int i = qMin(mAktuell, static_cast<int>(mSchritte.size()) - 1); i >= 0; --i)
        {
            const Brauablauf::Schritt &s = mSchritte[i];
            for (const Brauablauf::Eingabe &ein : s.eingaben)
            {
                if (ein.zwischenwert)
                {
                    const int zr = zwischenwertEingabeZeile(ein);
                    if (zr >= 0 && !gesehen.contains(zr))
                    {
                        gesehen.insert(zr);
                        liste.append({mw->data(zr, ModelMesswerte::ColZeitstempel).toDateTime(), s.titel + QStringLiteral(": ") + ein.text,
                                      zahl(mw->data(zr, ModelMesswerte::ColWert).toDouble(), ein.dezimalen) + QStringLiteral(" ") + ein.einheit});
                    }
                    continue;
                }
                const int r = mw->zeile(sudId(), ein.schritt, ein.groesse);
                if (r < 0 || gesehen.contains(r) || mw->data(r, ModelMesswerte::ColWert).isNull())
                    continue;
                gesehen.insert(r);
                liste.append({mw->data(r, ModelMesswerte::ColZeitstempel).toDateTime(), ein.text,
                              zahl(mw->data(r, ModelMesswerte::ColWert).toDouble(), ein.dezimalen) + QStringLiteral(" ") + ein.einheit});
            }
            if (s.trigger == Brauablauf::Trigger::Nachguss)
            {
                const int r = mw->zeile(sudId(), ModelMesswerte::SchrittNachguss, ModelMesswerte::GroesseTemperatur);
                if (r >= 0 && !gesehen.contains(r) && !mw->data(r, ModelMesswerte::ColWert).isNull())
                {
                    gesehen.insert(r);
                    liste.append({mw->data(r, ModelMesswerte::ColZeitstempel).toDateTime(), tr("Nachguss-Temperatur"),
                                  zahl(mw->data(r, ModelMesswerte::ColWert).toDouble(), 1) + QStringLiteral(" °C")});
                }
            }
            if (s.kontrollSchritt >= 0)
            {
                const QDateTime b = Brauablauf::beginn(s, bh, sudId());
                for (int r : mw->zwischenwerte(sudId(), s.kontrollSchritt))
                {
                    if (gesehen.contains(r))
                        continue;
                    const QDateTime z = mw->data(r, ModelMesswerte::ColZeitstempel).toDateTime();
                    if (b.isValid() && z < b)
                        continue;
                    gesehen.insert(r);
                    const QString bem = mw->data(r, ModelMesswerte::ColBemerkung).toString();
                    liste.append({z, s.titel + (bem.isEmpty() ? QString() : QStringLiteral(" (") + bem + QStringLiteral(")")),
                                  zahl(mw->data(r, ModelMesswerte::ColWert).toDouble(), 1) + QStringLiteral(" °C")});
                }
            }
        }
        std::stable_sort(liste.begin(), liste.end(), [](const Eintrag &a, const Eintrag &b) { return a.zeit > b.zeit; });
    }
    QString sig;
    for (const Eintrag &e : liste)
        sig += e.zeit.toString(Qt::ISODate) + e.was + e.wert + QLatin1Char('|');
    if (sig == mHistorieSignatur)
        return;
    mHistorieSignatur = sig;
    mHistorie->clear();
    for (const Eintrag &e : liste)
    {
        QTreeWidgetItem *it = new QTreeWidgetItem(mHistorie);
        it->setText(0, e.zeit.isValid() ? uhrzeit(e.zeit) : QString());
        it->setText(1, e.was);
        it->setToolTip(1, e.was);
        it->setText(2, e.wert);
        it->setTextAlignment(2, Qt::AlignRight | Qt::AlignVCenter);
    }
}

void DlgBraumodus::menuGeklickt(QTreeWidgetItem *item, int)
{
    if (!item || gesperrt())
        return;
    bool ok = false;
    const int i = item->data(0, Qt::UserRole).toInt(&ok);
    if (!ok || i == mAktuell)
        return;
    if (i < mAktuell)
    {
        QAction *action = parentWidget() ? parentWidget()->findChild<QAction*>(QStringLiteral("actionBrauprotokoll")) : nullptr;
        if (action)
            action->trigger();
        return;
    }
    if (QMessageBox::question(this, tr("Hierhin springen?"),
                              tr("Zu „%1“ springen? Die Schritte dazwischen werden übersprungen (nichts wird protokolliert).").arg(mSchritte[i].titel),
                              QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes)
        return;
    for (int j = mAktuell; j < i; ++j)
        mUebersprungen.insert(j);
    const QDateTime now = jetzt();
    if (mSchritte[i].hatTimer())
        gUndoStack->push(new SetMesswertCommand(bh, sudRow(), mSchritte[i].beginnSchritt, mSchritte[i].beginnGroesse,
                                                ModelMesswerte::zeitWert(now), ModelMesswerte::MethodeUhr));
    mBtnMenu->click();
    aktivieren(i, now);
}

void DlgBraumodus::tick()
{
    if (mSchritte.isEmpty() || !isVisible())
        return;
    const Brauablauf::Schritt &s = mSchritte[mAktuell];
    const QDateTime now = jetzt();
    if (!gesperrt() && !mKarte.aktiv)
    {
        if (mNaechsteKontrolle.isValid() && now >= mNaechsteKontrolle)
        {
            mNaechsteKontrolle = QDateTime();
            karteZeigen(s.trigger, s.trigger == Brauablauf::Trigger::Kuehlen ? tr("Temperatur der Würze:") : tr("Temperatur kontrollieren:"));
        }
        else if (s.trigger == Brauablauf::Trigger::Aufheizen && !mPrognoseErledigt && s.solldauer >= 5.0 &&
                 mBeginn.secsTo(now) >= qRound64(0.8 * s.solldauer * 60.0))
        {
            mPrognoseErledigt = true;
            karteZeigen(Brauablauf::Trigger::Aufheizen, tr("Temperatur jetzt?"));
        }
    }
    // Zeitplan alle 30 s nachfuehren (Uhrzeiten wandern mit)
    if (++mTicks % 30 == 0)
    {
        mPlan = Brauablauf::zeitplan(mSchritte, bh, sudId(), mAktuell, mBeginn, now);
        mNeben = Brauablauf::nebenaufgaben(mSchritte, mPlan, bh, sudRow(), einstellungen());
        mEreignisse = Brauablauf::ereignisse(mSchritte, mPlan, mNeben, bh, sudRow());
        nebenaufgabenAufbauen();
    }
    standbySperren(!gesperrt());
    anzeigeAktualisieren();
}

void DlgBraumodus::anzeigeAktualisieren()
{
    const bool leer = mSchritte.isEmpty();
    const bool sperre = gesperrt();
    mBtnHaupt->setEnabled(!leer && !sperre);
    mBtnZurueck->setEnabled(!leer && !sperre && mAktuell > 0);
    mBtnUeberspringen->setEnabled(!leer && !sperre && mAktuell < mSchritte.size() - 1);
    mBtnEinstellungen->setEnabled(true);
    if (leer)
    {
        mLblSud->setText(tr("Kein Sud geladen"));
        mLblTitel->clear();
        mLblPhase->clear();
        mLblTimer->clear();
        mLblTimerInfo->clear();
        mLblAnweisung->clear();
        mLblHinweis->clear();
        mLblGesperrt->clear();
        mKarteFrame->hide();
        mBtnStumm->hide();
        mBtnMessen->hide();
        return;
    }
    const Brauablauf::Schritt &s = mSchritte[mAktuell];
    const QDateTime now = jetzt();
    mLblGesperrt->setText(sperre ? tr("Der Sud ist nicht im Status „Rezept“. Der Braumodus zeigt den Ablauf nur an.") : QString());
    mLblGesperrt->setVisible(sperre);
    mLblPhase->setText(QStringLiteral("%1 · %2").arg(Brauablauf::phaseText(s.phase).toUpper(), tr("Schritt %1 von %2").arg(mAktuell + 1).arg(mSchritte.size())));
    mLblTitel->setText(s.titel);
    mLblAnweisung->setText(s.anweisung);
    mLblHinweis->setText(s.hinweis);
    mLblHinweis->setVisible(!s.hinweis.isEmpty());
    anlageLeisteAktualisieren();
    hefeLeisteAktualisieren();
    mBtnHaupt->setText(s.knopf + (s.abschluss ? QString() : QStringLiteral("  ▶")));
    // Enter loest den Hauptknopf nicht in Countdown-Schritten aus (auch nicht, wenn er den Fokus hat)
    const bool enterErlaubt = s.art != Brauablauf::Art::Countdown;
    if (mBtnHaupt->isDefault() != enterErlaubt)
    {
        mBtnHaupt->setAutoDefault(enterErlaubt);
        mBtnHaupt->setDefault(enterErlaubt);
    }

    // Sollwerte (nur bei Aenderung neu aufbauen)
    QString sollSignatur = s.id;
    for (const Brauablauf::Soll &x : s.soll)
        sollSignatur += x.text + x.wert;
    if (sollSignatur != mSollSignatur)
    {
    mSollSignatur = sollSignatur;
    QLayoutItem *item;
    while ((item = mSollLayout->takeAt(0)) != nullptr)
    {
        delete item->widget();
        delete item;
    }
    QLabel *kopf = new QLabel(tr("SOLL"), mSollFrame);
    kopf->setFont(schrift(10, true));
    mSollLayout->addWidget(kopf, 0, 0, 1, 2);
    for (int i = 0; i < s.soll.size(); ++i)
    {
        QLabel *t = new QLabel(s.soll[i].text, mSollFrame);
        t->setFont(schrift(13));
        QLabel *w = new QLabel(s.soll[i].wert, mSollFrame);
        w->setFont(schrift(15, true));
        w->setWordWrap(true);
        mSollLayout->addWidget(t, i + 1, 0);
        mSollLayout->addWidget(w, i + 1, 1);
    }
    }
    mSollFrame->setVisible(!s.soll.isEmpty());

    // Timer
    bool alarm = false;
    QString timerInfo;
    QString farbe;
    if (s.hatTimer() && mBeginn.isValid())
    {
        const qint64 lauf = mBeginn.secsTo(now);
        const double ext = Brauablauf::verlaengerung(s, bh, sudId());
        const qint64 soll = qRound64((s.solldauer + ext) * 60.0);
        const QDateTime ende = mBeginn.addSecs(soll);
        if (s.art == Brauablauf::Art::Countdown && soll > 0)
        {
            const qint64 rest = soll - lauf;
            if (rest >= 0)
            {
                mLblTimer->setText(dauerText(rest));
                timerInfo = tr("Restzeit · Ende %1").arg(uhrzeit(ende));
                if (ext > 0.0)
                    timerInfo += tr(" (verlängert um %1 min)").arg(ext, 0, 'f', 0);
            }
            else
            {
                mLblTimer->setText(dauerText(-rest, true));
                timerInfo = tr("abgelaufen um %1 – bitte quittieren").arg(uhrzeit(ende));
                farbe = QStringLiteral("#d00000");
                alarm = !sperre;
            }
        }
        else
        {
            mLblTimer->setText(dauerText(lauf));
            if (soll > 0)
            {
                timerInfo = tr("läuft seit %1 · Soll %2 min (≈ %3)").arg(uhrzeit(mBeginn)).arg(s.solldauer, 0, 'f', 0).arg(uhrzeit(ende));
                if (lauf > soll)
                {
                    farbe = QStringLiteral("#e08000");
                    if (s.art == Brauablauf::Art::Aufheizen && lauf > soll * 3 / 2)
                        timerInfo += QStringLiteral("\n") + tr("Deutlich länger als geplant – Heizleistung prüfen?");
                    if (!mSollErreichtGemeldet && !sperre)
                    {
                        mSollErreichtGemeldet = true;
                        if (!mStumm)
                            weckerKurz();
                    }
                }
            }
            else
            {
                timerInfo = tr("läuft seit %1").arg(uhrzeit(mBeginn));
            }
            if (mPrognose.isValid())
                timerInfo += QStringLiteral("\n") + tr("Prognose: Ziel ≈ %1").arg(uhrzeit(mPrognose));
        }
    }
    else
    {
        mLblTimer->setText(uhrzeit(now));
        timerInfo = s.planDauer() > 0.0 ? tr("Uhrzeit · Richtzeit %1 min").arg(s.planDauer(), 0, 'f', 0) : tr("Uhrzeit");
    }
    if (mNaechsteKontrolle.isValid() && !sperre && !mKarte.aktiv)
        timerInfo += QStringLiteral("\n") + tr("Nächste Temperaturkontrolle %1 (in %2)").arg(uhrzeit(mNaechsteKontrolle), dauerText(qMax<qint64>(0, now.secsTo(mNaechsteKontrolle))));
    mLblTimer->setStyleSheet(farbe.isEmpty() ? QString() : QStringLiteral("color: %1;").arg(farbe));
    mLblTimerInfo->setText(timerInfo);
    mBtnMessen->setVisible(!sperre && s.kontrollSchritt >= 0 && !mKarte.aktiv);

    nebenKopfAktualisieren();

    // Erinnerungen (Gaben, zeitgebundene Nebenaufgaben)
    bool ereignisFaellig = false;
    ereignisseAktualisieren(now, ereignisFaellig);
    alarm = alarm || ereignisFaellig;

    // Verlaengern / Jodprobe
    if (s.art == Brauablauf::Art::Countdown && s.hatTimer())
        mBtnVerlaengern->setText(tr("+5 min"));
    else if (s.id.endsWith(QStringLiteral(".jod")))
        mBtnVerlaengern->setText(tr("Nicht jodnormal: Rast +10 min"));
    mBtnVerlaengern->setVisible(!sperre && ((s.art == Brauablauf::Art::Countdown && s.hatTimer()) || s.id.endsWith(QStringLiteral(".jod"))));

    // Alarm: Ton alle 10 s bis zur Quittung, blinkender Rahmen
    mBtnStumm->setVisible(alarm && !mStumm);
  #ifdef Q_OS_WIN
    // Weckton: klingelt ohne Pause, bis quittiert oder stumm geschaltet
    weckerDauer(alarm && !mStumm && weckerAktiv());
  #endif
    if (alarm)
    {
        if (!mStumm && (!mLetzterTon.isValid() || mLetzterTon.secsTo(QDateTime::currentDateTime()) >= 10))
        {
            if (!mWeckerLaeuft)
                QApplication::beep();
            QApplication::alert(this);
            if (!mLetzterTon.isValid())
            {
                raise();
                activateWindow();
            }
            mLetzterTon = QDateTime::currentDateTime();
        }
        mBlinken = !mBlinken;
        mRahmen->setStyleSheet(mBlinken ? QStringLiteral("QFrame#rahmen { border: 4px solid #d00000; }") : QStringLiteral("QFrame#rahmen { border: 4px solid transparent; }"));
    }
    else
    {
        mRahmen->setStyleSheet(QString());
    }

    // Messkarte
    mKarteFrame->setVisible(mKarte.aktiv && !sperre);
    mLblKarte->setText(mKarte.text);
    mLblKarteHinweis->setText(mKarteHinweis);
    mLblKarteHinweis->setVisible(!mKarteHinweis.isEmpty());

    // Danach
    if (mAktuell + 1 < mSchritte.size())
    {
        const Brauablauf::Schritt &n = mSchritte[mAktuell + 1];
        QString t = tr("Danach: %1").arg(n.titel);
        if (n.planDauer() > 0.0)
            t += tr(" (≈ %1 min)").arg(n.planDauer(), 0, 'f', 0);
        if (mAktuell + 1 < mPlan.size())
            t += tr(", ab ≈ %1").arg(uhrzeit(mPlan[mAktuell + 1]));
        mLblDanach->setText(t);
    }
    else
    {
        mLblDanach->clear();
    }

    // Kopfzeile: Brautag seit / Ende
    QDateTime start;
    for (const Brauablauf::Schritt &x : mSchritte)
    {
        const QDateTime b = Brauablauf::beginn(x, bh, sudId());
        if (b.isValid() && (!start.isValid() || b < start))
            start = b;
    }
    QStringList brautag;
    if (start.isValid())
    {
        const qint64 s = qMax<qint64>(0, start.secsTo(now));
        brautag << tr("Brautag seit %1 (%2:%3 h)").arg(uhrzeit(start)).arg(s / 3600).arg((s / 60) % 60, 2, 10, QLatin1Char('0'));
    }
    if (!mPlan.isEmpty())
        brautag << tr("Ende ≈ %1").arg(uhrzeit(mPlan.last().addSecs(qRound64(mSchritte.last().planDauer() * 60.0))));
    if (mZeitraffer > 1.0)
        brautag << tr("Zeitraffer ×%1").arg(mZeitraffer, 0, 'f', 0);
    mLblBrautag->setText(brautag.join(QStringLiteral(" · ")));
    mLblStatus->setText(!autoSpeichern() ? tr("Automatisches Speichern aus")
                                         : (mGespeichert.isValid() ? tr("gespeichert %1").arg(uhrzeit(mGespeichert)) : QString()));
    historieAufbauen();
}

void DlgBraumodus::einstellungenBearbeiten()
{
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Einstellungen Braumodus"));
    QVBoxLayout *v = new QVBoxLayout(&dlg);
    QFormLayout *f = new QFormLayout();
    v->addLayout(f);
    auto spin = [&](const QString &text, const char *key, double standard, double min, double max, int dez, const QString &einheit) {
        QDoubleSpinBox *sb = new QDoubleSpinBox(&dlg);
        sb->setRange(min, max);
        sb->setDecimals(dez);
        sb->setSuffix(QStringLiteral(" ") + einheit);
        sb->setValue(gSettings->valueInGroup(Gruppe, key, standard).toDouble());
        sb->setProperty("key", QString::fromLatin1(key));
        f->addRow(text, sb);
        return sb;
    };
    const Brauablauf::Einstellungen std;
    QList<QDoubleSpinBox*> spins;
    spins << spin(tr("Temperaturkontrolle in Rasten alle"), "Kontrollabstand", std.kontrolleAbstand, 0, 120, 0, tr("min (0 = aus)"));
    spins << spin(tr("Toleranz Rasttemperatur"), "Toleranz", std.toleranz, 0.1, 10, 1, QStringLiteral("K"));
    spins << spin(tr("Läuterruhe"), "Laeuterruhe", std.laeuterruhe, 0, 90, 0, tr("min"));
    spins << spin(tr("Nachgusstemperatur"), "Nachgusstemperatur", std.nachgussTemperatur, 40, 85, 0, QStringLiteral("°C"));
    spins << spin(tr("Anstelltemperatur"), "Anstelltemperatur", std.anstellTemperatur, 4, 35, 0, QStringLiteral("°C"));
    spins << spin(tr("Leitungswasser (Planung)"), "Leitungswasser", std.leitungswasser, 1, 70, 0, QStringLiteral("°C"));
    spins << spin(tr("Richtzeit Handgriff"), "RichtzeitHandgriff", std.richtzeitHandgriff, 0, 60, 0, tr("min"));
    spins << spin(tr("Richtzeit Läutern"), "RichtzeitLaeutern", std.richtzeitLaeutern, 5, 300, 0, tr("min"));
    spins << spin(tr("Richtzeit Kühlen"), "RichtzeitKuehlen", std.richtzeitKuehlen, 5, 300, 0, tr("min"));
    spins << spin(tr("Puffer je Wartezeit"), "Puffer", std.puffer, 0, 30, 0, tr("min"));
    spins << spin(tr("Rehydrierzeit Trockenhefe"), "Rehydrierzeit", std.rehydrierzeit, 0, 120, 0, tr("min"));
    spins << spin(tr("Vorwarnung Erinnerungen"), "Vorwarnzeit", 1.0, 0, 15, 0, tr("min"));
    QDoubleSpinBox *rate = new QDoubleSpinBox(&dlg);
    rate->setRange(0.1, 10.0);
    rate->setDecimals(2);
    rate->setSuffix(QStringLiteral(" K/min"));
    rate->setValue(gSettings->aufheizrate());
    rate->setToolTip(tr("Gemeinsamer Richtwert mit dem Brauprotokoll"));
    f->addRow(tr("Aufheizrate (Richtwert)"), rate);
    QCheckBox *cbSpeichern = new QCheckBox(tr("Nach jedem Schritt automatisch speichern"), &dlg);
    cbSpeichern->setChecked(autoSpeichern());
    f->addRow(cbSpeichern);
    QCheckBox *cbWeckton = new QCheckBox(tr("Lauter Weckton (klingelt bis zur Quittung; sonst leiser Systemton)"), &dlg);
    cbWeckton->setToolTip(tr("Lautstärke über die Windows-Lautstärke bzw. den Lautsprecher einstellen"));
    cbWeckton->setChecked(weckerAktiv());
    f->addRow(cbWeckton);
    auto tonTest = [this](Ton art) {
        if (mWeckerLaeuft)
            return;
      #ifdef Q_OS_WIN
        PlaySoundW(reinterpret_cast<LPCWSTR>(tonWav(art).constData()), nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
      #else
        Q_UNUSED(art)
        QApplication::beep();
      #endif
    };
    QHBoxLayout *tonTests = new QHBoxLayout();
    QPushButton *btnTest = new QPushButton(tr("Weckton testen (Ende Rast, Erinnerung)"), &dlg);
    btnTest->setAutoDefault(false);
    connect(btnTest, &QPushButton::clicked, &dlg, [tonTest]() { tonTest(Ton::WeckerKurz); });
    tonTests->addWidget(btnTest);
    QPushButton *btnGong = new QPushButton(tr("Messton testen (Temperatur messen)"), &dlg);
    btnGong->setAutoDefault(false);
    connect(btnGong, &QPushButton::clicked, &dlg, [tonTest]() { tonTest(Ton::Gong); });
    tonTests->addWidget(btnGong);
    f->addRow(tonTests);
    QCheckBox *cbNachguss = new QCheckBox(tr("Nachguss in eigenem Gefäß aufheizen (sonst Warmwasser-Hinweis)"), &dlg);
    cbNachguss->setChecked(gSettings->valueInGroup(Gruppe, "NachgussSeparat", true).toBool());
    f->addRow(cbNachguss);
    QCheckBox *cbJod = new QCheckBox(tr("Jodprobe nach der letzten Verzuckerungsrast"), &dlg);
    cbJod->setChecked(gSettings->valueInGroup(Gruppe, "Jodprobe", true).toBool());
    f->addRow(cbJod);
    QCheckBox *cbFarbmalz = new QCheckBox(tr("Späte Malzzugabe am Ende des Maischplans (Farbmalz) in der Läuterruhe aufstreuen"), &dlg);
    cbFarbmalz->setToolTip(tr("Kontaktzeit laut Rezept (Rastdauer der Maischplan-Zeile); die Läuterruhe dauert mindestens so lange"));
    cbFarbmalz->setChecked(gSettings->valueInGroup(Gruppe, "FarbmalzLaeuterruhe", true).toBool());
    f->addRow(cbFarbmalz);
    QLabel *lblN = new QLabel(tr("Nebenaufgaben in den Wartezeiten:"), &dlg);
    lblN->setFont(schrift(10, true));
    f->addRow(lblN);
    QList<QPair<int, QCheckBox*>> nebenCb;
    for (const auto &n : nebenaufgabenKatalog)
    {
        QCheckBox *cb = new QCheckBox(tr(n.second), &dlg);
        cb->setChecked(gSettings->valueInGroup(Gruppe, QStringLiteral("Nebenaufgabe%1").arg(n.first), true).toBool());
        f->addRow(cb);
        nebenCb.append({n.first, cb});
    }
  #ifdef QT_DEBUG
    QDoubleSpinBox *zeitraffer = spin(tr("Zeitraffer (nur Debug)"), "Zeitraffer", 1.0, 1.0, 600.0, 0, QStringLiteral("×"));
  #endif
    QDialogButtonBox *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    v->addWidget(bb);
    if (dlg.exec() != QDialog::Accepted)
        return;
    for (QDoubleSpinBox *sb : spins)
        gSettings->setValueInGroup(Gruppe, sb->property("key").toString(), sb->value());
    gSettings->setAufheizrate(rate->value());
    gSettings->setValueInGroup(Gruppe, "AutoSpeichern", cbSpeichern->isChecked());
    gSettings->setValueInGroup(Gruppe, "Weckton", cbWeckton->isChecked());
    if (!cbWeckton->isChecked())
        weckerDauer(false);
    gSettings->setValueInGroup(Gruppe, "NachgussSeparat", cbNachguss->isChecked());
    gSettings->setValueInGroup(Gruppe, "Jodprobe", cbJod->isChecked());
    gSettings->setValueInGroup(Gruppe, "FarbmalzLaeuterruhe", cbFarbmalz->isChecked());
    for (const auto &n : nebenCb)
        gSettings->setValueInGroup(Gruppe, QStringLiteral("Nebenaufgabe%1").arg(n.first), n.second->isChecked());
  #ifdef QT_DEBUG
    gSettings->setValueInGroup(Gruppe, "Zeitraffer", zeitraffer->value());
    const QDateTime virt = jetzt();
    mZeitraffer = zeitraffer->value();
    mEchtStart = QDateTime::currentDateTime();
    mVirtStart = virt;
  #endif
    // Jodprobe/Laeuterruhe koennen die Schrittzahl aendern: beim gleichen Schritt (id) bleiben
    const QString id = mAktuell < mSchritte.size() ? mSchritte[mAktuell].id : QString();
    mSchritte = Brauablauf::erzeugen(bh, sudRow(), einstellungen());
    int neu = qMin(mAktuell, static_cast<int>(mSchritte.size()) - 1);
    for (int i = 0; i < mSchritte.size(); ++i)
        if (mSchritte[i].id == id)
            neu = i;
    mAktuell = qMax(0, neu);
    mSollSignatur.clear();
    mLetzteNebenSignatur.clear();
    // geaenderter Kontrollabstand gilt sofort (vorher erst ab dem naechsten Schritt)
    if (!mKarte.aktiv)
        naechsteKontrolleSetzen();
    eingabenAufbauen();
    aktualisieren();
}

// ---------------------------------------------------------------------------------------------
// Heizquellen-Schalter (ext-s18c, Konzept 3.3): Knopf an = farbig, aus = grau; jedes Umschalten
// wird protokolliert (Messwerte SchrittHeizquelle + GeraetID, Zwischenwert = Anzahl an).
// ---------------------------------------------------------------------------------------------

void DlgBraumodus::heizleisteAufbauen()
{
    qDeleteAll(mHeizButtons);
    mHeizButtons.clear();
    mHeizIndex.clear();
    while (QLayoutItem *it = mHeizLayout->takeAt(0))
    {
        if (it->widget() && it->widget() != mLblHeiz)
            delete it->widget();
        delete it;
    }
    mAnlageRow = Brauvorbereitung::anlageZeile(bh, sudRow());
    mGeraete = mAnlageRow >= 0 ? Brauvorbereitung::zuordnung(bh, sudRow(), mAnlageRow) : QList<Brauvorbereitung::Zuordnung>();
    QLabel *titel = new QLabel(tr("Heizquellen:"), mHeizLeiste);
    titel->setFont(schrift(10, true));
    mHeizLayout->addWidget(titel);
    for (int i = 0; i < mGeraete.size(); ++i)
    {
        const Brauvorbereitung::Zuordnung &g = mGeraete[i];
        if (!ModelGeraete::istHeizquelle(g.art) || g.anzahl <= 0)
            continue;
        const bool gas = g.art == static_cast<int>(ModelGeraete::Art::HeizungGas);
        QList<int> eins(mGeraete.size(), 0);
        eins[i] = 1;
        const double kW = Brauvorbereitung::leistungEffektiv(mGeraete, 0x1FF, 1.0, &eins);
        for (int k = 0; k < g.anzahl; ++k)
        {
            QToolButton *b = new QToolButton(mHeizLeiste);
            b->setCheckable(true);
            b->setFont(schrift(10));
            b->setText(QStringLiteral("%1 %2%3\n%4 kW").arg(gas ? QStringLiteral("🔥") : QStringLiteral("⚡"), g.name,
                                                              g.anzahl > 1 ? QStringLiteral(" (%1)").arg(k + 1) : QString(),
                                                              QLocale().toString(kW, 'f', 1)));
            b->setToolTip(tr("Ein-/Ausschalten wird mit Uhrzeit protokolliert; die Restzeit des Aufheizens wird neu geschätzt."));
            connect(b, &QToolButton::clicked, this, &DlgBraumodus::heizUmschalten);
            mHeizLayout->addWidget(b);
            mHeizButtons.append(b);
            mHeizIndex.append(i);
        }
    }
    mHeizLayout->addWidget(mLblHeiz, 1);
    mHeizLeiste->setVisible(!mHeizButtons.isEmpty());
    mHeizHinweis.clear();
    heizAnzeigen();
}

QList<int> DlgBraumodus::heizStand() const
{
    return Brauvorbereitung::schalterStand(mGeraete, bh, sudId(), jetzt(), QList<int>(mGeraete.size(), 0));
}

void DlgBraumodus::heizAnzeigen()
{
    if (!mHeizLeiste || mHeizButtons.isEmpty())
        return;
    const QList<int> stand = heizStand();
    QList<int> zaehler(mGeraete.size(), 0);
    for (int b = 0; b < mHeizButtons.size(); ++b)
    {
        const int i = mHeizIndex[b];
        const bool an = zaehler[i]++ < stand.value(i);
        QToolButton *btn = mHeizButtons[b];
        btn->setChecked(an);
        btn->setEnabled(!gesperrt());
        btn->setStyleSheet(an ? QStringLiteral("QToolButton { background: #ff9f1a; color: black; border: 2px solid #c06000; border-radius: 4px; padding: 2px 6px; }")
                              : QStringLiteral("QToolButton { background: #d8d8d8; color: #606060; border: 1px solid #a0a0a0; border-radius: 4px; padding: 2px 6px; }"));
    }
    const double kW = Brauvorbereitung::leistungEffektiv(mGeraete, 0x1FF, Brauvorbereitung::faktorK(bh, mAnlageRow), &stand);
    QString text = tr("%1 kW effektiv").arg(QLocale().toString(kW, 'f', 1));
    if (!mSchritte.isEmpty() && mSchritte[mAktuell].id == QStringLiteral("k.kochen"))
    {
        ModelSud *ms = bh->modelSud();
        const double soll = ms->data(sudRow(), ModelSud::ColVerdampfungsrate).toDouble();
        const BierCalc::Gefaess topf = Brauvorbereitung::topf(bh, mAnlageRow, ms->data(sudRow(), ModelSud::ColMengeSollKochbeginn).toDouble(), false);
        const double ist = BierCalc::verdampfungBeiLeistung(kW, topf, ms->data(sudRow(), ModelSud::ColAussentemperatur).toDouble());
        text += QStringLiteral(" · ") + tr("Verdampfung ≈ %1 L/h (Rezept %2 L/h)").arg(QLocale().toString(ist, 'f', 1), QLocale().toString(soll, 'f', 1));
        if (ist < 0.5)
            text += QStringLiteral(" · ") + tr("kocht nicht sprudelnd – DMS wird kaum ausgetrieben");
    }
    if (!mHeizHinweis.isEmpty())
        text += QStringLiteral("\n") + mHeizHinweis;
    mLblHeiz->setText(text);
}

void DlgBraumodus::heizUmschalten()
{
    QToolButton *btn = qobject_cast<QToolButton*>(sender());
    const int b = mHeizButtons.indexOf(btn);
    if (b < 0 || gesperrt())
    {
        heizAnzeigen();
        return;
    }
    const int i = mHeizIndex[b];
    int anzahl = 0;
    for (int k = 0; k < mHeizButtons.size(); ++k)
        if (mHeizIndex[k] == i && mHeizButtons[k]->isChecked())
            ++anzahl;
    gUndoStack->push(new AddMesswertCommand(bh, sudId(), Brauvorbereitung::schalterCode(mGeraete[i]), anzahl,
                                            ModelMesswerte::MethodeUhr, jetzt(), mGeraete[i].name));
    mHeizHinweis.clear();
    heizNeuSchaetzen();
    heizAnzeigen();
    anzeigeAktualisieren();
}

void DlgBraumodus::heizNeuSchaetzen()
{
    if (mSchritte.isEmpty())
        return;
    const Brauablauf::Schritt &s = mSchritte[mAktuell];
    if (s.art != Brauablauf::Art::Aufheizen || s.heizBit == 0 || s.zieltemperatur <= 0.0)
        return;
    const QList<int> stand = heizStand();
    const double kW = Brauvorbereitung::leistungEffektiv(mGeraete, s.heizBit, Brauvorbereitung::faktorK(bh, mAnlageRow), &stand);
    const QDateTime now = jetzt();
    // Temperatur jetzt: letzte Kontrollmessung dieses Schritts, sonst linear nach Plan
    double t = -1.0;
    ModelMesswerte *mw = bh->modelMesswerte();
    if (s.kontrollSchritt >= 0)
        for (int r : mw->zwischenwerte(sudId(), s.kontrollSchritt))
            if (mw->data(r, ModelMesswerte::ColZeitstempel).toDateTime() >= mBeginn)
                t = mw->data(r, ModelMesswerte::ColWert).toDouble();
    if (t < 0.0 && s.starttemperatur >= 0.0)
    {
        const double anteil = s.solldauer > 0.0 ? qBound(0.0, mBeginn.secsTo(now) / 60.0 / s.solldauer, 1.0) : 0.0;
        t = s.starttemperatur + (s.zieltemperatur - s.starttemperatur) * anteil;
    }
    if (t < 0.0)
        return;
    if (kW <= 0.0)
    {
        mPrognose = QDateTime();
        mHeizHinweis = tr("Keine Heizquelle eingeschaltet.");
        return;
    }
    ModelSud *ms = bh->modelSud();
    const double volumen = s.heizVolumen > 0.0 ? s.heizVolumen : ms->data(sudRow(), ModelSud::ColMengeSollKochbeginn).toDouble();
    const double malz = s.heizBit == ModelGeraete::EinsatzMaischen ? ms->data(sudRow(), ModelSud::Colerg_S_Gesamt).toDouble() * BierCalc::cMalz : 0.0;
    const double ziel = qMin(s.zieltemperatur, 99.5);
    const double rest = BierCalc::aufheizdauer(t, ziel, kW, Brauvorbereitung::topf(bh, mAnlageRow, volumen, false),
                                               ms->data(sudRow(), ModelSud::ColAussentemperatur).toDouble(), malz);
    if (rest < 0.0)
    {
        mPrognose = QDateTime();
        mHeizHinweis = tr("Mit %1 kW wird %2 rechnerisch nicht erreicht.").arg(QLocale().toString(kW, 'f', 1), QLocale().toString(ziel, 'f', 0) + QStringLiteral(" °C"));
    }
    else
    {
        mPrognose = now.addSecs(qRound64(rest * 60.0));
        mHeizHinweis = tr("Neu geschätzt mit %1 kW: Ziel ≈ %2").arg(QLocale().toString(kW, 'f', 1), uhrzeit(mPrognose));
    }
}

void DlgBraumodus::heizVorschlagAnwenden()
{
    if (mSchritte.isEmpty() || mHeizButtons.isEmpty() || gesperrt())
        return;
    const Brauablauf::Schritt &s = mSchritte[mAktuell];
    QList<int> vorschlag;
    if (s.heizBit != 0 && (s.art == Brauablauf::Art::Aufheizen || s.id == QStringLiteral("k.kochen")))
        vorschlag = Brauvorbereitung::schalterVorschlag(mGeraete, s.heizBit);
    else if (s.phase == Brauablauf::Phase::Whirlpool || s.phase == Brauablauf::Phase::Kuehlen)
        vorschlag = QList<int>(mGeraete.size(), 0);
    else
        return;
    mHeizHinweis.clear();
    const QList<int> stand = heizStand();
    if (s.id == QStringLiteral("k.kochen"))
    {
        // Kochen: Schalter bleiben wie beim Aufheizen; Empfehlung zum Halten des Kochens
        mHeizHinweis = Brauvorbereitung::kochenEmpfehlung(mGeraete, bh, sudRow(), mAnlageRow);
        heizAnzeigen();
        return;
    }
    if (stand != vorschlag)
    {
        gUndoStack->beginMacro(tr("Braumodus: Heizquellen schalten"));
        for (int i = 0; i < mGeraete.size(); ++i)
            if (ModelGeraete::istHeizquelle(mGeraete[i].art) && stand.value(i) != vorschlag.value(i))
                gUndoStack->push(new AddMesswertCommand(bh, sudId(), Brauvorbereitung::schalterCode(mGeraete[i]), vorschlag.value(i),
                                                        ModelMesswerte::MethodeUhr, jetzt(), mGeraete[i].name));
        gUndoStack->endMacro();
        const QString an = Brauvorbereitung::schalterText(mGeraete, vorschlag);
        mHeizHinweis = an.isEmpty() ? tr("Heizquellen ausschalten.") : tr("Einschalten: %1").arg(an);
    }
    heizAnzeigen();
}

// ---------------------------------------------------------------------------------------------
// Schritt 1 "Brauanlage und Einstellungen" (ext-s20): Anlage waehlen bzw. bearbeiten, Einstellungen;
// die Sollwerte des Schritts zeigen die Kennwerte (Brauablauf::erzeugen).
// ---------------------------------------------------------------------------------------------

void DlgBraumodus::anlageLeisteAktualisieren()
{
    if (!mAnlageLeiste)
        return;
    const bool sichtbar = !mSchritte.isEmpty() && mAktuell < mSchritte.size() &&
                          mSchritte[mAktuell].id == QStringLiteral("start.anlage") && !gesperrt();
    mAnlageLeiste->setVisible(sichtbar);
    if (!sichtbar)
        return;
    mAnlageAufbau = true;
    ModelAusruestung *ma = bh->modelAusruestung();
    const QString aktuell = mSud->getValue(ModelSud::ColAnlage).toString();
    QStringList namen;
    for (int r = 0; r < ma->rowCount(); ++r)
        if (!ma->data(r, ModelAusruestung::ColDeleted).toBool())
            namen << ma->data(r, ModelAusruestung::ColName).toString();
    QStringList bisher;
    for (int i = 0; i < mCbAnlage->count(); ++i)
        bisher << mCbAnlage->itemText(i);
    if (bisher != namen)
    {
        mCbAnlage->clear();
        mCbAnlage->addItems(namen);
    }
    mCbAnlage->setCurrentIndex(namen.indexOf(aktuell));
    mAnlageAufbau = false;
}

void DlgBraumodus::anlageGewaehlt(int index)
{
    if (mAnlageAufbau || index < 0 || gesperrt() || !mSud)
        return;
    const QString name = mCbAnlage->itemText(index);
    if (name == mSud->getValue(ModelSud::ColAnlage).toString())
        return;
    gUndoStack->push(new SetModelDataCommand(bh->modelSud(), sudRow(), ModelSud::ColAnlage, name));
    // Ablauf (Sollmengen, Zeiten, Heizquellen) haengt an der Anlage
    mSchritte = Brauablauf::erzeugen(bh, sudRow(), einstellungen());
    heizleisteAufbauen();
    mSollSignatur.clear();
    mLetzteNebenSignatur.clear();
    aktivieren(0, QDateTime());
}

void DlgBraumodus::hefeLeisteAktualisieren()
{
    if (!mHefeLeiste)
        return;
    const QString id = !mSchritte.isEmpty() && mAktuell < mSchritte.size() ? mSchritte[mAktuell].id : QString();
    const bool hefe = id == QStringLiteral("a.hefe");
    const bool spaeter = id == QStringLiteral("a.verduennen") || hefe;
    mHefeLeiste->setVisible((hefe || spaeter) && !gesperrt());
    mBtnAndereHefe->setVisible(hefe);
    mBtnHefeSpaeter->setVisible(spaeter && !HefeAnstellen::zeilen(mSud).isEmpty());
}

void DlgBraumodus::ablaufNeuAufbauen(const QString &schrittId)
{
    // wie anlageGewaehlt, aber im gewuenschten Schritt bleiben
    mSchritte = Brauablauf::erzeugen(bh, sudRow(), einstellungen());
    heizleisteAufbauen();
    mSollSignatur.clear();
    mLetzteNebenSignatur.clear();
    int index = 0;
    for (int i = 0; i < mSchritte.size(); ++i)
        if (mSchritte[i].id == schrittId)
            index = i;
    aktivieren(index, QDateTime());
}

void DlgBraumodus::andereHefe()
{
    if (gesperrt() || !mSud)
        return;
    if (HefeAnstellen::hefeWaehlen(this, mSud, HefeAnstellen::zeilen(mSud).isEmpty() ? Brauhelfer::HefeTyp::Unbekannt : HefeAnstellen::art(mSud)))
        ablaufNeuAufbauen(QStringLiteral("a.hefe"));
}

void DlgBraumodus::hefeSpaeter()
{
    if (gesperrt() || !mSud)
        return;
    bool ok = false;
    const int tage = QInputDialog::getInt(this, tr("Hefe später zugeben"),
                                          tr("Hefe zugeben nach wie vielen Tagen (nach dem Brautag)?\n"
                                             "Angestellt wird dann im Reiter Gärverlauf mit „Jetzt anstellen…“."),
                                          1, 1, 30, 1, &ok);
    if (!ok)
        return;
    HefeAnstellen::setAnstelltag(mSud, tage);
    ablaufNeuAufbauen(QStringLiteral("ende"));
}

void DlgBraumodus::anlageBearbeiten()
{
    // Ausruestung ueber die Aktion des Hauptfensters (nicht modal); Aenderungen kommen ueber Brauhelfer::modified
    QWidget *haupt = parentWidget() ? parentWidget()->window() : nullptr;
    QAction *aktion = haupt ? haupt->findChild<QAction*>(QStringLiteral("actionAusruestung")) : nullptr;
    if (!aktion)
        return;
    if (isFullScreen())
        vollbildUmschalten();
    aktion->trigger();
}
