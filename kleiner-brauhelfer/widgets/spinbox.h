#ifndef SPINBOX_H
#define SPINBOX_H

#include <QSpinBox>
#include "plausibilitaet.h"

class SpinBox : public QSpinBox
{
    Q_OBJECT

public:
    explicit SpinBox(QWidget *parent = nullptr);
    QSize sizeHint() const Q_DECL_OVERRIDE;
    QSize minimumSizeHint() const Q_DECL_OVERRIDE;
    void addChangeDecorator();
    void setEnabled(bool e);
    void setDisabled(bool d);
    void setReadOnly(bool r);
    void setError(bool e);
    void setErrorRange(int min, int max);
    // Plausibilitaetspruefung (ext-s18b): nach abgeschlossener Eingabe Rueckfrage, wenn ausserhalb
    void setPlausibel(const Plausibilitaet::Bereich &bereich, const QString &name = QString());
protected:
    virtual Plausibilitaet::Bereich plausibelBereich() const;
    void focusInEvent(QFocusEvent *event) Q_DECL_OVERRIDE;
private:
    bool event(QEvent *event) Q_DECL_OVERRIDE;
    void wheelEvent(QWheelEvent *event) Q_DECL_OVERRIDE;
    void updatePalette();
    void plausibelPruefen();
public slots:
    void setValue(int val);
private:
    bool mError;
    int mErrorLimitMin;
    int mErrorLimitMax;
    Plausibilitaet::Bereich mPlausibel;
    QString mPlausibelName;
    int mPlausibelStart;
    bool mPlausibelFrage;
};

#endif // SPINBOX_H
