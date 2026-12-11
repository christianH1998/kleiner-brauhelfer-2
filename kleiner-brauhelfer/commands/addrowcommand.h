#ifndef ADDROWCOMMAND_H
#define ADDROWCOMMAND_H

#include <QUndoCommand>
#include <QPersistentModelIndex>
#include <QMap>
#include <QVariant>

class SqlTableModel;

// ext-s22: Zeile anlegen (SqlTableModel::append) mit Rueckgaengig.
// Undo entfernt genau diese Zeile (persistenter Index); Redo legt sie mit denselben Werten neu an.
class AddRowCommand : public QUndoCommand
{
public:
    AddRowCommand(SqlTableModel *model, const QMap<int, QVariant> &values, QUndoCommand *parent = nullptr);
    void undo() Q_DECL_OVERRIDE;
    void redo() Q_DECL_OVERRIDE;
    int row() const;

private:
    SqlTableModel *model;
    QMap<int, QVariant> values;
    QPersistentModelIndex index;
};

#endif // ADDROWCOMMAND_H
