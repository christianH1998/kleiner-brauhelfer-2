#ifndef BRAUABLAUF_H
#define BRAUABLAUF_H

#include "kleiner-brauhelfer-core_global.h"
#include <QCoreApplication>
#include <QDateTime>
#include <QList>
#include <QString>
#include <QVariant>
#include <QVector>

class Brauhelfer;

// Interaktiver Braumodus (ext-s16): Schrittliste eines Suds, Zeitplan, Einplanung der
// Nebenaufgaben in Wartezeiten und Rekonstruktion des Laufzustands aus dem Brauprotokoll.
// Rein lesend auf den Modellen; geschrieben wird nur ueber Messwerte (GUI, Undo).
// Fachliche Beschreibung: doc/braumeister-spezifikation.md, Abschnitte 5 und 6.
class LIB_EXPORT Brauablauf
{
    Q_DECLARE_TR_FUNCTIONS(Brauablauf)

public:

    enum class Phase { Start, Hauptguss, Maischen, Laeutern, Kochen, Whirlpool, Kuehlen, Anstellen, Abschluss };
    enum class Art { Messung, Handlung, Aufheizen, Countdown, Stoppuhr };
    // Getriggerte Zwischenmessungen waehrend des Schritts
    enum class Trigger { Keiner, Rast, Aufheizen, Kuehlen, Nachguss };
    enum Hilfe { HilfeKeine, HilfeVolumen, HilfeVolumenSudpfanne, HilfeExtrakt };

    struct Einstellungen
    {
        double aufheizrate = 1.0;          // K/min (Maische, Wasser)
        double leitungswasser = 12.0;      // °C, Planungsannahme ohne Messung
        double wuerzeStart = 75.0;         // °C, Planungsannahme Pfannevollwuerze
        double richtzeitHandgriff = 5.0;   // min
        double richtzeitLaeutern = 60.0;   // min
        double richtzeitKuehlen = 30.0;    // min
        double laeuterruhe = 30.0;         // min
        double nachgussTemperatur = 78.0;  // °C
        double anstellTemperatur = 20.0;   // °C
        double toleranz = 1.0;             // K
        double kontrolleAbstand = 15.0;    // min, 0 = aus
        double puffer = 5.0;               // min je Wartefenster
        double rehydrierzeit = 30.0;       // min
        bool nachgussSeparat = true;
        bool jodprobe = true;
        bool farbmalzInLaeuterruhe = true; // spaete Malzzugabe am Ende des Maischplans in der Laeuterruhe
        QList<int> nebenaufgabenAus;       // abgeschaltete Nebenaufgaben (k)
    };

    struct Eingabe
    {
        int schritt;
        int groesse;
        QString text;
        QString einheit;
        int dezimalen;
        QVariant soll;
        int hilfe;
        int methode;
        bool zwischenwert;   // als Zwischenwert anhaengen (GroesseZwischenwert)
        QString bemerkung;   // Bemerkung des Zwischenwerts
    };

    struct Soll
    {
        QString text;
        QString wert;
    };

    struct Schritt
    {
        QString id;                 // stabiler Schluessel, z. B. "m2.rast"
        Phase phase;
        Art art;
        QString titel;
        QString anweisung;
        QString hinweis;            // Tipp (z. B. Warmwasser)
        QString knopf;              // Text des Hauptknopfs
        QList<Soll> soll;
        QList<Eingabe> eingaben;    // werden beim Quittieren geschrieben
        double solldauer = 0.0;     // min (Countdown, Soll-Aufheizzeit); 0 = keine
        double richtzeit = 0.0;     // min fuer den Zeitplan, wenn keine Solldauer
        double zieltemperatur = -1.0;
        double starttemperatur = -1.0;
        bool fenster = false;       // Wartefenster fuer Nebenaufgaben
        int beginnSchritt = -1;
        int beginnGroesse = -1;
        int dauerSchritt = -1;
        int dauerGroesse = -1;
        int kontrollSchritt = -1;   // Schritt-Code fuer Zwischenwerte
        int quittungSchritt = -1;   // ext-s20: Quittung als Zeitstempel (GroesseBeginn), z. B. SchrittAnlage
        Trigger trigger = Trigger::Keiner;
        bool abschluss = false;     // letzter Schritt ("Sud gebraut")
        // Zugabe waehrend des Schritts (Farbmalz in der Laeuterruhe): Erinnerung nach zugabeNach min,
        // Quittung = Beginn des Maischschritts zugabeSchritt, beim Quittieren des Schritts dessen Rastdauer
        int zugabeSchritt = -1;
        double zugabeNach = 0.0;
        QString zugabeText;
        // ext-s18c: Brauschritt der Heizquellen (ModelGeraete::Einsatz*), 0 = keine Heizung;
        // Gefaessvolumen fuer die Neuberechnung des Aufheizens mit anderer Leistung
        int heizBit = 0;
        double heizVolumen = 0.0;
        double planDauer() const { return solldauer > 0.0 ? solldauer : richtzeit; }
        bool hatTimer() const { return beginnSchritt >= 0; }
    };

    struct Nebenaufgabe
    {
        int k;                 // Nummer (Quittung: SchrittNebenaufgabe + k)
        QString text;
        double dauer;          // min
        int fenster;           // Index des Schritts, in dem die Aufgabe erscheint
        int bis;               // Index des Schritts, vor dem sie erledigt sein muss
        bool zeitgebunden;
        QDateTime faellig;     // spaetester Beginn (zeitgebunden)
        bool knapp;            // kein Fenster mit genug Zeit
    };

    // Erinnerung (ext-s16b): Gabe oder zeitgebundene Nebenaufgabe mit Faelligkeit
    struct Ereignis
    {
        int schritt;           // Quittungs-Code (SchrittHopfengabe/SchrittZutat/SchrittNebenaufgabe + n), Groesse Beginn
        QString text;
        int bezug;             // Index des Schritts, ab dessen Beginn die Erinnerung gilt
        QDateTime faellig;
    };

    struct Stand
    {
        int aktuell = 0;
        QDateTime beginn;      // Beginn des aktuellen Schritts (ungueltig = noch nicht gestartet)
        bool laeuft = false;   // Timer des aktuellen Schritts laeuft
        bool hatProtokoll = false;
    };

    // Hopfen-Stueckelung (Abwiegen mit Resthopfen): je Gabe vorhandene Chargen (Menge, Alpha) und eine
    // Charge zum Auffuellen mit bekanntem Alpha, deren Menge berechnet wird.
    // Modus "gleiche Bitterkeit" (Dreisatz ueber Alpha): gleiche Alpha-Menge (g·%) wie im Rezept -> gleiche IBU.
    // Modus "gleiche Menge" (Aroma): gleiche Gesamtmenge wie im Rezept.
    // Modus "gleiches Aroma" (Dreisatz ueber Gesamtoel ml/100 g): gleiche Oelmenge wie im Rezept;
    // unbekanntes Oel (0) = wie die Rezept-Charge, ohne Oelangaben also wie "gleiche Menge".
    // Die IBU-Abweichung der Aroma-Modi kann ueber die Bittergaben (Vorderwuerze/ab 30 min Kochzeit,
    // im Dreisatz-Modus) ausgeglichen werden, anteilig nach deren IBU.
    struct Charge
    {
        double menge;          // g
        double alpha;          // %
        double oel = 0.0;      // Gesamtoel ml/100 g, 0 = unbekannt
    };
    enum Stueckelung { StueckelungBitterkeit, StueckelungMenge, StueckelungOel };
    struct Hopfenposten
    {
        int index = -1;        // Index der Hopfengabe im Sud (Quittung SchrittHopfengabe + index)
        QString name;
        QString zeitpunkt;     // Text, z. B. "Kochen 60 min"
        double menge = 0.0;    // g laut Rezept
        double alpha = 0.0;    // % laut Rezept
        double ibu = 0.0;      // IBU-Anteil laut Rezept
        int modus = StueckelungMenge;
        bool kochgabe = false; // Bittergabe nach Zeitpunkt (Vorderwuerze oder >= 30 min): nimmt den Ausgleich auf
        QList<Charge> chargen; // vorhandene Chargen (z. B. Resthopfen)
        double alphaRest = 0.0;// Alpha der Charge zum Auffuellen
        double oelRezept = 0.0;// Gesamtoel der Rezept-Charge ml/100 g (Modus Oel), 0 = unbekannt
        double oelRest = 0.0;  // Gesamtoel der Charge zum Auffuellen, 0 = unbekannt
        // Ergebnis
        double mengeRest = 0.0;
        double ibuIst = 0.0;
        bool zuViel = false;   // vorhandene Chargen allein liefern schon mehr als das Ziel
    };
    static QList<Hopfenposten> hopfenposten(Brauhelfer *bh, int sudRow);
    // rechnet mengeRest/ibuIst; Rueckgabe: IBU-Abweichung gesamt (Ist - Rezept)
    static double stueckeln(QList<Hopfenposten> &posten, bool ausgleich);
    // Abwiegeliste als Text (Schuettung k = 1, Hopfen/Zutaten k = 2, nur Zutaten k = 3, Hefe k = 10); leer = keine Liste
    static QString abwiegeliste(Brauhelfer *bh, int sudRow, int k);

    static QList<Schritt> erzeugen(Brauhelfer *bh, int sudRow, const Einstellungen &e);

    // Geplanter Beginn je Schritt; erledigte/laufende Schritte mit tatsaechlichen Zeiten
    static QVector<QDateTime> zeitplan(const QList<Schritt> &schritte, Brauhelfer *bh, const QVariant &sudId,
                                       int aktuell, const QDateTime &beginnAktuell, const QDateTime &jetzt);

    static QList<Nebenaufgabe> nebenaufgaben(const QList<Schritt> &schritte, const QVector<QDateTime> &plan,
                                             Brauhelfer *bh, int sudRow, const Einstellungen &e);

    // Gaben waehrend Kochen/Whirlpool und zeitgebundene Nebenaufgaben, nach Faelligkeit sortiert
    static QList<Ereignis> ereignisse(const QList<Schritt> &schritte, const QVector<QDateTime> &plan,
                                      const QList<Nebenaufgabe> &neben, Brauhelfer *bh, int sudRow);
    // Verlaengerung [min] eines laufenden Countdowns (gespeichert als Sollwert der Beginn-Zeile)
    static double verlaengerung(const Schritt &s, Brauhelfer *bh, const QVariant &sudId);
    // Kurzbezeichnung einer Nebenaufgabe k (Protokoll)
    static QString nebenaufgabeText(int k);

    static Stand fortsetzen(const QList<Schritt> &schritte, Brauhelfer *bh, const QVariant &sudId);

    // Beginn eines Schritts laut Protokoll (ungueltig, wenn nicht gestartet)
    static QDateTime beginn(const Schritt &s, Brauhelfer *bh, const QVariant &sudId);
    // Hat der Schritt Eintraege im Protokoll?
    static bool hatSpur(const Schritt &s, Brauhelfer *bh, const QVariant &sudId);
    static QString phaseText(Phase phase);
    static QString artText(Art art);
};

#endif // BRAUABLAUF_H
