#include "hefeanstellen.h"
#include <QMessageBox>
#include <QCoreApplication>
#include <QRegularExpression>
#include <QtMath>
#include "sudobject.h"
#include "dialogs/dlgrohstoffauswahl.h"
#include "commands/undostack.h"
#include "commands/setmodeldatacommand.h"
#include "commands/addrowcommand.h"

extern UndoStack* gUndoStack;

namespace HefeAnstellen
{

QList<int> zeilen(SudObject *sud)
{
    return sud->bh()->modelHefegaben()->anstellZeilen(sud->id());
}

Brauhelfer::HefeTyp typ(SudObject *sud, const QString &hefe)
{
    ModelHefe *model = sud->bh()->modelHefe();
    const int row = model->getRowWithValue(ModelHefe::ColName, hefe);
    if (row < 0)
        return Brauhelfer::HefeTyp::Unbekannt;
    return static_cast<Brauhelfer::HefeTyp>(model->data(row, ModelHefe::ColTypTrFl).toInt());
}

Brauhelfer::HefeTyp art(SudObject *sud)
{
    const QList<int> z = zeilen(sud);
    if (!z.isEmpty() && typ(sud, sud->bh()->modelHefegaben()->data(z.first(), ModelHefegaben::ColName).toString()) == Brauhelfer::HefeTyp::Trocken)
        return Brauhelfer::HefeTyp::Trocken;
    return Brauhelfer::HefeTyp::Fluessig;
}

int empfohleneAnzahl(SudObject *sud, const QString &hefe)
{
    // wie WdgHefeGabe: Anstellmenge / Wuerzemenge je Packung
    ModelHefe *model = sud->bh()->modelHefe();
    const int row = model->getRowWithValue(ModelHefe::ColName, hefe);
    if (row < 0)
        return 0;
    const double mengeHefe = model->data(row, ModelHefe::ColWuerzemenge).toDouble();
    return mengeHefe > 0.0 ? qCeil(sud->getMengeSollAnstellen() / mengeHefe) : 0;
}

bool hefeWaehlen(QWidget *parent, SudObject *sud, Brauhelfer::HefeTyp filter)
{
    ModelHefegaben *mh = sud->bh()->modelHefegaben();
    const QList<int> z = zeilen(sud);
    const QString alt = z.isEmpty() ? QString() : mh->data(z.first(), ModelHefegaben::ColName).toString();
    DlgRohstoffAuswahl dlg(Brauhelfer::RohstoffTyp::Hefe, parent);
    if (filter != Brauhelfer::HefeTyp::Unbekannt)
        dlg.setHefeTyp(filter);
    if (!alt.isEmpty())
        dlg.select(alt);
    if (dlg.exec() != QDialog::Accepted)
        return false;
    const QString name = dlg.name();
    if (name.isEmpty())
        return false;

    const bool trocken = typ(sud, name) == Brauhelfer::HefeTyp::Trocken;
    // Toleranz: Bestandsdaten enthalten Rundungsreste (z. B. 1e-16), deren Nullsetzen die
    // Vorbelegung der Anstellmenge neu auslösen würde
    const bool starterWeg = trocken && qAbs(sud->getMengeHefestarter()) > 0.005;
    if (z.isEmpty())
    {
        // neue Hefegabe wie "Neue Hefegabe" im Rezept; ext-s22: mit Rueckgaengig (AddRowCommand)
        QMap<int, QVariant> values({{ModelHefegaben::ColSudID, sud->id()},
                                    {ModelHefegaben::ColName, name},
                                    {ModelHefegaben::ColMenge, qMax(1, empfohleneAnzahl(sud, name))}});
        gUndoStack->beginMacro(QStringLiteral("macro"));
        gUndoStack->push(new AddRowCommand(mh, values));
        if (starterWeg)
            gUndoStack->push(new SetModelDataCommand(sud->bh()->modelSud(), sud->row(), ModelSud::ColMengeHefestarter, 0.0));
        gUndoStack->endMacro();
    }
    else if (name != alt || starterWeg)
    {
        gUndoStack->beginMacro(QStringLiteral("macro"));
        if (name != alt)
            gUndoStack->push(new SetModelDataCommand(mh, z.first(), ModelHefegaben::ColName, name));
        if (starterWeg)
            gUndoStack->push(new SetModelDataCommand(sud->bh()->modelSud(), sud->row(), ModelSud::ColMengeHefestarter, 0.0));
        gUndoStack->endMacro();
    }
    if (name != alt)
        vergaerungsgradUebernehmen(parent, sud, name);
    return true;
}

void setAnzahl(SudObject *sud, int anzahl)
{
    const QList<int> z = zeilen(sud);
    if (!z.isEmpty())
        gUndoStack->push(new SetModelDataCommand(sud->bh()->modelHefegaben(), z.first(), ModelHefegaben::ColMenge, anzahl));
}

void setAnstelltag(SudObject *sud, int tage)
{
    ModelHefegaben *mh = sud->bh()->modelHefegaben();
    const QList<int> z = zeilen(sud);
    QList<int> aendern;
    for (int r : z)
        if (mh->data(r, ModelHefegaben::ColZugabeNach).toInt() != tage)
            aendern.append(r);
    if (aendern.isEmpty())
        return;
    gUndoStack->beginMacro(QStringLiteral("macro"));
    for (int r : aendern)
        gUndoStack->push(new SetModelDataCommand(mh, r, ModelHefegaben::ColZugabeNach, tage));
    gUndoStack->endMacro();
}

void vergaerungsgradUebernehmen(QWidget *parent, SudObject *sud, const QString &hefe)
{
    // ext-s14b: in eigenen Suden ermittelter Vergaerungsgrad hat Vorrang vor der Herstellerangabe
    const double eigen = sud->bh()->modelHefe()->getValueFromSameRow(ModelHefe::ColName, hefe, ModelHefe::ColVergaerungsgradEigen).toDouble();
    if (eigen > 0.0)
    {
        const int evg = qRound(eigen);
        if (QMessageBox::question(parent, QCoreApplication::translate("TabRezept", "Vergärungsgrad übernehmen?"),
                                  QCoreApplication::translate("TabRezept", "Soll der in eigenen Suden ermittelte Vergärungsgrad der Hefe (%1%) übernommen werden?").arg(evg),
                                  QMessageBox::Yes | QMessageBox::No) == QMessageBox::Yes)
            gUndoStack->push(new SetModelDataCommand(sud->bh()->modelSud(), sud->row(), ModelSud::ColVergaerungsgrad, evg));
        return;
    }
    QString str = sud->bh()->modelHefe()->getValueFromSameRow(ModelHefe::ColName, hefe, ModelHefe::ColEVG).toString();
    static QRegularExpression regxExp(QStringLiteral("[-+]?[0-9]*[.,]?[0-9]+"));
    QRegularExpressionMatchIterator i = regxExp.globalMatch(str);
    double mean = 0;
    int N = 0;
    while (i.hasNext())
    {
        QRegularExpressionMatch match = i.next();
        double val = match.captured().replace(',', '.').toDouble();
        mean += val;
        N++;
    }
    if (N > 0 && mean > 0)
    {
        mean /= N;
        int evg = qRound(mean);
        if (QMessageBox::question(parent, QCoreApplication::translate("TabRezept", "Vergärungsgrad übernehmen?"),
                                  QCoreApplication::translate("TabRezept", "Soll der Vergärungsgrad der Hefe (%1%) übernommen werden?").arg(evg),
                                  QMessageBox::Yes | QMessageBox::No) == QMessageBox::Yes)
            gUndoStack->push(new SetModelDataCommand(sud->bh()->modelSud(), sud->row(), ModelSud::ColVergaerungsgrad, evg));
    }
}

}
