#include "plausibel.h"
#include <QFormLayout>
#include <QGridLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTextDocumentFragment>
#include <QWidget>
#include "brauhelfer.h"
#include "sudobject.h"

bool Plausibel::bestaetigen(QWidget *parent, const QStringList &zeilen)
{
    if (zeilen.isEmpty())
        return true;
    QMessageBox box(QMessageBox::Warning, QObject::tr("Wert prüfen"), Plausibilitaet::frageText(zeilen), QMessageBox::NoButton, parent);
    QPushButton *uebernehmen = box.addButton(QObject::tr("Übernehmen"), QMessageBox::AcceptRole);
    QPushButton *korrigieren = box.addButton(QObject::tr("Korrigieren"), QMessageBox::RejectRole);
    box.setDefaultButton(korrigieren);
    box.setEscapeButton(korrigieren);
    box.exec();
    return box.clickedButton() == uebernehmen;
}

bool Plausibel::bestaetigen(QWidget *parent, const Plausibilitaet::Bereich &b, double wert, const QString &name, const QVariant &soll)
{
    const QString zeile = Plausibilitaet::pruefe(b, wert, name, soll);
    return zeile.isEmpty() || bestaetigen(parent, QStringList{zeile});
}

double Plausibel::maxVolumen(const SudObject *sud)
{
    if (!sud)
        return 0.0;
    return qMax(sud->getAnlageData(ModelAusruestung::ColMaischebottich_Volumen).toDouble(),
                sud->getAnlageData(ModelAusruestung::ColSudpfanne_Volumen).toDouble());
}

static QString bereinigt(QString s)
{
    if (Qt::mightBeRichText(s))
        s = QTextDocumentFragment::fromHtml(s).toPlainText();
    s.remove(QLatin1Char('&'));
    s = s.trimmed();
    if (s.endsWith(QLatin1Char(':')))
        s.chop(1);
    return s;
}

QString Plausibel::feldName(const QWidget *feld)
{
    if (!feld)
        return QObject::tr("Eingabe");
    QWidget *parent = feld->parentWidget();
    if (parent)
    {
        const QList<QLabel*> labels = parent->findChildren<QLabel*>(QString(), Qt::FindDirectChildrenOnly);
        for (const QLabel *l : labels)
            if (l->buddy() == feld && !l->text().isEmpty())
                return bereinigt(l->text());
        QList<QLayout*> layouts = parent->findChildren<QLayout*>();
        if (parent->layout())
            layouts.prepend(parent->layout());
        QWidget *w = const_cast<QWidget*>(feld);
        for (QLayout *lay : std::as_const(layouts))
        {
            const int idx = lay->indexOf(w);
            if (idx < 0)
                continue;
            if (QFormLayout *fl = qobject_cast<QFormLayout*>(lay))
            {
                if (QLabel *l = qobject_cast<QLabel*>(fl->labelForField(w)))
                    return bereinigt(l->text());
            }
            else if (QGridLayout *g = qobject_cast<QGridLayout*>(lay))
            {
                int r, c, rs, cs;
                g->getItemPosition(idx, &r, &c, &rs, &cs);
                for (int cc = c - 1; cc >= 0; --cc)
                {
                    QLayoutItem *it = g->itemAtPosition(r, cc);
                    QLabel *l = it ? qobject_cast<QLabel*>(it->widget()) : nullptr;
                    if (l && !l->text().isEmpty())
                        return bereinigt(l->text());
                }
            }
            else
            {
                for (int i = idx - 1; i >= 0; --i)
                {
                    QLabel *l = lay->itemAt(i) ? qobject_cast<QLabel*>(lay->itemAt(i)->widget()) : nullptr;
                    if (l && !l->text().isEmpty())
                        return bereinigt(l->text());
                }
            }
            break;
        }
    }
    if (!feld->toolTip().isEmpty())
        return bereinigt(feld->toolTip().section(QLatin1Char('\n'), 0, 0));
    return QObject::tr("Eingabe");
}
