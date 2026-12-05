#include "dlgstueckliste.h"
#include <QApplication>
#include <QClipboard>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QTextBrowser>
#include <QVBoxLayout>
#ifdef QT_PRINTSUPPORT_LIB
#include <QPrintPreviewDialog>
#include <QPrinter>
#endif
#include "brauhelfer.h"

extern Brauhelfer* bh;

DlgStueckliste::DlgStueckliste(int ausruestungRow, QWidget *parent) :
    QDialog(parent)
{
    ModelAusruestung *ma = bh->modelAusruestung();
    mTitel = tr("Stückliste %1").arg(ma->data(ausruestungRow, ModelAusruestung::ColName).toString());
    setWindowTitle(mTitel);
    resize(760, 520);
    QVBoxLayout *layout = new QVBoxLayout(this);
    mText = new QTextBrowser(this);
    mText->setHtml(html(ausruestungRow));
    layout->addWidget(mText);
    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    QPushButton *kopieren = buttons->addButton(tr("Kopieren"), QDialogButtonBox::ActionRole);
    connect(kopieren, &QPushButton::clicked, this, [this]() {
        QApplication::clipboard()->setText(mText->toPlainText());
    });
  #ifdef QT_PRINTSUPPORT_LIB
    QPushButton *druck = buttons->addButton(tr("Drucken…"), QDialogButtonBox::ActionRole);
    connect(druck, &QPushButton::clicked, this, &DlgStueckliste::drucken);
  #endif
    connect(buttons, &QDialogButtonBox::rejected, this, &DlgStueckliste::reject);
    layout->addWidget(buttons);
}

QString DlgStueckliste::html(int row)
{
    ModelAusruestung *ma = bh->modelAusruestung();
    auto zeile = [](const QString &name, const QString &wert) {
        return QStringLiteral("<tr><td><b>%1</b></td><td>%2</td></tr>").arg(name.toHtmlEscaped(), wert.toHtmlEscaped());
    };
    QString s = QStringLiteral("<h3>%1</h3>").arg(ma->data(row, ModelAusruestung::ColName).toString().toHtmlEscaped());
    const QString kurz = ma->data(row, ModelAusruestung::ColKurzbeschreibung).toString();
    if (!kurz.isEmpty())
        s += QStringLiteral("<p>%1</p>").arg(kurz.toHtmlEscaped().replace(QLatin1Char('\n'), QStringLiteral("<br/>")));
    s += QStringLiteral("<table cellspacing=\"0\" cellpadding=\"2\">");
    s += zeile(tr("Verfahren"), ModelAusruestung::verfahrenText(ma->data(row, ModelAusruestung::ColVerfahren).toInt()));
    s += zeile(tr("Kühlung"), ModelAusruestung::kuehlartText(ma->data(row, ModelAusruestung::ColKuehlart).toInt()));
    s += zeile(tr("Füllgrad Gärung / Umfüllen"), tr("%1 % / %2 %")
                   .arg(QLocale().toString(ma->data(row, ModelAusruestung::ColFuellgradGaerung).toDouble(), 'f', 0),
                        QLocale().toString(ma->data(row, ModelAusruestung::ColFuellgradUmfuellen).toDouble(), 'f', 0)));
    s += QStringLiteral("</table><h4>%1</h4>").arg(tr("Geräte"));
    s += bh->modelGeraete()->stuecklisteHtml(ma->data(row, ModelAusruestung::ColID));
    return s;
}

void DlgStueckliste::drucken()
{
  #ifdef QT_PRINTSUPPORT_LIB
    QPrinter printer(QPrinter::HighResolution);
    printer.setDocName(mTitel);
    QPrintPreviewDialog dlg(&printer, this);
    connect(&dlg, &QPrintPreviewDialog::paintRequested, this, [this](QPrinter *p) {
        mText->document()->print(p);
    });
    dlg.exec();
  #endif
}
