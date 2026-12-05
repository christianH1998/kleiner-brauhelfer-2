#include "doublespinbox.h"
#include <QGuiApplication>
#include "widgetdecorator.h"
#include "settings.h"
#include "plausibel.h"

extern Settings *gSettings;

DoubleSpinBox::DoubleSpinBox(QWidget *parent) :
    QDoubleSpinBox(parent),
    mError(false),
    mErrorLimitMin(std::numeric_limits<double>::lowest()),
    mErrorLimitMax(std::numeric_limits<double>::max()),
    mPlausibelStart(0.0),
    mPlausibelFrage(false)
{
    setFocusPolicy(Qt::StrongFocus);
    setAlignment(Qt::AlignCenter);
    setMinimum(0);
    setMaximum(999999);
    connect(this, &QDoubleSpinBox::valueChanged, this, &DoubleSpinBox::updatePalette);
    connect(this, &QDoubleSpinBox::editingFinished, this, &DoubleSpinBox::plausibelPruefen);
}

void DoubleSpinBox::setPlausibel(const Plausibilitaet::Bereich &bereich, const QString &name)
{
    mPlausibel = bereich;
    mPlausibelName = name;
}

Plausibilitaet::Bereich DoubleSpinBox::plausibelBereich() const
{
    return mPlausibel;
}

void DoubleSpinBox::focusInEvent(QFocusEvent *event)
{
    if (!mPlausibelFrage)
        mPlausibelStart = value();
    QDoubleSpinBox::focusInEvent(event);
}

void DoubleSpinBox::plausibelPruefen()
{
    if (mPlausibelFrage || isReadOnly() || !isEnabled())
        return;
    const double w = value();
    if (w == mPlausibelStart)
        return;
    const Plausibilitaet::Bereich b = plausibelBereich();
    if (!b.gueltig())
        return;
    const QString name = mPlausibelName.isEmpty() ? Plausibel::feldName(this) : mPlausibelName;
    const QString zeile = Plausibilitaet::pruefe(b, w, name);
    if (zeile.isEmpty())
    {
        mPlausibelStart = w;
        return;
    }
    mPlausibelFrage = true;
    if (Plausibel::bestaetigen(window(), QStringList{zeile}))
    {
        mPlausibelStart = w;
    }
    else
    {
        setFocus(Qt::OtherFocusReason);
        selectAll();
    }
    mPlausibelFrage = false;
}

QSize DoubleSpinBox::sizeHint() const
{
    return QSize(100, 28);
}

QSize DoubleSpinBox::minimumSizeHint() const
{
    return QSize(80, 24);
}

void DoubleSpinBox::addChangeDecorator()
{
    connect(this, &QDoubleSpinBox::valueChanged, [this](){ WidgetDecorator::valueChanged(this, hasFocus());});
}

bool DoubleSpinBox::event(QEvent *event)
{
    if (event->type() == WidgetDecorator::valueChangedEmphasis || event->type() == WidgetDecorator::valueChangedEmphasisLeave)
    {
        updatePalette();
        return true;
    }
    return QDoubleSpinBox::event(event);
}

void DoubleSpinBox::wheelEvent(QWheelEvent *event)
{
    if (hasFocus())
        QDoubleSpinBox::wheelEvent(event);
}

void DoubleSpinBox::updatePalette()
{
    if (WidgetDecorator::contains(this))
    {
        if (palette() != gSettings->paletteChanged)
            setPalette(gSettings->paletteChanged);
    }
    else if (mError || value() >= mErrorLimitMax || value() <= mErrorLimitMin)
    {
        if (palette() != gSettings->paletteError)
            setPalette(gSettings->paletteError);
    }
    else if (isReadOnly())
    {
        // berechneter Wert (nicht editierbar) einheitlich kennzeichnen (ext-s04)
        if (palette() != gSettings->paletteBerechnet)
            setPalette(gSettings->paletteBerechnet);
    }
    else
    {
        if (palette() != QGuiApplication::palette())
            setPalette(QGuiApplication::palette());
    }
}

void DoubleSpinBox::setValue(double val)
{
    if (std::fabs(value()-val) >= std::pow(10,-decimals())/2)
        QDoubleSpinBox::setValue(val);
}

void DoubleSpinBox::setEnabled(bool e)
{
    QDoubleSpinBox::setEnabled(e);
    setButtonSymbols(e ? UpDownArrows : NoButtons);
}

void DoubleSpinBox::setDisabled(bool d)
{
    setEnabled(!d);
}

void DoubleSpinBox::setReadOnly(bool r)
{
    QDoubleSpinBox::setReadOnly(r);
    setButtonSymbols(r ? NoButtons : UpDownArrows);
    updatePalette();
}

void DoubleSpinBox::setError(bool e)
{
    if (mError != e)
    {
        mError = e;
        updatePalette();
    }
}

void DoubleSpinBox::setErrorRange(double min, double max)
{
    mErrorLimitMin = min;
    mErrorLimitMax = max;
    updatePalette();
}
