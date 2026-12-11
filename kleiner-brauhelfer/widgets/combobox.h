#ifndef COMBOBOX_H
#define COMBOBOX_H

#include <QComboBox>

class ComboBox : public QComboBox
{
    Q_OBJECT

public:
    explicit ComboBox(QWidget *parent = nullptr);
    void addChangeDecorator();
    void setError(bool e);
    void setToolTip(const QString &str);
    // ext-s21: Auswahl nur ueber die aufgeklappte Liste. Mausrad wird an die Seite weitergereicht,
    // Tastatur oeffnet nur die Liste (Leertaste, Enter, F4, Alt+Pfeil) und waehlt nicht direkt.
    void setNurAuswahlliste(bool value);
private:
    void keyPressEvent(QKeyEvent *event) Q_DECL_OVERRIDE;
    bool event(QEvent *event) Q_DECL_OVERRIDE;
    void wheelEvent(QWheelEvent *event) Q_DECL_OVERRIDE;
    void updatePalette();
private:
    bool mError;
    bool mNurAuswahlliste;
};

#endif // COMBOBOX_H
