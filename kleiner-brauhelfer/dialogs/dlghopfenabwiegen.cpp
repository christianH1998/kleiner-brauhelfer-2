#include "dlghopfenabwiegen.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QToolButton>
#include <QVBoxLayout>
#include <cmath>
#include "brauhelfer.h"

namespace
{
QString zahl(double w, int dez)
{
    return QLocale().toString(w, 'f', dez);
}

QDoubleSpinBox *spin(QWidget *parent, double max, int dez, const QString &suffix, double wert)
{
    QDoubleSpinBox *sb = new QDoubleSpinBox(parent);
    sb->setRange(0.0, max);
    sb->setDecimals(dez);
    sb->setSuffix(suffix);
    sb->setValue(wert);
    sb->setMinimumWidth(90);
    return sb;
}

QDoubleSpinBox *oelSpin(QWidget *parent, double wert)
{
    QDoubleSpinBox *sb = spin(parent, 10.0, 2, QStringLiteral(" ml/100 g"), wert);
    sb->setSpecialValueText(QObject::tr("Öl ?"));
    sb->setSingleStep(0.1);
    sb->setMinimumWidth(130);
    sb->setToolTip(QObject::tr("Gesamtöl laut Packung/Datenblatt in ml je 100 g. Leer (Öl ?) = wie die Rezept-Charge."));
    return sb;
}

// Erlaeuterung fuer die Hinweis-Box (Tooltip am ⓘ)
QString erlaeuterung()
{
    return QObject::tr(
        "<p><b>Warum Stückelung?</b> Resthopfen hat oft ein anderes Alpha als im Rezept. "
        "Je Gabe trägst du die vorhandenen Chargen ein; berechnet wird, wie viel aus der Charge zum Auffüllen noch fehlt.</p>"
        "<p><b>Gleiche Bitterkeit (Dreisatz über Alpha)</b><br>"
        "Die Bitterkeit kommt aus den Alphasäuren: Menge × Alpha bleibt wie im Rezept. Weniger Alpha → entsprechend mehr Hopfen. "
        "Standard für Vorderwürze und Gaben ab 30 min Kochzeit.</p>"
        "<p><b>Gleiche Menge (Aroma)</b><br>"
        "Das Aroma kommt aus den Hopfenölen, nicht aus dem Alpha. Ohne Angaben zum Öl ist die gleiche Menge die beste Annahme. "
        "Standard für späte Gaben (Kochen unter 30 min, Whirlpool).</p>"
        "<p><b>Gleiches Aroma (Dreisatz über Öl)</b><br>"
        "Wenn der Gesamtölgehalt (ml/100 g, steht oft auf der Packung oder im Datenblatt) bekannt ist: "
        "Menge × Öl bleibt wie im Rezept. Beispiel: Rezept 40 g mit 1,5 ml/100 g, vorhanden 1,0 ml/100 g → 60 g. "
        "Ohne Ölangabe einer Charge wird mit dem Öl der Rezept-Charge gerechnet.</p>"
        "<p><b>Alpha und Öl hängen kaum zusammen:</b> Beide schwanken je Sorte, Erntejahr und Anbau unabhängig voneinander. "
        "Ausnahme Alterung: Alter oder warm gelagerter Hopfen verliert Alpha und Öle (die Öle eher schneller). "
        "Riecht ein alter Rest schwach, lieber den Dreisatz wählen.</p>"
        "<p><b>Ausgleich</b><br>"
        "Bei den Aroma-Modi ändert sich die Bitterkeit dieser Gabe etwas (späte Gaben tragen wenig zur Bittere bei). "
        "Diese Abweichung wird auf die Bittergaben im Dreisatz-Modus umgelegt, anteilig nach deren IBU – "
        "die Gesamtbittere bleibt wie im Rezept.</p>");
}
}

DlgHopfenAbwiegen::DlgHopfenAbwiegen(Brauhelfer *bh, int sudRow, const QList<Brauablauf::Hopfenposten> &stand, bool ausgleich, QWidget *parent) :
    QDialog(parent),
    mAufbau(true)
{
    setWindowTitle(tr("Hopfen und Zutaten abwiegen"));
    resize(820, 740);
    mPosten = Brauablauf::hopfenposten(bh, sudRow);
    // gespeicherte Eingaben uebernehmen (gleiche Gabe = gleicher Index und Name)
    for (Brauablauf::Hopfenposten &p : mPosten)
    {
        bool gefunden = false;
        for (const Brauablauf::Hopfenposten &alt : stand)
        {
            if (alt.index == p.index && alt.name == p.name)
            {
                p.chargen = alt.chargen;
                p.alphaRest = alt.alphaRest;
                p.modus = alt.modus;
                p.oelRezept = alt.oelRezept;
                p.oelRest = alt.oelRest;
                gefunden = true;
            }
        }
        if (!gefunden)
        {
            // Alpha der Charge zum Auffuellen: Wert aus dem Rohstofflager, sonst aus dem Rezept
            const double a = bh->modelHopfen()->getValueFromSameRow(ModelHopfen::ColName, p.name, ModelHopfen::ColAlpha).toDouble();
            if (a > 0.0)
                p.alphaRest = a;
        }
    }

    QVBoxLayout *v = new QVBoxLayout(this);
    QHBoxLayout *kopfzeile = new QHBoxLayout();
    QLabel *info = new QLabel(tr("Resthopfen mit anderem Alpha? Je Gabe die vorhandenen Chargen eintragen (Menge, Alpha laut Packung) "
                                 "und das Alpha der Charge, aus der aufgefüllt wird. Berechnet wird, wie viel davon noch abzuwiegen ist."), this);
    info->setWordWrap(true);
    kopfzeile->addWidget(info, 1);
    QLabel *hilfe = new QLabel(QStringLiteral("ⓘ ") + tr("Erläuterung"), this);
    hilfe->setStyleSheet(QStringLiteral("QLabel { color: #1a5fb4; font-weight: bold; }"));
    hilfe->setCursor(Qt::WhatsThisCursor);
    hilfe->setToolTip(erlaeuterung());
    kopfzeile->addWidget(hilfe, 0, Qt::AlignTop);
    v->addLayout(kopfzeile);

    QScrollArea *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    QWidget *inhalt = new QWidget();
    QVBoxLayout *iv = new QVBoxLayout(inhalt);
    scroll->setWidget(inhalt);
    v->addWidget(scroll, 1);

    for (int i = 0; i < mPosten.size(); ++i)
    {
        const Brauablauf::Hopfenposten &p = mPosten[i];
        QGroupBox *gb = new QGroupBox(tr("%1 – %2: %3 g, %4 % α, %5 IBU").arg(p.zeitpunkt, p.name, zahl(p.menge, 1), zahl(p.alpha, 1), zahl(p.ibu, 1)), inhalt);
        QVBoxLayout *gv = new QVBoxLayout(gb);
        Gruppe g{};
        g.parent = gb;
        QHBoxLayout *kopf = new QHBoxLayout();
        g.art = new QComboBox(gb);
        g.art->addItem(tr("Gleiche Bitterkeit (Dreisatz über Alpha)"), static_cast<int>(Brauablauf::StueckelungBitterkeit));
        g.art->addItem(tr("Gleiche Menge (Aroma)"), static_cast<int>(Brauablauf::StueckelungMenge));
        g.art->addItem(tr("Gleiches Aroma (Dreisatz über Öl)"), static_cast<int>(Brauablauf::StueckelungOel));
        g.art->setItemData(0, tr("Menge × Alpha bleibt wie im Rezept: weniger Alpha → mehr Hopfen. Für Bittergaben."), Qt::ToolTipRole);
        g.art->setItemData(1, tr("Hopfenmenge bleibt wie im Rezept (Aroma hängt an den Ölen, nicht am Alpha). Für Aromagaben ohne Ölangabe."), Qt::ToolTipRole);
        g.art->setItemData(2, tr("Menge × Gesamtöl (ml/100 g) bleibt wie im Rezept. Für Aromagaben, wenn der Ölgehalt bekannt ist."), Qt::ToolTipRole);
        g.art->setCurrentIndex(g.art->findData(p.modus));
        g.art->setToolTip(erlaeuterung());
        connect(g.art, &QComboBox::currentIndexChanged, this, [this, i]() { sichtbarkeit(i); rechnen(); });
        kopf->addWidget(g.art);
        QPushButton *plus = new QPushButton(tr("+ weitere Charge (Resthopfen)"), gb);
        plus->setAutoDefault(false);
        connect(plus, &QPushButton::clicked, this, [this, i]() { chargeHinzufuegen(i, 0.0, mPosten[i].alpha); sichtbarkeit(i); rechnen(); });
        kopf->addWidget(plus);
        kopf->addStretch(1);
        gv->addLayout(kopf);
        // Gesamtoel der Rezept-Charge (nur Modus Oel)
        g.oelRezept = new QWidget(gb);
        QHBoxLayout *oz = new QHBoxLayout(g.oelRezept);
        oz->setContentsMargins(0, 0, 0, 0);
        oz->addWidget(new QLabel(tr("Gesamtöl der Rezept-Charge:"), g.oelRezept));
        g.oelRezeptWert = oelSpin(g.oelRezept, p.oelRezept);
        g.oelRezeptWert->setToolTip(tr("Ölgehalt des Hopfens, mit dem das Rezept geplant ist (Sorten-Richtwert oder Datenblatt). "
                                       "Ohne Angabe wird wie „Gleiche Menge“ gerechnet."));
        connect(g.oelRezeptWert, &QDoubleSpinBox::valueChanged, this, [this]() { rechnen(); });
        oz->addWidget(g.oelRezeptWert);
        oz->addStretch(1);
        gv->addWidget(g.oelRezept);
        g.chargen = new QVBoxLayout();
        g.chargen->setContentsMargins(0, 0, 0, 0);
        gv->addLayout(g.chargen);
        QHBoxLayout *rest = new QHBoxLayout();
        rest->addWidget(new QLabel(tr("Auffüllen aus Charge mit"), gb));
        g.alphaRest = spin(gb, 30.0, 1, QStringLiteral(" % α"), p.alphaRest);
        connect(g.alphaRest, &QDoubleSpinBox::valueChanged, this, [this]() { rechnen(); });
        rest->addWidget(g.alphaRest);
        g.oelRest = oelSpin(gb, p.oelRest);
        connect(g.oelRest, &QDoubleSpinBox::valueChanged, this, [this]() { rechnen(); });
        rest->addWidget(g.oelRest);
        g.ergebnis = new QLabel(gb);
        QFont f = g.ergebnis->font();
        f.setBold(true);
        f.setPointSize(f.pointSize() + 1);
        g.ergebnis->setFont(f);
        g.ergebnis->setWordWrap(true);
        rest->addWidget(g.ergebnis, 1);
        gv->addLayout(rest);
        iv->addWidget(gb);
        mGruppen.append(g);
        for (const Brauablauf::Charge &c : p.chargen)
        {
            chargeHinzufuegen(i, c.menge, c.alpha);
            mGruppen[i].zeilen.last().oel->setValue(c.oel);
        }
        sichtbarkeit(i);
    }
    if (mPosten.isEmpty())
        iv->addWidget(new QLabel(tr("Keine Hopfengaben im Rezept."), inhalt));

    const QString zutaten = Brauablauf::abwiegeliste(bh, sudRow, 3);
    if (!zutaten.isEmpty())
    {
        QLabel *lz = new QLabel(zutaten, inhalt);
        lz->setTextInteractionFlags(Qt::TextSelectableByMouse);
        iv->addWidget(lz);
    }
    iv->addStretch(1);

    mAusgleich = new QCheckBox(tr("Bitterkeits-Abweichung der Aromagaben über die Bittergabe(n) ausgleichen"), this);
    mAusgleich->setToolTip(tr("Bei „Gleiche Menge“/„Gleiches Aroma“ ändert sich die Bitterkeit dieser Gabe etwas. "
                              "Die Abweichung wird auf die Bittergaben im Dreisatz-Modus umgelegt, anteilig nach deren IBU; "
                              "die Gesamtbittere bleibt wie im Rezept."));
    mAusgleich->setChecked(ausgleich);
    connect(mAusgleich, &QCheckBox::toggled, this, [this]() { rechnen(); });
    v->addWidget(mAusgleich);
    mSumme = new QLabel(this);
    mSumme->setWordWrap(true);
    v->addWidget(mSumme);

    QDialogButtonBox *bb = new QDialogButtonBox(this);
    QPushButton *ok = bb->addButton(tr("Abgewogen – abhaken"), QDialogButtonBox::AcceptRole);
    ok->setAutoDefault(false);
    QPushButton *zu = bb->addButton(tr("Schließen"), QDialogButtonBox::RejectRole);
    zu->setAutoDefault(false);
    connect(bb, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
    v->addWidget(bb);
    mAufbau = false;
    rechnen();
}

bool DlgHopfenAbwiegen::ausgleich() const
{
    return mAusgleich->isChecked();
}

void DlgHopfenAbwiegen::sichtbarkeit(int i)
{
    // Oelfelder nur im Modus "Gleiches Aroma"
    Gruppe &g = mGruppen[i];
    const bool oel = g.art->currentData().toInt() == Brauablauf::StueckelungOel;
    g.oelRezept->setVisible(oel);
    g.oelRest->setVisible(oel);
    for (const Zeile &z : g.zeilen)
        z.oel->setVisible(oel);
}

void DlgHopfenAbwiegen::chargeHinzufuegen(int i, double menge, double alpha)
{
    Gruppe &g = mGruppen[i];
    // eigene Zeile je Charge: beim Entfernen schrumpft die Gruppe wieder auf den Ausgangszustand
    QWidget *w = new QWidget(g.parent);
    QHBoxLayout *h = new QHBoxLayout(w);
    h->setContentsMargins(0, 0, 0, 0);
    Zeile z{w, new QLabel(w), spin(w, 5000.0, 1, QStringLiteral(" g"), menge), spin(w, 30.0, 1, QStringLiteral(" % α"), alpha), oelSpin(w, 0.0)};
    QToolButton *weg = new QToolButton(w);
    weg->setText(QStringLiteral("✕"));
    weg->setToolTip(tr("Charge entfernen"));
    h->addWidget(z.nummer);
    h->addWidget(z.menge);
    h->addWidget(z.alpha);
    h->addWidget(z.oel);
    h->addWidget(weg);
    h->addStretch(1);
    g.chargen->addWidget(w);
    g.zeilen.append(z);
    z.nummer->setText(tr("Charge %1:").arg(g.zeilen.size()));
    connect(z.menge, &QDoubleSpinBox::valueChanged, this, [this]() { rechnen(); });
    connect(z.alpha, &QDoubleSpinBox::valueChanged, this, [this]() { rechnen(); });
    connect(z.oel, &QDoubleSpinBox::valueChanged, this, [this]() { rechnen(); });
    connect(weg, &QToolButton::clicked, this, [this, i, w]() { chargeEntfernen(i, w); });
    if (!mAufbau)
        z.menge->setFocus();
}

void DlgHopfenAbwiegen::chargeEntfernen(int i, QWidget *zeile)
{
    Gruppe &g = mGruppen[i];
    for (int k = 0; k < g.zeilen.size(); ++k)
    {
        if (g.zeilen[k].widget != zeile)
            continue;
        g.chargen->removeWidget(zeile);
        zeile->hide();
        zeile->deleteLater();
        g.zeilen.removeAt(k);
        break;
    }
    for (int k = 0; k < g.zeilen.size(); ++k)
        g.zeilen[k].nummer->setText(tr("Charge %1:").arg(k + 1));
    rechnen();
}

void DlgHopfenAbwiegen::rechnen()
{
    if (mAufbau)
        return;
    for (int i = 0; i < mPosten.size(); ++i)
    {
        Brauablauf::Hopfenposten &p = mPosten[i];
        const Gruppe &g = mGruppen[i];
        p.modus = g.art->currentData().toInt();
        p.alphaRest = g.alphaRest->value();
        p.oelRezept = g.oelRezeptWert->value();
        p.oelRest = g.oelRest->value();
        p.chargen.clear();
        for (const Zeile &z : g.zeilen)
            if (z.menge->value() > 0.0)
                p.chargen.append({z.menge->value(), z.alpha->value(), z.oel->value()});
    }
    const double delta = Brauablauf::stueckeln(mPosten, mAusgleich->isChecked());
    for (int i = 0; i < mPosten.size(); ++i)
    {
        const Brauablauf::Hopfenposten &p = mPosten[i];
        QLabel *lbl = mGruppen[i].ergebnis;
        double gesamt = p.mengeRest;
        for (const Brauablauf::Charge &c : p.chargen)
            gesamt += c.menge;
        QString text = tr("→ %1 g abwiegen").arg(zahl(p.mengeRest, 1));
        if (!p.chargen.isEmpty() || std::fabs(gesamt - p.menge) >= 0.05)
            text += tr(" (gesamt %1 g)").arg(zahl(gesamt, 1));
        text += tr(" · %1 IBU (Rezept %2)").arg(zahl(p.ibuIst, 1), zahl(p.ibu, 1));
        if (p.modus == Brauablauf::StueckelungOel && p.oelRezept <= 0.0)
            text += QStringLiteral("\n") + tr("Ohne Gesamtöl der Rezept-Charge wie „Gleiche Menge“ gerechnet.");
        if (p.zuViel)
            text += QStringLiteral("\n") + (p.modus == Brauablauf::StueckelungBitterkeit
                                                ? tr("Die Chargen allein sind schon bitterer als nötig – weniger davon nehmen.")
                                                : tr("Die Chargen allein sind schon mehr als für das Rezept nötig."));
        lbl->setText(text);
        lbl->setStyleSheet(p.zuViel ? QStringLiteral("color: #d00000;") : QString());
    }
    const QString abw = std::fabs(delta) < 0.05 ? tr("wie Rezept") : (delta > 0.0 ? QStringLiteral("+") : QString()) + zahl(delta, 1);
    // Summe der IBU-Anteile der Gaben (dieselbe Rechnung wie je Gabe angezeigt)
    double summe = 0.0;
    for (const Brauablauf::Hopfenposten &p : mPosten)
        summe += p.ibu;
    mSumme->setText(tr("Bitterkeit der Hopfengaben: Rezept %1 IBU → mit dieser Stückelung %2 IBU (%3)")
                        .arg(zahl(summe, 1), zahl(summe + delta, 1), abw));
}

QString DlgHopfenAbwiegen::zusammenfassung() const
{
    QStringList z;
    for (const Brauablauf::Hopfenposten &p : mPosten)
    {
        if (p.chargen.isEmpty() && std::fabs(p.alphaRest - p.alpha) < 0.05 && std::fabs(p.mengeRest - p.menge) < 0.05)
            continue;
        QStringList teile;
        for (const Brauablauf::Charge &c : p.chargen)
            teile << tr("%1 g à %2 %").arg(zahl(c.menge, 1), zahl(c.alpha, 1));
        if (p.mengeRest > 0.0)
            teile << tr("%1 g à %2 %").arg(zahl(p.mengeRest, 1), zahl(p.alphaRest, 1));
        z << QStringLiteral("%1 %2: %3").arg(p.name, p.zeitpunkt, teile.join(QStringLiteral(" + ")));
    }
    return z.join(QStringLiteral("; "));
}
