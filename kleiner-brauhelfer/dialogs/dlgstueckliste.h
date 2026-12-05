#ifndef DLGSTUECKLISTE_H
#define DLGSTUECKLISTE_H

#include <QDialog>

class QTextBrowser;

// Stueckliste einer Brauanlage (ext-s18a): Verfahren, Kuehlart, Kurzbeschreibung und Geraete.
// Wird im Dialog Ausruestung und auf der Startseite des Braumodus (S18b) verwendet.
class DlgStueckliste : public QDialog
{
    Q_OBJECT

public:
    DlgStueckliste(int ausruestungRow, QWidget *parent = nullptr);
    static QString html(int ausruestungRow);

private:
    void drucken();

private:
    QTextBrowser *mText;
    QString mTitel;
};

#endif // DLGSTUECKLISTE_H
