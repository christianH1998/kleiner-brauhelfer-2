#include "addrowcommand.h"
#include "sqltablemodel.h"

AddRowCommand::AddRowCommand(SqlTableModel *model, const QMap<int, QVariant> &values, QUndoCommand *parent) :
    QUndoCommand(parent),
    model(model),
    values(values)
{
}

void AddRowCommand::redo()
{
    const int r = model->append(values);
    index = r >= 0 ? QPersistentModelIndex(model->index(r, 0)) : QPersistentModelIndex();
}

void AddRowCommand::undo()
{
    // nach dem Speichern (Neuladen des Modells) ist der Index ungueltig: dann bleibt die Zeile
    if (index.isValid())
        model->removeRow(index.row());
    index = QPersistentModelIndex();
}

int AddRowCommand::row() const
{
    return index.isValid() ? index.row() : -1;
}
