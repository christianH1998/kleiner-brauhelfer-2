#include "etikettvorlage.h"
#include "brauhelfer.h"
#include <QLocale>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <algorithm>
#include <cmath>

static QString tr(const char *s)
{
    return QCoreApplication::translate("Etikettvorlage", s);
}

QList<Etikettvorlage::Platzhalter> Etikettvorlage::katalog()
{
    const QString bier = tr("Bier");
    const QString daten = tr("Daten");
    const QString abfuellen = tr("Abfüllen");
    const QString nummer = tr("Nummerierung");
    const QString zutaten = tr("Zutaten");
    auto p = [](const QString &g, const char *pfad, const QString &b, const QString &t, bool std = false) {
        Platzhalter x;
        x.gruppe = g;
        x.pfad = QString::fromLatin1(pfad);
        x.bedeutung = b;
        x.text = t;
        x.standard = std;
        return x;
    };
    QList<Platzhalter> l;
    Platzhalter name = p(bier, "Rezept.Name", tr("Name des Suds"), QStringLiteral("%1"), true);
    name.titel = true;
    l << name;
    l << p(bier, "Rezept.Kategorie", tr("Kategorie (z. B. Bierstil)"), QStringLiteral("%1"));
    l << p(bier, "Rezept.Nummer", tr("Sudnummer"), tr("Sud Nr. %1"));
    l << p(bier, "Sud.Alkohol", tr("Alkoholgehalt in % vol (gemessen bzw. berechnet)"), tr("Alk. %1 % vol"), true);
    l << p(bier, "Sud.SW", tr("Stammwürze in °P (Ist)"), tr("Stammwürze %1 °P"), true);
    l << p(bier, "Sud.Bittere", tr("Bittere in IBU (Ist)"), tr("Bittere %1 IBU"), true);
    l << p(bier, "Sud.Farbe", tr("Farbe in EBC (Ist)"), tr("Farbe %1 EBC"));
    Platzhalter farbe = p(bier, "Sud.FarbeRgb", tr("Bierfarbe als Farbwert (#rrggbb) – nur als Füllfarbe einer Form, im Entwurf ein Farbkreis"), QString());
    farbe.farbe = true;
    l << farbe;
    l << p(bier, "Sud.CO2", tr("CO₂-Gehalt in g/L (gemessen)"), tr("CO₂ %1 g/L"));
    l << p(bier, "Sud.Menge", tr("Sudmenge in L"), tr("%1 L"));
    l << p(bier, "Rezept.Reifezeit", tr("Reifezeit in Wochen"), tr("Reifezeit %1 Wochen"));
    l << p(daten, "Sud.Braudatum", tr("Braudatum"), tr("Gebraut am %1"), true);
    l << p(daten, "Sud.Abfuelldatum", tr("Abfülldatum"), tr("Abgefüllt am %1"));
    l << p(daten, "Fertig.ReifAb", tr("Trinkreif ab (Reifungsbeginn + Reifezeit)"), tr("Trinkreif ab %1"));
    l << p(bier, "Etikett.Sterne", tr("Bewertung als Sterne (★★★★☆, Mittel der Bewertungen; leer ohne Bewertung)"), QStringLiteral("%1"));
    l << p(abfuellen, "Fertig.Abfuellart", tr("Art der Karbonisierung (Zucker, Speise, Spunden …)"), QStringLiteral("%1"));
    l << p(abfuellen, "Etikett.Flaschen", tr("Anzahl Flaschen: Summe der Flaschen im Reiter Abfüllen, sonst abgefüllte Menge ÷ Flaschengröße"), tr("%1 Flaschen"));
    l << p(abfuellen, "Etikett.Flaschengroesse", tr("Flaschengröße in L für dieses Etikett (je Motiv wählbar; sonst erste Flaschengröße des Suds "
                                                    "bzw. Standard im Reiter Abfüllen)"), tr("%1 L"));
    l << p(abfuellen, "Etikett.FlaschenListe", tr("Abgefüllte Flaschen je Größe, z. B. „20 × 0,5 L, 12 × 0,33 L“ (Reiter Abfüllen)"), QStringLiteral("%1"));
    l << p(abfuellen, "Etikett.MHD", tr("Mindesthaltbarkeit = Abfülldatum + Monate (Einstellung unten)"), tr("Mindestens haltbar bis %1"));
    l << p(abfuellen, "Etikett.MHDMonat", tr("Mindesthaltbarkeit als Monat und Jahr"), tr("Mindestens haltbar bis Ende %1"));
    l << p(zutaten, "Etikett.Zutaten", tr("Zutatenliste aus Malz, weiteren Zutaten, Hopfen und Hefe; glutenhaltiges Getreide in "
                                          "GROSSBUCHSTABEN (Hervorhebung der Allergene). Getreide wird aus den Malznamen erkannt – bitte prüfen."),
                 tr("Zutaten: %1"));
    l << p(zutaten, "Etikett.Allergene", tr("Allergene: glutenhaltiges Getreide aus den Malznamen, Milch bei Laktose"), tr("Enthält %1"));
    l << p(nummer, "n", tr("laufende Nummer des Etiketts beim Druck (1, 2, 3 …)"), tr("Nr. %1"));
    l << p(nummer, "N", tr("Anzahl der gedruckten Etiketten"), tr("von %1"));
    return l;
}

QList<Etikettvorlage::Platzhalter> Etikettvorlage::eigeneTags(const QVariantMap &ctx)
{
    QList<Platzhalter> l;
    const QVariantMap tags = ctx.value(QStringLiteral("Tags")).toMap();
    for (const QString &liste : {QStringLiteral("Liste"), QStringLiteral("ListeGlobal")})
    {
        const QVariantMap m = tags.value(liste).toMap();
        for (auto it = m.cbegin(); it != m.cend(); ++it)
        {
            Platzhalter x;
            x.gruppe = tr("Eigene Tags");
            x.pfad = QStringLiteral("Tags.%1.%2").arg(liste, it.key());
            x.bedeutung = liste == QStringLiteral("Liste") ? tr("eigener Tag dieses Suds (Bereich Tags)") : tr("eigener Tag für alle Sude");
            x.text = QStringLiteral("%1");
            l << x;
        }
    }
    return l;
}

QVariant Etikettvorlage::wert(const QVariantMap &ctx, const QString &pfad)
{
    QVariant v = ctx;
    for (const QString &teil : pfad.split(QLatin1Char('.')))
    {
        const QVariantMap m = v.toMap();
        if (!m.contains(teil))
            return QVariant();
        v = m.value(teil);
    }
    return v;
}

static QString zahl(double v)
{
    return QString::number(std::round(v * 100.0) / 100.0, 'f', 2);
}

static QString xml(const QString &s)
{
    return s.toHtmlEscaped();
}

QString Etikettvorlage::svgErzeugen(const QList<Platzhalter> &auswahl, double breite, double hoehe, double rand)
{
    if (breite <= 0.0)
        breite = 70.0;
    if (hoehe <= 0.0)
        hoehe = 36.0;
    rand = std::clamp(rand, 0.0, std::min(breite, hoehe) / 3.0);

    QList<Platzhalter> zeilen;
    bool farbe = false;
    for (const Platzhalter &p : auswahl)
    {
        if (p.farbe)
            farbe = true;
        else
            zeilen << p;
    }
    // Titel nach vorn
    std::stable_sort(zeilen.begin(), zeilen.end(), [](const Platzhalter &a, const Platzhalter &b) { return a.titel && !b.titel; });
    // n und N in eine Zeile
    int iN = -1, in = -1;
    for (int i = 0; i < zeilen.size(); ++i)
    {
        if (zeilen[i].pfad == QStringLiteral("n"))
            in = i;
        else if (zeilen[i].pfad == QStringLiteral("N"))
            iN = i;
    }
    QStringList texte;
    QList<bool> titel;
    for (int i = 0; i < zeilen.size(); ++i)
    {
        if (i == iN && in >= 0)
            continue;
        QString t = zeilen[i].text.isEmpty() ? QStringLiteral("%1") : zeilen[i].text;
        t = t.arg(zeilen[i].platzhalter());
        if (i == in && iN >= 0)
            t += QStringLiteral(" ") + zeilen[iN].text.arg(zeilen[iN].platzhalter());
        texte << t;
        titel << zeilen[i].titel;
    }

    // Zeilenhoehe: Titel zaehlt 1,6-fach
    const double nutzH = hoehe - 2.0 * rand;
    double einheiten = 0.0;
    for (bool t : titel)
        einheiten += t ? 1.6 : 1.0;
    const double zeile = einheiten > 0.0 ? std::min(nutzH / einheiten, 7.0) : 7.0;
    const double kreis = farbe ? std::min(nutzH, (breite - 2.0 * rand) / 3.0) / 2.0 : 0.0;

    QString s;
    s += QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"no\"?>\n");
    s += QStringLiteral("<!-- Entwurf aus dem kleinen Brauhelfer: in Inkscape gestalten. Platzhalter (in doppelten geschweiften Klammern) beim Bearbeiten an einem Stück lassen. -->\n");
    s += QStringLiteral("<svg xmlns=\"http://www.w3.org/2000/svg\" xmlns:inkscape=\"http://www.inkscape.org/namespaces/inkscape\" "
                        "xmlns:sodipodi=\"http://sodipodi.sourceforge.net/DTD/sodipodi-0.dtd\" version=\"1.1\" "
                        "width=\"%1mm\" height=\"%2mm\" viewBox=\"0 0 %1 %2\">\n").arg(zahl(breite), zahl(hoehe));
    // Fuehrungslinien Sicherheitsabstand (Inkscape zeigt sie, gedruckt werden sie nicht)
    s += QStringLiteral("  <sodipodi:namedview id=\"namedview\" inkscape:document-units=\"mm\" showguides=\"true\">\n");
    auto guide = [&](const QString &id, double x, double y, const char *orient, const QString &label) {
        s += QStringLiteral("    <sodipodi:guide id=\"%1\" position=\"%2,%3\" orientation=\"%4\" inkscape:label=\"%5\"/>\n")
                 .arg(id, zahl(x), zahl(y), QString::fromLatin1(orient), xml(label));
    };
    if (rand > 0.0)
    {
        const QString l = tr("Sicherheitsabstand");
        guide(QStringLiteral("rand-links"), rand, 0.0, "1,0", l);
        guide(QStringLiteral("rand-rechts"), breite - rand, 0.0, "1,0", l);
        guide(QStringLiteral("rand-unten"), 0.0, rand, "0,1", l);
        guide(QStringLiteral("rand-oben"), 0.0, hoehe - rand, "0,1", l);
    }
    s += QStringLiteral("  </sodipodi:namedview>\n");
    s += QStringLiteral("  <g id=\"ebene-inhalt\" inkscape:groupmode=\"layer\" inkscape:label=\"%1\">\n").arg(xml(tr("Inhalt")));
    if (farbe)
    {
        s += QStringLiteral("    <circle id=\"bierfarbe\" cx=\"%1\" cy=\"%2\" r=\"%3\" fill=\"{{Sud.FarbeRgb}}\" stroke=\"#000000\" stroke-width=\"0.2\"/>\n")
                 .arg(zahl(breite - rand - kreis), zahl(hoehe / 2.0), zahl(kreis));
    }
    double y = rand;
    for (int i = 0; i < texte.size(); ++i)
    {
        const double h = titel[i] ? zeile * 1.6 : zeile;
        y += h;
        const double schrift = h * 0.72;
        s += QStringLiteral("    <text id=\"zeile%1\" xml:space=\"preserve\" x=\"%2\" y=\"%3\" "
                            "style=\"font-family:sans-serif;font-size:%4px;font-weight:%5;fill:#000000\">%6</text>\n")
                 .arg(i + 1).arg(zahl(rand), zahl(y - h * 0.22), zahl(schrift),
                                 titel[i] ? QStringLiteral("bold") : QStringLiteral("normal"), xml(texte[i]));
    }
    s += QStringLiteral("  </g>\n</svg>\n");
    return s;
}

QList<Etikettvorlage::Befund> Etikettvorlage::pruefen(const QString &svgRoh, const QVariantMap &ctx, const QString &basisDir)
{
    QList<Befund> l;
    auto fehler = [&](const QString &t) { l.append(Befund{true, t}); };
    auto hinweis = [&](const QString &t) { l.append(Befund{false, t}); };

    // Platzhalter: {{…}} bis zum naechsten Tag-Beginn vollstaendig?
    // XML-Kommentare nicht pruefen
    static const QRegularExpression reKommentar(QStringLiteral("<!--.*?-->"), QRegularExpression::DotMatchesEverythingOption);
    const QString svg = QString(svgRoh).remove(reKommentar);
    QStringList unbekannt, zerrissen;
    int pos = 0;
    while ((pos = svg.indexOf(QStringLiteral("{{"), pos)) >= 0)
    {
        const int ende = svg.indexOf(QStringLiteral("}}"), pos + 2);
        const int tag = svg.indexOf(QLatin1Char('<'), pos + 2);
        if (ende < 0 || (tag >= 0 && tag < ende))
        {
            zerrissen << svg.mid(pos, std::min(25, static_cast<int>((tag >= 0 ? tag : svg.size()) - pos))).trimmed() + QStringLiteral("…");
            pos += 2;
            continue;
        }
        QString name = svg.mid(pos + 2, ende - pos - 2).trimmed();
        pos = ende + 2;
        if (name.startsWith(QLatin1Char('!')))
            continue;   // Kommentar
        if (name.startsWith(QLatin1Char('#')) || name.startsWith(QLatin1Char('^')) || name.startsWith(QLatin1Char('/')) || name.startsWith(QLatin1Char('&')))
            name = name.mid(1).trimmed();
        if (name.isEmpty() || name == QStringLiteral("n") || name == QStringLiteral("N"))
            continue;
        if (!wert(ctx, name).isValid() && !unbekannt.contains(name))
            unbekannt << name;
    }
    // Text zwischen Tags, der mit "}}" beginnt ohne "{{" davor (zweite Haelfte eines zerrissenen Platzhalters)
    static const QRegularExpression reRest(QStringLiteral(">([^<{]*)\\}\\}"));
    auto it = reRest.globalMatch(svg);
    while (it.hasNext())
    {
        const QRegularExpressionMatch m = it.next();
        zerrissen << (QStringLiteral("…") + m.captured(1) + QStringLiteral("}}")).trimmed();
    }
    for (const QString &z : std::as_const(zerrissen))
        fehler(tr("Platzhalter ist zerteilt und wird nicht ersetzt: „%1“. In Inkscape den Text auswählen, im XML-Editor prüfen "
                  "und den Platzhalter in einem einzigen Textabschnitt (tspan) neu tippen.").arg(z));
    for (const QString &u : std::as_const(unbekannt))
        hinweis(tr("Platzhalter {{%1}} hat für diesen Sud keinen Wert (Tippfehler oder Wert fehlt); er bleibt leer.").arg(u));

    // Fliesstext (SVG 1.2) – nur melden, wenn er Text enthaelt (leere Reste stoeren nicht)
    static const QRegularExpression reFlow(QStringLiteral("<flowRoot.*?</flowRoot>"), QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression reTag(QStringLiteral("<[^>]*>"));
    bool fliesstext = false;
    auto fi = reFlow.globalMatch(svg);
    while (fi.hasNext())
    {
        QString inhalt = fi.next().captured(0);
        if (!inhalt.remove(reTag).simplified().isEmpty())
            fliesstext = true;
    }
    if (fliesstext)
        fehler(tr("Fließtext (Text in einem aufgezogenen Rahmen) wird nicht angezeigt. In Inkscape einfachen Text verwenden: "
                  "mit dem Textwerkzeug einmal klicken statt einen Rahmen zu ziehen (bzw. Text → In normalen Text umwandeln)."));
    static const QRegularExpression reShape(QStringLiteral("shape-inside\\s*:"));
    if (svg.contains(reShape))
        hinweis(tr("Text in einem Rahmen (shape-inside): Der automatische Zeilenumbruch fehlt in der Anzeige. Besser einfachen Text "
                   "ohne Rahmen verwenden (Text → In normalen Text umwandeln)."));
    if (svg.contains(QStringLiteral("<filter")) || svg.contains(QStringLiteral("filter:url(")) || svg.contains(QStringLiteral("filter=\"url(")))
        hinweis(tr("Filter (Unschärfe, Schatten) werden nicht angezeigt. Wenn nötig, die Grafik als Bild (PNG) einbetten."));
    if (svg.contains(QStringLiteral("<mask")) || svg.contains(QStringLiteral("mask=\"url(")) || svg.contains(QStringLiteral("mask:url(")))
        hinweis(tr("Masken werden nicht angezeigt."));
    static const QRegularExpression reStyle(QStringLiteral("style=\"[^\"]*\\{\\{"));
    if (svg.contains(reStyle))
        hinweis(tr("Ein Platzhalter steht in einem style-Attribut (z. B. fill:{{Sud.FarbeRgb}}). Inkscape verwirft solche Werte beim "
                   "Speichern; besser als eigenes Attribut fill=\"{{Sud.FarbeRgb}}\" im XML-Editor eintragen."));
    if (!svg.contains(QStringLiteral("viewBox")))
        hinweis(tr("Die Vorlage hat keine viewBox; Größe und Seitenverhältnis lassen sich nicht sicher bestimmen."));
    static const QRegularExpression reGroesse(QStringLiteral("<svg[^>]*\\swidth=\"[0-9.]+mm\""));
    if (!svg.contains(reGroesse))
        hinweis(tr("Die Breite ist nicht in mm angegeben. In Inkscape unter Datei → Dokumenteigenschaften die Einheit mm und die Etikettgröße einstellen."));

    // Bilder mit Dateipfad
    static const QRegularExpression reBild(QStringLiteral("<image[^>]*href=\"([^\"]+)\""));
    auto bi = reBild.globalMatch(svg);
    while (bi.hasNext())
    {
        const QString href = bi.next().captured(1);
        if (href.startsWith(QStringLiteral("data:")) || href.contains(QStringLiteral("{{")))
            continue;
        QString pfad = href;
        if (pfad.startsWith(QStringLiteral("file:///")))
            pfad = pfad.mid(8);
        const QFileInfo fi(QDir::isRelativePath(pfad) && !basisDir.isEmpty() ? QDir(basisDir).filePath(pfad) : pfad);
        if (!fi.exists())
            fehler(tr("Bild nicht gefunden: %1. Bilder in Inkscape einbetten (beim Import „Einbetten“) oder neben die Vorlage legen.").arg(href));
        else if (QDir::isAbsolutePath(pfad))
            hinweis(tr("Bild mit festem Pfad (%1): auf einem anderen Rechner fehlt es. Besser einbetten.").arg(href));
    }
    return l;
}

QString Etikettvorlage::getreide(const QString &name, bool *gluten, bool *erkannt)
{
    struct Art
    {
        const char *muster;
        const char *getreide;
        bool gluten;
    };
    // Reihenfolge wichtig: Buchweizen vor Weizen
    static const Art arten[] = {
        {"buchweizen|buckwheat", "Buchweizen", false},
        {"weizen|wheat", "Weizen", true},
        {"roggen|rye", "Roggen", true},
        {"dinkel|spelt", "Dinkel", true},
        {"emmer", "Emmer", true},
        {"einkorn", "Einkorn", true},
        {"hafer|\\boats?\\b", "Hafer", true},
        {"\\bmais|maize|\\bcorn\\b", "Mais", false},
        {"\\breis|\\brice\\b", "Reis", false},
        {"hirse|millet", "Hirse", false},
        {"sorghum", "Sorghum", false},
    };
    for (const Art &a : arten)
    {
        const QRegularExpression re(QString::fromLatin1(a.muster), QRegularExpression::CaseInsensitiveOption);
        if (re.match(name).hasMatch())
        {
            if (gluten)
                *gluten = a.gluten;
            if (erkannt)
                *erkannt = true;
            return QString::fromLatin1(a.getreide);
        }
    }
    if (gluten)
        *gluten = true;
    if (erkannt)
        *erkannt = false;
    return QStringLiteral("Gerste");
}

static bool geloeschtVorlage(const SqlTableModel *m, int row, int colDeleted)
{
    return m->data(m->index(row, colDeleted)).toBool();
}

Etikettvorlage::Daten Etikettvorlage::datenAusSud(Brauhelfer *bh, int sudRow)
{
    Daten d;
    if (!bh || sudRow < 0)
        return d;
    ModelSud *ms = bh->modelSud();
    const int sudId = ms->data(sudRow, ModelSud::ColID).toInt();
    ModelMalzschuettung *mm = bh->modelMalzschuettung();
    for (int r = 0; r < mm->rowCount(); ++r)
        if (!geloeschtVorlage(mm, r, ModelMalzschuettung::ColDeleted) && mm->data(r, ModelMalzschuettung::ColSudID).toInt() == sudId)
            d.malze.append({mm->data(r, ModelMalzschuettung::ColName).toString(), mm->data(r, ModelMalzschuettung::ColProzent).toDouble()});
    ModelHopfengaben *mh = bh->modelHopfengaben();
    for (int r = 0; r < mh->rowCount() && !d.hopfen; ++r)
        if (!geloeschtVorlage(mh, r, ModelHopfengaben::ColDeleted) && mh->data(r, ModelHopfengaben::ColSudID).toInt() == sudId)
            d.hopfen = true;
    ModelWeitereZutatenGaben *mw = bh->modelWeitereZutatenGaben();
    for (int r = 0; r < mw->rowCount(); ++r)
        if (!geloeschtVorlage(mw, r, ModelWeitereZutatenGaben::ColDeleted) && mw->data(r, ModelWeitereZutatenGaben::ColSudID).toInt() == sudId)
            d.zusaetze.append({mw->data(r, ModelWeitereZutatenGaben::ColName).toString(), mw->data(r, ModelWeitereZutatenGaben::ColTyp).toInt()});
    d.zucker = ms->data(sudRow, ModelSud::ColZuckerAnteil).toDouble() > 0.0;
    d.mengeL = ms->data(sudRow, ModelSud::Colerg_AbgefuellteBiermenge).toDouble();
    if (d.mengeL <= 0.0)
        d.mengeL = ms->data(sudRow, ModelSud::ColMenge).toDouble();
    if (static_cast<Brauhelfer::SudStatus>(ms->data(sudRow, ModelSud::ColStatus).toInt()) >= Brauhelfer::SudStatus::Abgefuellt)
        d.abfuelldatum = ms->data(sudRow, ModelSud::ColAbfuelldatum).toDate();
    d.bewertung = ms->data(sudRow, ModelSud::ColBewertungMittel).toInt();
    const QList<ModelSud::Flasche> fl = ModelSud::flaschenLesen(ms->data(sudRow, ModelSud::ColFlaschen).toString());
    for (const ModelSud::Flasche &f : fl)
        d.flaschen.append({f.groesse, f.anzahl});
    return d;
}

QVariantMap Etikettvorlage::kontext(const Daten &d)
{
    const QLocale loc;
    QVariantMap m;
    if (d.flascheL > 0.0)
    {
        m.insert(QStringLiteral("Flaschengroesse"), loc.toString(d.flascheL, 'f', std::fabs(d.flascheL * 10.0 - std::round(d.flascheL * 10.0)) < 1e-6 ? 1 : 2));
        if (d.mengeL > 0.0 && d.flaschen.isEmpty())
            m.insert(QStringLiteral("Flaschen"), QString::number(static_cast<int>(std::floor(d.mengeL / d.flascheL + 1e-6))));
    }
    // ext-s20: abgefuellte Flaschen des Suds (Reiter Abfuellen)
    if (!d.flaschen.isEmpty())
    {
        QList<ModelSud::Flasche> fl;
        for (const auto &f : d.flaschen)
            fl.append(ModelSud::Flasche{f.first, f.second});
        m.insert(QStringLiteral("Flaschen"), QString::number(ModelSud::flaschenAnzahl(fl)));
        m.insert(QStringLiteral("FlaschenListe"), ModelSud::flaschenAnzeige(fl));
    }
    if (d.abfuelldatum.isValid() && d.mhdMonate > 0)
    {
        const QDate mhd = d.abfuelldatum.addMonths(d.mhdMonate);
        m.insert(QStringLiteral("MHD"), loc.toString(mhd, QLocale::ShortFormat));
        m.insert(QStringLiteral("MHDMonat"), mhd.toString(QStringLiteral("MM.yyyy")));
    }
    if (d.bewertung > 0)
    {
        const int b = qBound(1, d.bewertung, 5);
        m.insert(QStringLiteral("Sterne"), QString(b, QChar(0x2605)) + QString(5 - b, QChar(0x2606)));
    }

    // Zutatenliste: Wasser, Getreide (nach Anteil), weitere Zutaten, Zucker, Hopfen, Hefe
    QStringList allergene;
    auto allergen = [&](const QString &a) {
        if (!allergene.contains(a))
            allergene.append(a);
    };
    struct GetreideZutat
    {
        QString zutat;
        QString allergen; // leer = glutenfrei
        double anteil;
    };
    QList<GetreideZutat> getreideListe;
    for (const auto &malz : d.malze)
    {
        bool gluten = true;
        const QString g = getreide(malz.first, &gluten);
        const bool flocken = malz.first.contains(QStringLiteral("flocken"), Qt::CaseInsensitive)
                             || malz.first.contains(QStringLiteral("flake"), Qt::CaseInsensitive);
        QString stamm = g == QStringLiteral("Gerste") ? QStringLiteral("Gersten") : g;
        QString zutat = stamm + (flocken ? QStringLiteral("flocken") : QStringLiteral("malz"));
        if (gluten)
            zutat = zutat.toUpper();
        bool vorhanden = false;
        for (GetreideZutat &e : getreideListe)
            if (e.zutat == zutat)
            {
                e.anteil += malz.second;
                vorhanden = true;
            }
        if (!vorhanden)
            getreideListe.append({zutat, gluten ? g : QString(), malz.second});
    }
    std::stable_sort(getreideListe.begin(), getreideListe.end(), [](const GetreideZutat &a, const GetreideZutat &b) { return a.anteil > b.anteil; });
    QStringList liste{tr("Wasser")};
    for (const GetreideZutat &e : std::as_const(getreideListe))
    {
        liste.append(e.zutat);
        if (!e.allergen.isEmpty())
            allergen(e.allergen);
    }
    bool hopfen = d.hopfen;
    auto enthalten = [&](const QString &s) {
        for (const QString &e : std::as_const(liste))
            if (e.compare(s, Qt::CaseInsensitive) == 0)
                return true;
        return false;
    };
    for (const auto &z : d.zusaetze)
    {
        const auto typ = static_cast<Brauhelfer::ZusatzTyp>(z.second);
        if (typ == Brauhelfer::ZusatzTyp::Hopfen)
        {
            hopfen = true;
            continue;
        }
        if (typ == Brauhelfer::ZusatzTyp::Wasseraufbereiung || typ == Brauhelfer::ZusatzTyp::Klaermittel || z.first.trimmed().isEmpty())
            continue;
        QString name = z.first.trimmed();
        bool gluten = false, erkannt = false;
        const QString g = getreide(name, &gluten, &erkannt);
        if (erkannt && gluten)
        {
            allergen(g);
            name = name.toUpper();
        }
        if (QRegularExpression(QStringLiteral("laktose|lactose|milchzucker"), QRegularExpression::CaseInsensitiveOption).match(name).hasMatch())
        {
            allergen(tr("Milch"));
            name = name.toUpper();
        }
        if (!enthalten(name))
            liste.append(name);
    }
    if (d.zucker && !enthalten(tr("Zucker")))
        liste.append(tr("Zucker"));
    if (hopfen)
        liste.append(tr("Hopfen"));
    liste.append(tr("Hefe"));
    if (!d.malze.isEmpty())
        m.insert(QStringLiteral("Zutaten"), liste.join(QStringLiteral(", ")));
    if (!allergene.isEmpty())
        m.insert(QStringLiteral("Allergene"), allergene.join(QStringLiteral(", ")));
    return m;
}
