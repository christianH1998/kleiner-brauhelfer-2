#ifndef ETIKETTVORLAGE_H
#define ETIKETTVORLAGE_H

#include "kleiner-brauhelfer-core_global.h"
#include <QList>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVariantMap>

// Etikettvorlagen (ext-s19b): Katalog der Platzhalter, Entwurf einer SVG-Vorlage in Etikettgroesse
// und Pruefung einer Vorlage auf Fallstricke der Qt-SVG-Anzeige (SVG Tiny 1.2).
class LIB_EXPORT Etikettvorlage
{
public:
    struct Platzhalter
    {
        QString gruppe;      // Bier, Daten, Abfüllen, Nummerierung, Eigene Tags
        QString pfad;        // z. B. Sud.Alkohol -> {{Sud.Alkohol}}
        QString bedeutung;   // Beschreibung fuer den Anwender
        QString text;        // Zeile im Entwurf, %1 = Platzhalter, z. B. "Alk. %1 % vol"
        bool standard = false; // im Entwurf vorausgewaehlt
        bool titel = false;    // als grosse erste Zeile
        bool farbe = false;    // Farbwert (#rrggbb) fuer eine Fuellfarbe, kein Text
        QString platzhalter() const { return QStringLiteral("{{") + pfad + QStringLiteral("}}"); }
    };

    struct Befund
    {
        bool fehler = false;  // true = wird falsch/nicht angezeigt, false = Hinweis
        QString text;
    };

    // fester Katalog (ohne eigene Tags)
    static QList<Platzhalter> katalog();
    // eigene Tags des Suds aus dem Kontext (Tags.Liste.* und Tags.ListeGlobal.*)
    static QList<Platzhalter> eigeneTags(const QVariantMap &ctx);
    // Wert eines Pfads im Mustache-Kontext (Punkte trennen die Ebenen); ungueltig = unbekannt
    static QVariant wert(const QVariantMap &ctx, const QString &pfad);

    // Entwurf: SVG in mm (viewBox = Etikettgroesse), Hilfslinien als Inkscape-Fuehrungslinien
    // (werden nicht gedruckt), angehakte Platzhalter als einfache Textzeilen.
    static QString svgErzeugen(const QList<Platzhalter> &auswahl, double breite, double hoehe, double rand);

    // Pruefung einer Vorlage: unbekannte Platzhalter, zerrissene {{…}}, Fliesstext, Filter/Masken,
    // Platzhalter in style (Inkscape verwirft sie), fehlende viewBox, fehlende Bilder (basisDir)
    static QList<Befund> pruefen(const QString &svg, const QVariantMap &ctx, const QString &basisDir = QString());
};

#endif // ETIKETTVORLAGE_H
