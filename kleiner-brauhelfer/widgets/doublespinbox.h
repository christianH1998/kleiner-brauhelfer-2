#ifndef DOUBLESPINBOX_H
#define DOUBLESPINBOX_H

#include <QDoubleSpinBox>
#include "plausibilitaet.h"

class DoubleSpinBox : public QDoubleSpinBox
{
    Q_OBJECT

public:
    explicit DoubleSpinBox(QWidget *parent = nullptr);
    QSize sizeHint() const Q_DECL_OVERRIDE;
    QSize minimumSizeHint() const Q_DECL_OVERRIDE;
    void addChangeDecorator();
    void setEnabled(bool e);
    void setDisabled(bool d);
    void setReadOnly(bool r);
    void setError(bool e);
    void setErrorRange(double min, double max);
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
    void setValue(double val);
private:
    bool mError;
    double mErrorLimitMin;
    double mErrorLimitMax;
    Plausibilitaet::Bereich mPlausibel;
    QString mPlausibelName;
    double mPlausibelStart;
    bool mPlausibelFrage;
};

#endif // DOUBLESPINBOX_H
