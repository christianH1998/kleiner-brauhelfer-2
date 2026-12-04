#include "addmesswertcommand.h"
#include "brauhelfer.h"

AddMesswertCommand::AddMesswertCommand(Brauhelfer *bh, const QVariant &sudId, int schritt, double wert, int methode,
                                       const QDateTime &zeitstempel, const QString &bemerkung, QUndoCommand *parent) :
    QUndoCommand(parent),
    bh(bh),
    sudId(sudId),
    schritt(schritt),
    wert(wert),
    methode(methode),
    // Sekundengenau, damit die Zeile ueber den gespeicherten ISO-Zeitstempel wiedergefunden wird
    zeitstempel(QDateTime::fromSecsSinceEpoch(zeitstempel.toSecsSinceEpoch())),
    bemerkung(bemerkung)
{
}

void AddMesswertCommand::redo()
{
    bh->modelMesswerte()->anhaengen(sudId, schritt, wert, methode, zeitstempel, bemerkung);
}

void AddMesswertCommand::undo()
{
    ModelMesswerte *mw = bh->modelMesswerte();
    const int r = mw->zwischenwertZeile(sudId, schritt, zeitstempel);
    if (r >= 0)
        mw->removeRow(r);
}

RemoveMesswertCommand::RemoveMesswertCommand(Brauhelfer *bh, const QVariant &sudId, int schritt, const QDateTime &zeitstempel, QUndoCommand *parent) :
    QUndoCommand(parent),
    bh(bh),
    sudId(sudId),
    schritt(schritt),
    wert(0.0),
    methode(0),
    zeitstempel(zeitstempel)
{
    ModelMesswerte *mw = bh->modelMesswerte();
    const int r = mw->zwischenwertZeile(sudId, schritt, zeitstempel);
    if (r >= 0)
    {
        wert = mw->data(r, ModelMesswerte::ColWert).toDouble();
        methode = mw->data(r, ModelMesswerte::ColMethode).toInt();
        bemerkung = mw->data(r, ModelMesswerte::ColBemerkung).toString();
    }
}

void RemoveMesswertCommand::redo()
{
    ModelMesswerte *mw = bh->modelMesswerte();
    const int r = mw->zwischenwertZeile(sudId, schritt, zeitstempel);
    if (r >= 0)
        mw->removeRow(r);
}

void RemoveMesswertCommand::undo()
{
    bh->modelMesswerte()->anhaengen(sudId, schritt, wert, methode, zeitstempel, bemerkung);
}
