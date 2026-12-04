#include "dlgeinstellungen.h"
#include "ui_dlgeinstellungen.h"
#include <QApplication>
#include <QFileDialog>
#include <QFontDialog>
#include <QSGRendererInterface>
#include "settings.h"
#include "brauhelfer.h"
#include "datenbankexport.h"
#include <QDir>
#include <QFileInfo>
#include <QMessageBox>
#include <QPushButton>

extern Settings* gSettings;
extern Brauhelfer* bh;

DlgEinstellungen* DlgEinstellungen::Dialog = nullptr;

DlgEinstellungen::DlgEinstellungen(QWidget *parent) :
    DlgAbstract(staticMetaObject.className(), parent),
    ui(new Ui::DlgEinstellungen)
{
    ui->setupUi(this);
    updateValues();

    connect(ui->btnRestoreView, &QAbstractButton::clicked, this, &DlgEinstellungen::restoreViewTriggered);
    connect(ui->btnCheckUpdate, &QAbstractButton::clicked, this, [this](){emit checkUpdateTriggered(true);});
}

DlgEinstellungen::~DlgEinstellungen()
{
    delete ui;
}

void DlgEinstellungen::restoreView()
{
    DlgAbstract::restoreView(staticMetaObject.className(), Dialog);
}

void DlgEinstellungen::updateValues()
{
    ui->tbDatabase->setText(gSettings->databasePath());

    ui->cbTheme->setCurrentIndex(static_cast<int>(gSettings->theme_set()));

    QString language = gSettings->language();
    if (language == QStringLiteral("de"))
        ui->cbLanguage->setCurrentIndex(0);
    if (language == QStringLiteral("en"))
        ui->cbLanguage->setCurrentIndex(1);
    if (language == QStringLiteral("sv"))
        ui->cbLanguage->setCurrentIndex(2);
    if (language == QStringLiteral("nl"))
        ui->cbLanguage->setCurrentIndex(3);

    ui->cbFont->setChecked(gSettings->useDefaultFont());

    gSettings->beginGroup("General");
    ui->cbNumberFormat->setChecked(gSettings->value("UseLanguageLocale", true).toBool());
    ui->cbShowTooltips->setChecked(gSettings->value("TooltipsEnabled", true).toBool());
    ui->cbShowAnimations->setChecked(gSettings->value("Animations", true).toBool());
    ui->cbConfirmClose->setChecked(gSettings->value("BeendenAbfrage", true).toBool());
    ui->cbCheckUpdate->setChecked(gSettings->value("CheckUpdate", true).toBool());
    gSettings->endGroup();

    ui->cbGraphicBackend->setCurrentText(gSettings->valueInGroup("Graphic", "backend", "").toString());
    ui->cbGraphicApi->setCurrentIndex(gSettings->valueInGroup("Graphic", "api", QSGRendererInterface::Unknown).toInt());

    ui->cbModuleGaerverlauf->setChecked(gSettings->isModuleEnabled(Settings::ModuleGaerverlauf));
    ui->cbModuleSchnellgaerprobe->setChecked(gSettings->isModuleEnabled(Settings::ModuleSchnellgaerprobe));
    ui->cbModuleSchnellgaerprobe->setEnabled(gSettings->isModuleEnabled(Settings::ModuleGaerverlauf));
    ui->cbModuleNachgaerung->setChecked(gSettings->isModuleEnabled(Settings::ModuleNachgaerung));
    ui->cbModuleNachgaerung->setEnabled(gSettings->isModuleEnabled(Settings::ModuleGaerverlauf));
    ui->cbModuleAusdruck->setChecked(gSettings->isModuleEnabled(Settings::ModuleAusdruck));
    ui->cbModuleEtiketten->setChecked(gSettings->isModuleEnabled(Settings::ModuleEtikett));
    ui->cbModuleBewertungen->setChecked(gSettings->isModuleEnabled(Settings::ModuleBewertung));
    ui->cbModuleBrauuebersicht->setChecked(gSettings->isModuleEnabled(Settings::ModuleBrauuebersicht));
    ui->cbModuleAnlagen->setChecked(gSettings->isModuleEnabled(Settings::ModuleAusruestung));
    ui->cbModuleLager->setChecked(gSettings->isModuleEnabled(Settings::ModuleLagerverwaltung));
    ui->cbModuleSpeise->setChecked(gSettings->isModuleEnabled(Settings::ModuleSpeise));
    ui->cbModuleWasseraufbereitung->setChecked(gSettings->isModuleEnabled(Settings::ModuleWasseraufbereitung));
    ui->cbModulePreiskalkulation->setChecked(gSettings->isModuleEnabled(Settings::ModulePreiskalkulation));
}

void DlgEinstellungen::on_btnDatabase_clicked()
{
    QString databasePath = QFileDialog::getOpenFileName(this, tr("Datenbank auswählen"),
                                                       gSettings->databasePath(),
                                                       tr("Datenbank (*.sqlite);;Alle Dateien (*.*)"));
    if (!databasePath.isEmpty())
    {
        gSettings->setDatabasePath(databasePath);
    }
}

void DlgEinstellungen::on_btnExport2009_clicked()
{
    // ext-s17: Kopie im Format 2009 fuer das Original-Programm 2.6.5; Grundlage ist die gespeicherte Datei
    if (!bh->isConnectedDatabase())
        return;
    if (bh->isDirty())
    {
        if (QMessageBox::question(this, tr("Ungespeicherte Änderungen"),
                                  tr("Für die Kopie wird die gespeicherte Datenbank verwendet. Änderungen jetzt speichern?"),
                                  QMessageBox::Save | QMessageBox::Cancel) != QMessageBox::Save)
            return;
        QAction *speichern = parentWidget() ? parentWidget()->findChild<QAction*>(QStringLiteral("actionSpeichern")) : nullptr;
        if (speichern)
            speichern->trigger();
        else
            bh->save();
        if (bh->isDirty())
            return;
    }
    const QString quelle = bh->databasePath();
    QString fehler;
    const QStringList verluste = DatenbankExport::verluste(quelle, &fehler);
    if (!fehler.isEmpty())
    {
        QMessageBox::critical(this, tr("Kopie für 2.6.5"), fehler);
        return;
    }
    QMessageBox box(QMessageBox::Warning, tr("Kopie für das Original-Programm 2.6.5"),
                    tr("Es wird eine Kopie im alten Datenbankformat (Version 2009) gespeichert. Die aktuelle Datenbank bleibt unverändert.\n\n"
                       "In der Kopie fehlen alle Erweiterungen dieser Version. Rezepte (Status „Rezept“) berechnet das Original-Programm "
                       "nach seinen eigenen Regeln neu; gebraute Sude bleiben unverändert.") +
                    (verluste.isEmpty() ? QString() : QStringLiteral("\n\n") + tr("Betroffen in dieser Datenbank:") + QStringLiteral("\n• ") +
                                                       verluste.join(QStringLiteral("\n• "))),
                    QMessageBox::NoButton, this);
    QPushButton *weiter = box.addButton(tr("Kopie speichern..."), QMessageBox::AcceptRole);
    box.addButton(QMessageBox::Cancel);
    box.exec();
    if (box.clickedButton() != weiter)
        return;
    const QFileInfo info(quelle);
    const QString vorschlag = info.absolutePath() + QStringLiteral("/") + info.completeBaseName() + QStringLiteral("_v2009.sqlite");
    const QString ziel = QFileDialog::getSaveFileName(this, tr("Kopie für 2.6.5 speichern"), vorschlag,
                                                      tr("Datenbank (*.sqlite);;Alle Dateien (*.*)"));
    if (ziel.isEmpty())
        return;
    if (QFileInfo(ziel).absoluteFilePath() == info.absoluteFilePath())
    {
        QMessageBox::warning(this, tr("Kopie für 2.6.5"), tr("Die aktuelle Datenbank kann nicht überschrieben werden. Bitte einen anderen Dateinamen wählen."));
        return;
    }
    QGuiApplication::setOverrideCursor(Qt::WaitCursor);
    const bool ok = DatenbankExport::version2009(quelle, ziel, &fehler);
    QGuiApplication::restoreOverrideCursor();
    if (ok)
        QMessageBox::information(this, tr("Kopie für 2.6.5"), tr("Die Kopie wurde gespeichert:\n%1").arg(QDir::toNativeSeparators(ziel)));
    else
        QMessageBox::critical(this, tr("Kopie für 2.6.5"), tr("Die Kopie konnte nicht gespeichert werden:\n%1").arg(fehler));
}

void DlgEinstellungen::on_cbTheme_currentIndexChanged(int index)
{
    gSettings->setTheme(static_cast<Qt::ColorScheme>(index));
}

void DlgEinstellungen::on_cbLanguage_currentIndexChanged(int index)
{
    switch (index)
    {
    case 0:
        gSettings->setLanguage(QStringLiteral("de"));
        break;
    case 1:
        gSettings->setLanguage(QStringLiteral("en"));
        break;
    case 2:
        gSettings->setLanguage(QStringLiteral("sv"));
        break;
    case 3:
        gSettings->setLanguage(QStringLiteral("nl"));
        break;
    }
}

void DlgEinstellungen::on_cbFont_clicked(bool checked)
{
    if (checked)
    {
        gSettings->setDefaultFont();
    }
    else
    {
        bool ok;
        QFont font = QFontDialog::getFont(&ok, QGuiApplication::font(), this);
        if (ok)
        {
            gSettings->setFont(font);
        }
        else
        {
            ui->cbFont->setChecked(true);
        }
    }
}

void DlgEinstellungen::on_cbNumberFormat_clicked(bool checked)
{
    gSettings->setValueInGroup("General", "UseLanguageLocale", checked);
}

void DlgEinstellungen::on_cbShowTooltips_clicked(bool checked)
{
    gSettings->setValueInGroup("General", "TooltipsEnabled", checked);
}

void DlgEinstellungen::on_cbShowAnimations_clicked(bool checked)
{
    gSettings->setAnimationsEnabled(checked);
}

void DlgEinstellungen::on_cbConfirmClose_clicked(bool checked)
{
    gSettings->setValueInGroup("General", "BeendenAbfrage", checked);
}

void DlgEinstellungen::on_cbCheckUpdate_toggled(bool checked)
{
    gSettings->setValueInGroup("General", "CheckUpdate", checked);
}

void DlgEinstellungen::on_cbModuleGaerverlauf_clicked(bool checked)
{
    gSettings->enableModule(Settings::ModuleGaerverlauf, checked);
    gSettings->enableModule(Settings::ModuleSchnellgaerprobe, checked);
    gSettings->enableModule(Settings::ModuleNachgaerung, checked);
    ui->cbModuleSchnellgaerprobe->setChecked(gSettings->isModuleEnabled(Settings::ModuleSchnellgaerprobe));
    ui->cbModuleSchnellgaerprobe->setEnabled(gSettings->isModuleEnabled(Settings::ModuleGaerverlauf));
    ui->cbModuleNachgaerung->setChecked(gSettings->isModuleEnabled(Settings::ModuleNachgaerung));
    ui->cbModuleNachgaerung->setEnabled(gSettings->isModuleEnabled(Settings::ModuleGaerverlauf));
}

void DlgEinstellungen::on_cbModuleSchnellgaerprobe_clicked(bool checked)
{
    gSettings->enableModule(Settings::ModuleSchnellgaerprobe, checked);
}

void DlgEinstellungen::on_cbModuleNachgaerung_clicked(bool checked)
{
    gSettings->enableModule(Settings::ModuleNachgaerung, checked);
}

void DlgEinstellungen::on_cbModuleAusdruck_clicked(bool checked)
{
    gSettings->enableModule(Settings::ModuleAusdruck, checked);
}

void DlgEinstellungen::on_cbModuleEtiketten_clicked(bool checked)
{
    gSettings->enableModule(Settings::ModuleEtikett, checked);
}

void DlgEinstellungen::on_cbModuleBewertungen_clicked(bool checked)
{
    gSettings->enableModule(Settings::ModuleBewertung, checked);
}

void DlgEinstellungen::on_cbModuleBrauuebersicht_clicked(bool checked)
{
    gSettings->enableModule(Settings::ModuleBrauuebersicht, checked);
}

void DlgEinstellungen::on_cbModuleAnlagen_clicked(bool checked)
{
    gSettings->enableModule(Settings::ModuleAusruestung, checked);
}

void DlgEinstellungen::on_cbModuleLager_clicked(bool checked)
{
    gSettings->enableModule(Settings::ModuleLagerverwaltung, checked);
}

void DlgEinstellungen::on_cbModuleSpeise_clicked(bool checked)
{
    gSettings->enableModule(Settings::ModuleSpeise, checked);
}

void DlgEinstellungen::on_cbModuleWasseraufbereitung_clicked(bool checked)
{
    gSettings->enableModule(Settings::ModuleWasseraufbereitung, checked);
}

void DlgEinstellungen::on_cbModulePreiskalkulation_clicked(bool checked)
{
    gSettings->enableModule(Settings::ModulePreiskalkulation, checked);
}

void DlgEinstellungen::on_cbGraphicBackend_currentTextChanged(const QString &backend)
{
    gSettings->setValueInGroup("Graphic", "backend", backend);
}

void DlgEinstellungen::on_cbGraphicApi_currentTextChanged(const QString &api)
{
    QSGRendererInterface::GraphicsApi value = QSGRendererInterface::Unknown;
    if (api == "Software")
        value = QSGRendererInterface::Software;
    else if (api == "OpenVG")
        value = QSGRendererInterface::OpenVG;
    else if (api == "OpenGL")
        value = QSGRendererInterface::OpenGL;
    else if (api == "Direct3D11")
        value = QSGRendererInterface::Direct3D11;
    else if (api == "Direct3D12")
        value = QSGRendererInterface::Direct3D12;
    else if (api == "Vulkan")
        value = QSGRendererInterface::Vulkan;
    else if (api == "Metal")
        value = QSGRendererInterface::Metal;
    gSettings->setValueInGroup("Graphic", "api", value);
}
