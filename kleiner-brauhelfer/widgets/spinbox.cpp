#include "spinbox.h"
#include <QGuiApplication>
#include "widgetdecorator.h"
#include "settings.h"
#include "plausibel.h"

extern Settings *gSettings;

SpinBox::SpinBox(QWidget *parent) :
    QSpinBox(parent),
    mError(false),
    mErrorLimitMin(std::numeric_limits<int>::lowest()),
    mErrorLimitMax(std::numeric_limits<int>::max()),
    mPlausibelStart(0),
    mPlausibelFrage(false)
{
    setFocusPolicy(Qt::StrongFocus);
    setAlignment(Qt::AlignCenter);
    setMinimum(0);
    setMaximum(999999);
    connect(this, &QSpinBox::valueChanged, this, &SpinBox::updatePalette);
    connect(this, &QSpinBox::editingFinished, this, &SpinBox::plausibelPruefen);
}

void SpinBox::setPlausibel(const Plausibilitaet::Bereich &bereich, const QString &name)
{
    mPlausibel = bereich;
    mPlausibelName = name;
}

Plausibilitaet::Bereich SpinBox::plausibelBereich() const
{
    return mPlausibel;
}

void SpinBox::focusInEvent(QFocusEvent *event)
{
    if (!mPlausibelFrage)
        mPlausibelStart = value();
    QSpinBox::focusInEvent(event);
}

void SpinBox::plausibelPruefen()
{
    if (mPlausibelFrage || isReadOnly() || !isEnabled())
        return;
    const int w = value();
    if (w == mPlausibelStart)
        return;
    Plausibilitaet::Bereich b = plausibelBereich();
    b.dezimalen = 0;
    if (!b.gueltig())
        return;
    const QString zeile = Plausibilitaet::pruefe(b, w, mPlausibelName.isEmpty() ? Plausibel::feldName(this) : mPlausibelName);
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

QSize SpinBox::sizeHint() const
{
    return QSize(100, 28);
}

QSize SpinBox::minimumSizeHint() const
{
    return QSize(80, 24);
}

void SpinBox::addChangeDecorator()
{
    connect(this, &QSpinBox::valueChanged, [this](){WidgetDecorator::valueChanged(this, hasFocus());});
}

bool SpinBox::event(QEvent *event)
{
    if (event->type() == WidgetDecorator::valueChangedEmphasis || event->type() == WidgetDecorator::valueChangedEmphasisLeave)
    {
        updatePalette();
        return true;
    }
    return QSpinBox::event(event);
}

void SpinBox::wheelEvent(QWheelEvent *event)
{
    if (hasFocus())
        QSpinBox::wheelEvent(event);
}

void SpinBox::updatePalette()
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

void SpinBox::setValue(int val)
{
    if (value() != val)
        QSpinBox::setValue(val);
}

void SpinBox::setEnabled(bool e)
{
    QSpinBox::setEnabled(e);
    setButtonSymbols(e ? UpDownArrows : NoButtons);
}

void SpinBox::setDisabled(bool d)
{
    setEnabled(!d);
}

void SpinBox::setReadOnly(bool r)
{
    QSpinBox::setReadOnly(r);
    setButtonSymbols(r ? NoButtons : UpDownArrows);
    updatePalette();
}

void SpinBox::setError(bool e)
{
    if (mError != e)
    {
        mError = e;
        updatePalette();
    }
}

void SpinBox::setErrorRange(int min, int max)
{
    mErrorLimitMin = min;
    mErrorLimitMax = max;
    updatePalette();
}
