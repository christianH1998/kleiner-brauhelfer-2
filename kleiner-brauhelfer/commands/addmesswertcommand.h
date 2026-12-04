#ifndef ADDMESSWERTCOMMAND_H
#define ADDMESSWERTCOMMAND_H

#include <QUndoCommand>
#include <QDateTime>
#include <QVariant>

class Brauhelfer;

// Braumodus (ext-s16): Zwischenwert (ModelMesswerte::GroesseZwischenwert) anhaengen.
// Undo entfernt genau diese Zeile (Zuordnung ueber Sud, Schritt und Zeitstempel).
class AddMesswertCommand : public QUndoCommand
{
public:
    AddMesswertCommand(Brauhelfer *bh, const QVariant &sudId, int schritt, double wert, int methode,
                       const QDateTime &zeitstempel, const QString &bemerkung = QString(), QUndoCommand *parent = nullptr);
    void undo() Q_DECL_OVERRIDE;
    void redo() Q_DECL_OVERRIDE;

private:
    Brauhelfer *bh;
    QVariant sudId;
    int schritt;
    double wert;
    int methode;
    QDateTime zeitstempel;
    QString bemerkung;
};

// Zwischenwert entfernen (Brauprotokoll); Undo legt ihn mit allen Feldern wieder an.
class RemoveMesswertCommand : public QUndoCommand
{
public:
    RemoveMesswertCommand(Brauhelfer *bh, const QVariant &sudId, int schritt, const QDateTime &zeitstempel, QUndoCommand *parent = nullptr);
    void undo() Q_DECL_OVERRIDE;
    void redo() Q_DECL_OVERRIDE;

private:
    Brauhelfer *bh;
    QVariant sudId;
    int schritt;
    double wert;
    int methode;
    QDateTime zeitstempel;
    QString bemerkung;
};

#endif // ADDMESSWERTCOMMAND_H
