#include "combobox.h"
#include <QGuiApplication>
#include <QAbstractItemView>
#include <QKeyEvent>
#include <QWheelEvent>
#include "widgetdecorator.h"
#include "settings.h"

extern Settings *gSettings;

ComboBox::ComboBox(QWidget *parent) :
    QComboBox(parent),
    mError(false),
    mNurAuswahlliste(false)
{
    setFocusPolicy(Qt::StrongFocus);
    connect(this, &QComboBox::currentIndexChanged, this, &ComboBox::updatePalette);
    connect(this, &QComboBox::currentTextChanged, this, &ComboBox::updatePalette);
}

void ComboBox::addChangeDecorator()
{
    connect(this, &QComboBox::currentIndexChanged, [this](){WidgetDecorator::valueChanged(this, hasFocus());});
    connect(this, &QComboBox::currentTextChanged, [this](){WidgetDecorator::valueChanged(this, hasFocus());});
}

bool ComboBox::event(QEvent *event)
{
    if (event->type() == WidgetDecorator::valueChangedEmphasis || event->type() == WidgetDecorator::valueChangedEmphasisLeave)
    {
        updatePalette();
        return true;
    }
    return QComboBox::event(event);
}

void ComboBox::wheelEvent(QWheelEvent *event)
{
    if (mNurAuswahlliste)
        event->ignore();
    else if (hasFocus())
        QComboBox::wheelEvent(event);
}

void ComboBox::setNurAuswahlliste(bool value)
{
    mNurAuswahlliste = value;
}

void ComboBox::keyPressEvent(QKeyEvent *event)
{
    if (!mNurAuswahlliste || isEditable())
    {
        QComboBox::keyPressEvent(event);
        return;
    }
    switch (event->key())
    {
    case Qt::Key_Space:
    case Qt::Key_Return:
    case Qt::Key_Enter:
    case Qt::Key_F4:
        showPopup();
        event->accept();
        break;
    case Qt::Key_Down:
    case Qt::Key_Up:
        if (event->modifiers() & Qt::AltModifier)
        {
            showPopup();
            event->accept();
        }
        else
        {
            event->ignore();
        }
        break;
    default:
        event->ignore();
        break;
    }
}

void ComboBox::updatePalette()
{
    if (WidgetDecorator::contains(this))
    {
        if (palette() != gSettings->paletteChanged)
            setPalette(gSettings->paletteChanged);
    }
    else if (mError)
    {
        if (palette() != gSettings->paletteError)
            setPalette(gSettings->paletteError);
    }
    else
    {
        if (palette() != QGuiApplication::palette())
            setPalette(QGuiApplication::palette());
    }
}

void ComboBox::setError(bool e)
{
    if (mError != e)
    {
        mError = e;
        updatePalette();
    }
}

void ComboBox::setToolTip(const QString &str)
{
    QComboBox::setToolTip(str);
    QAbstractItemView* v = view();
    if (v)
        v->setToolTip(str);
}
