#ifndef BIERCALC_H
#define BIERCALC_H

// auskommentieren falls nicht als teil von kleiner-brauhelfer-core kompiliert
#include "kleiner-brauhelfer-core_global.h"
#include <limits>

#ifdef QT_CORE_LIB
  #include <QObject>
#else
  #define Q_OBJECT
  #define Q_ENUM(x)
  #define Q_INVOKABLE
#endif

#ifndef LIB_EXPORT
  #define LIB_EXPORT
#endif

/**
 * @brief Berechnungen rund um die Bierherstellung
 * @note Wird von QObject abgeleitet, damit die Klasse in QML aufgerufen werden kann
 */
#ifdef QT_CORE_LIB
class LIB_EXPORT BierCalc : public QObject
#else
class LIB_EXPORT BierCalc
#endif
{
    Q_OBJECT

public:

    /**
     * @brief Formeln für die Umrechnung von Brix [°brix] nach Plato [°P] bei vergärter Würze.
     */
    enum FormulaBrixToPlato
    {
        Terrill = 0,
        TerrillLinear = 1,
        Standard = 2,
        Novotny = 3
    };
    Q_ENUM(FormulaBrixToPlato)

    /**
     * @brief Umrechnungsfaktor von Plato [°P] nach Brix [°brix], da Bierwürze
     * keine reine Saccharoselösung ist
     * @note Zwischen 1.02 und 1.06 je nach Literaturangabe, meist 1.03
     */
    static double faktorPlatoToBrix;

    /**
     * @brief Ein kg Malzschrot verdrängt eingemaischt je nach
     * Feinheitsgrad der Schrotung ein Volumen von 0,65 bis 0,8 l Wasser.
     * Näherungsweise rechnet man mit 0.75 l Wasserverdrängung pro kg Malzschrot.
     */
    static constexpr double MalzVerdraengung = 0.75;

    /**
     * @brief Ballingkonstante
     */
    static constexpr double Balling = 2.0665;

    /**
     * @brief Spezifische Wärmekapazität von Wasser [kJ/(kg*°C)]
     */
    static constexpr double cWasser = 4.2;

    /**
     * @brief Spezifische Wärmekapazität von Malz [kJ/(kg*°C)]
     */
    static constexpr double cMalz = 1.7;

public:

    /**
     * @brief Umrechnung von Refraktometerwert [°brix] nach plato [°P]
     * @note 1°Plato = 1g Saccharose / 100g Saccharoselösung
     * @param brix Refraktometerwert [°brix]
     * @return Plato [°P]
     */
    Q_INVOKABLE static double brixToPlato(double brix);

    /**
     * @brief Umrechnung von Refraktometerwert [°brix] nach plato [°P]
     * @note 1°Plato = 1g Saccharose / 100g Saccharoselösung
     * @param plato Plato [°P]
     * @return Refraktometerwert [°brix]
     */
    Q_INVOKABLE static double platoToBrix(double plato);

    /**
     * @brief Umrechnung von Refraktometerwert [°brix] nach spezifische Dichte [g/ml]
     * @param sw Stammwürze [°P]
     * @param brix Refraktometerwert [°brix]
     * @param formel Benutze Umrechnungsformel
     * @return Spezifische Dichte [g/ml]
     */
    Q_INVOKABLE static double brixToDichte(double sw, double brix, BierCalc::FormulaBrixToPlato formel);

    /**
     * @brief Umrechnung spezifische Dichte bei 20°C [g/ml] nach plato [°P]
     * @note 1°Plato = 1g Saccharose / 100g Saccharoselösung
     * @param sg Spezifische Dichte [g/ml]
     * @return Plato [°P]
     */
    Q_INVOKABLE static double dichteToPlato(double sg);

    /**
     * @brief Umrechnung plato [°P] nach spezifische Dichte bei 20°C [g/ml]
     * @note 1°Plato = 1g Saccharose / 100g Saccharoselösung
     * @param plato Plato [°P]
     * @return Spezifische Dichte [g/ml]
     */
    Q_INVOKABLE static double platoToDichte(double plato);

    /**
     * @brief Spezifische Dichte bei temperatur T
     * @param plato
     * @param T
     * @param Tcalib
     * @return
     */
    Q_INVOKABLE static double spindelKorrektur(double plato, double T, double Tcalib = 20.0);

    /**
     * @brief Tatsächlicher Restextrakt (Alkohol-korrigiert) [°P]
     * @param sw Stammwürze [°P]
     * @param sre Scheinbarer Restextrakt [°P]
     * @return Tatsächlicher Restextrakt [°P]
     */
    Q_INVOKABLE static double toTRE(double sw, double sre);

    /**
     * @brief Scheinbarer Restextrakt (Alkohol-verfälscht) [°P]
     * @param sw Stammwürze [°P]
     * @param tre TatsächlicherScheinbarer Restextrakt [°P]
     * @return Scheinbarer Restextrakt [°P]
     */
    Q_INVOKABLE static double toSRE(double sw, double tre);

    /**
     * @brief Vergärungsgrad [%]
     * @param sw Stammwuerze [°P]
     * @param re Restextrakt [°P]
     * @return Vergärungsgrad [%]
     */
    Q_INVOKABLE static double vergaerungsgrad(double sw, double re);

    /**
     * @brief sreAusVergaerungsgrad
     * @param sw
     * @param vg
     * @return
     */
    Q_INVOKABLE static double sreAusVergaerungsgrad(double sw, double vg);

    /**
     * @brief Alkohol [vol%]
     * @param sw Stammwürze [°P]
     * @param sre Scheinbarer Restextrakt [°P]
     * @return Alkohol [vol%]
     */
    Q_INVOKABLE static double alkohol(double sw, double sre, double alcZusatz = 0);

    /**
     * @brief alkoholVonZucker
     * @param m
     * @return
     */
    Q_INVOKABLE static double alkoholVonZucker(double m);

    /**
     * @brief CO2 Gehalt bei bestimmentem Druck und bestimmter Temperatur [g/l]
     * @param p Druck [bar]
     * @param T Temperatur [°C]
     * @return CO2 Gehalt [g/l]
     */
    Q_INVOKABLE static double co2(double p, double T);

    /**
     * @brief Druck bei bestimmentem CO2 Gehalt und bestimmter Temperatur [bar]
     * @param co2 CO2 Gehalt [g/l]
     * @param T Temperatur [°C]
     * @return Druck [bar]
     */
    Q_INVOKABLE static double p(double co2, double T);

    /**
     * @brief Gruenschlauchzeitpunkt [°P]
     * @param co2Soll Soll CO2 Gehalt [g/l]
     * @param sw Stammwuerze [°P]
     * @param sreSchnellgaerprobe Scheinbarer Restextrakt Schnellgaerprobe [°P]
     * @param T Temperatur Jungbier [°C]
     * @return Gruenschlauchzeitpunkt [°P]
     */
    Q_INVOKABLE static double gruenschlauchzeitpunkt(double co2Soll, double sw, double sreSchnellgaerprobe, double T);

    /**
     * @brief spundungsdruck Spundungsdruck [bar]
     * @param co2Soll Soll CO2 Gehalt [g/l]
     * @param T Temperatur Jungbier [°C]
     * @return Spundungsdruck [bar]
     */
    Q_INVOKABLE static double spundungsdruck(double co2Soll, double T);

    /**
     * @brief co2Noetig
     * @param co2Soll
     * @param sw
     * @param sreSchnellgaerprobe
     * @param sreJungbier
     * @param T
     * @return
     */
    Q_INVOKABLE static double co2Noetig(double co2Soll, double sw, double sreSchnellgaerprobe, double sreJungbier, double T);

    /**
     * @brief wuerzeCO2Potential
     * @param sw
     * @param tre
     * @return
     */
    Q_INVOKABLE static double co2Vergaerung(double sw, double tre);

    /**
     * @brief zuckerCO2Potential
     * @return
     */
    Q_INVOKABLE static double co2Zucker();

    /**
     * @brief Benoetigte Speise fuer Karbonisierung [L/L]
     * @param co2Soll Soll CO2 Gehalt [g/l]
     * @param sw Stammwuerze [°P]
     * @param sreSchnellgaerprobe Scheinbarer Restextrakt Schnellgaerprobe [°P]
     * @param sreJungbier Scheinbarer Restextrakt Jungbier [°P]
     * @param T Temperatur Jungbier [°C]
     * @return Speisemenge [L/L]
     */
    Q_INVOKABLE static double speise(double co2Soll, double sw, double sreSchnellgaerprobe, double sreJungbier, double T);

    /**
     * @brief zucker
     * @param co2Soll
     * @param sw
     * @param sreSchnellgaerprobe
     * @param sreJungbier
     * @param T
     * @return
     */
    Q_INVOKABLE static double zucker(double co2Soll, double sw, double sreSchnellgaerprobe, double sreJungbier, double T);

    /**
     * @brief Dichte von Wasser bei gegebenen Temperatur
     * @param T Temperatur [°C]
     * @return Dichte [kg/l]
     */
    Q_INVOKABLE static double dichteWasser(double T);

    /**
     * @brief Berechnet das Volumen von Wasser bei einer andere Temperatur
     * @param T1 Temperatur 1 [°C]
     * @param T2 Temperatur 2 [°C]
     * @param V1 Volumen bei Temperatur 1 [L]
     * @return Volumen bei Temperatur 2 [L]
     */
    Q_INVOKABLE static double volumenWasser(double T1, double T2, double V1);

    /**
     * @brief Berechnet die Verdampfungsziffer
     * @param V1 Anfangsvolumen [L]
     * @param V2 Endvolumen [L]
     * @param t Kochzeit [min]
     * @return Verdampfungsziffer [%]
     */
    Q_INVOKABLE static double verdampfungsziffer(double V1, double V2, double t);

    /**
     * @brief Berechnet die Verdampfungsrate
     * @param V1 Anfangsvolumen [L]
     * @param V2 Endvolumen [L]
     * @param t Kochzeit [min]
     * @return Verdampfungsrate [l/h]
     */
    Q_INVOKABLE static double verdampfungsrate(double V1, double V2, double t);

    /**
     * @brief Berechnet die Sudhausausbeute
     * @param sw Stammwürze [°P]
     * @param V Volumen bei 20°C [L]
     * @param schuettung Schüttung [kg]
     * @return Sudhausausbeute [%]
     */
    Q_INVOKABLE static double sudhausausbeute(double sw, double sw_dichte, double V, double schuettung);

    /**
     * @brief Berechnet die nötige Schüttung
     * @param sw Stammwürze [°P]
     * @param V Volumen bei 20°C [L]
     * @param sudhausausbeute Sudhausausbeute [%]
     * @return Schüttung [kg]
     */
    Q_INVOKABLE static double schuettung(double sw, double sw_dichte, double V, double sudhausausbeute);

    /**
     * @brief Umkehrung von schuettung(): Stammwürzeanteil des Malzes aus der Schüttung (ext-s09)
     * @param schuettung Schüttung [kg]
     * @param swZusatzDichte Extraktanteil weiterer Zutaten, der in die Dichte eingeht [°P]
     *        (sw_dichte = sw + swZusatzDichte, wie in ModelSud::update())
     * @param V Volumen bei 20°C [L]
     * @param sudhausausbeute Sudhausausbeute [%]
     * @return Stammwürzeanteil des Malzes [°P], so dass schuettung(sw, sw + swZusatzDichte, V, sha) = schuettung
     */
    Q_INVOKABLE static double swAusSchuettung(double schuettung, double swZusatzDichte, double V, double sudhausausbeute);

    /**
     * @brief Benötigte Wassermenge, um Sollstammwürze zu erreichen
     * @param swIst Iststammwürze [°P]
     * @param swSoll Sollstammwürze [°P]
     * @param swWasser Glattwasserstammwürze [°P]
     * @param menge Volumen [L]
     * @return Verschneidung [L]
     */
    Q_INVOKABLE static double verschneidung(double swIst, double swSoll, double swWasser, double menge);

    /**
     * @brief BierCalc::tinseth
     * @param t
     * @param sw
     * @return
     */
    Q_INVOKABLE static double tinseth(double t, double sw);

    /**
     * @brief Relative Isomerisierungsrate bei Temperatur T gegenueber 100 °C (ext-s11)
     * 0,046 * e^(0,031 * T) wie bisher fuer die Nachisomerisierung (80 °C -> 0,549);
     * unter 80 °C keine Isomerisierung (bisherige Annahme des Programms).
     * @param T Temperatur [°C]
     * @return Faktor (100 °C ~ 1,02)
     */
    Q_INVOKABLE static double isomerisierungsrate(double T);

    /**
     * @brief Whirlpool/Absetzen nach Kochende mit Abkuehlkurve (ext-s11)
     * Waermebilanz des offenen (oder abgedeckten) runden Topfs ab 100 °C, Euler-Schritte 6 s:
     *  - Verdunstung offene Oberflaeche: q = 0,089 kW/(m²·kPa) * (p_s(T) - p_Luft)
     *    (ASHRAE-Beckenformel fuer ruhende Luft, hier bis Siedetemperatur extrapoliert [U])
     *  - Konvektion h = 1,31 * dT^(1/3) W/(m²·K), Strahlung Oberflaeche eps 0,95, Topf/Deckel eps 0,3
     *  - Wand nur benetzte Hoehe, Boden wie Wand; Waermekapazitaet Wuerze 4,19 kJ/(L·K)
     *  - faktor skaliert den Waermeverlust (Kalibrierung der Anlage, 1 = unkalibriert)
     * @param volumen Wuerzemenge nach Kochende [L]
     * @param durchmesser Topfdurchmesser [cm]
     * @param tAussen Aussentemperatur [°C]
     * @param deckel true = Topf abgedeckt (keine Verdunstung nach aussen)
     * @param faktor Korrekturfaktor Waermeverlust [-]
     * @param tVon Beginn [min nach Kochende]
     * @param tBis Ende [min nach Kochende]
     * @param temperaturEnde optional: Temperatur bei tBis [°C]
     * @return wirksame Kochminuten (Integral der Isomerisierungsrate) zwischen tVon und tBis
     */
    static double whirlpoolMinuten(double volumen, double durchmesser, double tAussen, bool deckel, double faktor,
                                   double tVon, double tBis, double* temperaturEnde = nullptr);

    /**
     * @brief Farbausbeute eines spaet zugegebenen Malzes (ext-s12b, Annahme, ungeprueft)
     * @details f(t) = 1 - e^(-t/tau): Anteil der Malzfarbe, der bei einer Kontaktzeit t
     * in die Wuerze uebergeht. tau <= 0 bedeutet volle Ausbeute.
     * @param t Kontaktzeit [min]
     * @param tau Zeitkonstante [min] (Richtwert 10 min)
     * @return Farbausbeute [0..1]
     */
    Q_INVOKABLE static double farbausbeute(double t, double tau);

    /**
     * @brief mischungstemperaturTm
     * @param m1
     * @param c1
     * @param T1
     * @param m2
     * @param c2
     * @param T2
     * @return
     */
    Q_INVOKABLE static double mischungstemperaturTm(double m1, double c1, double T1, double m2, double c2, double T2);

    /**
     * @brief mischungstemperaturT2
     * @param Tm
     * @param m1
     * @param c1
     * @param T1
     * @param m2
     * @param c2
     * @return
     */
    Q_INVOKABLE static double mischungstemperaturT2(double Tm, double m1, double c1, double T1, double m2, double c2);

    /**
     * @brief mischungstemperaturM2
     * @param Tm
     * @param m1
     * @param c1
     * @param T1
     * @param c2
     * @param T2
     * @return
     */
    Q_INVOKABLE static double mischungstemperaturM2(double Tm, double m1, double c1, double T1, double c2, double T2);

    /**
     * @brief cMaische
     * @param m_malz
     * @param V_wasser
     * @return
     */
    Q_INVOKABLE static double cMaische(double m_malz, double V_wasser);

    /**
     * @brief phMalz
     * @param farbe
     * @return
     */
    Q_INVOKABLE static double phMalz(double farbe);

    /**
     * @brief phMalzCarafa
     * @param farbe
     * @return
     */
    Q_INVOKABLE static double phMalzCarafa(double farbe);

    /**
     * @brief phMalzRoest
     * @param farbe
     * @return
     */
    Q_INVOKABLE static double phMalzRoest(double farbe);

    /**
     * @brief hauptfussFaktor
     * @param ebc
     * @return
     */
    Q_INVOKABLE static double hauptgussFaktor(double ebc);

    /**
     * @brief Farbe im RGB Raum
     * @param ebc EBC Farbwert [EBC]
     * @return Farbwert im RGB Raum
     */
    Q_INVOKABLE static unsigned int ebcToColor(double ebc);

    /**
     * @brief Aufheizdauer aus effektiver Heizleistung (ext-s14b)
     * @param V Fluessigkeitsmenge [L] (~ kg Wasser)
     * @param dT Temperaturdifferenz [K]
     * @param kW effektive Heizleistung (inkl. Verluste) [kW]
     * @return Dauer [min]; Waermekapazitaet Wasser cWasser (4,2 kJ/(kg*K))
     */
    Q_INVOKABLE static double aufheizdauerLeistung(double V, double dT, double kW);

    /**
     * @brief Effektive Heizleistung aus einer gemessenen Aufheizzeit (ext-s14b)
     * @param V Fluessigkeitsmenge [L]
     * @param dT Temperaturdifferenz [K]
     * @param minuten gemessene Dauer [min]
     * @return Leistung [kW]
     */
    Q_INVOKABLE static double heizleistung(double V, double dT, double minuten);

    // ---------------------------------------------------------------------------------------
    // Waermemodelle fuer Behaelter (ext-s18c, Konzept konzept-vorbereitung-ausruestung.md 4.2/4.3)
    // Grundlage ist das Whirlpool-Modell aus ext-s11 (Verdunstung, Konvektion, Strahlung).
    // ---------------------------------------------------------------------------------------

    // Runder Behaelter mit Fuellung
    struct Gefaess
    {
        double volumen = 0.0;       // Fuellung [L]
        double durchmesser = 0.0;   // Innendurchmesser [cm]
        bool deckel = false;        // abgedeckt (keine Verdunstung)
        double emissionsgrad = 0.3; // Wand/Deckel: Metall 0,3, Kunststoff/Emaille/Glas 0,9
    };

    /**
     * @brief Waermeverlust eines Gefaesses bei Temperatur T [W]
     * @param verdunstung false = ohne Verdunstung der offenen Oberflaeche (Kochen: die Verdampfung
     *        wird getrennt aus der Verdampfungsrate gerechnet)
     */
    static double waermeverlust(double T, const Gefaess &g, double tAussen, bool verdunstung = true);

    /**
     * @brief Temperatur nach freier Abkuehlung (Euler-Schritte 6 s)
     * @param faktor Korrekturfaktor Waermeverlust (Kalibrierung, 1 = unkalibriert)
     */
    static double abkuehlen(double T0, double minuten, const Gefaess &g, double tAussen, double faktor = 1.0);

    /**
     * @brief Dauer der freien Abkuehlung von T0 bis tZiel [min]; -1 = nicht innerhalb maxMinuten
     */
    static double abkuehlDauer(double T0, double tZiel, const Gefaess &g, double tAussen, double faktor = 1.0,
                               double maxMinuten = 4320.0);

    /**
     * @brief Aufheizdauer mit Waermeverlusten: C·dT/dt = P − Verlust(T) [min]
     * @param kW effektive Heizleistung [kW]
     * @param cZusatz zusaetzliche Waermekapazitaet [kJ/K] (z. B. Malz 1,7 kJ/(kg·K), Annahme [U])
     * @return Dauer [min]; -1 = Ziel wird nicht erreicht (Leistung <= Verlust) bzw. nicht in 600 min
     */
    static double aufheizdauer(double T0, double tZiel, double kW, const Gefaess &g, double tAussen,
                               double cZusatz = 0.0, double faktor = 1.0);

    /**
     * @brief Leistung, um mit der Verdampfungsrate zu kochen [kW]
     * Verdampfung [L/h] · 2257 kJ/kg / 3600 + Verlust bei 100 °C ohne Verdunstung
     */
    static double leistungKochen(double verdampfung, const Gefaess &g, double tAussen, double faktor = 1.0);

    /**
     * @brief Verdampfungsrate bei gegebener Kochleistung [L/h] (Umkehrung von leistungKochen, >= 0)
     */
    static double verdampfungBeiLeistung(double kW, const Gefaess &g, double tAussen, double faktor = 1.0);

    // ---------------------------------------------------------------------------------------
    // DMS-Schaetzung (ext-s18c, Konzept Abschnitt 8; Groessenordnungen, Annahmen [U])
    // ---------------------------------------------------------------------------------------

    /**
     * @brief SMM-Gehalt (DMS-Vorlaeufer) eines Malzes aus der Farbe [mg/kg]
     * <= 4 EBC: 4 (Pilsner), 7 EBC: 1,5, >= 15 EBC: 0,5; dazwischen linear [S/U]
     */
    Q_INVOKABLE static double smmMalz(double ebc);

    /**
     * @brief Geschwindigkeitskonstante SMM -> DMS [1/min]
     * Halbwertszeit 38 min bei 100 °C, Arrhenius E_a = 124 kJ/mol; unter 70 °C vernachlaessigt
     */
    Q_INVOKABLE static double smmRate(double T);

    struct DmsEingabe
    {
        double potential = 0.0;      // SMM in der Wuerze als DMS-Aequivalent [µg/L]
        double kochdauer = 60.0;     // [min]
        double sprudelnd = 1.0;      // 1 = sprudelnd kochen, 0 = nur am Sieden (Austreiben langsam)
        double whirlpool = 0.0;      // Ruhe nach Kochende [min]
        Gefaess topf;                // Topf waehrend der Whirlpoolruhe (Deckel ja/nein)
        bool kuehler = true;         // mit Kuehler: in kuehlMinuten linear unter 60 °C
        double kuehlMinuten = 10.0;
        Gefaess behaelter;           // ohne Kuehler: Behaelter mit Fuellung nach Aufteilung
        double deckelAb = std::numeric_limits<double>::quiet_NaN();   // ohne Kuehler: offen bis zu dieser Temperatur [°C], NaN = sofort zu
        double tAussen = 20.0;
        double faktor = 1.0;         // Korrektur Waermeverlust
        double umfuellVerlust = 3.0; // ohne Kuehler: Temperaturverlust beim Ausschlagen [K], Annahme [U]
    };

    struct DmsErgebnis
    {
        double wuerze = 0.0;         // DMS in der Wuerze vor der Gaerung [µg/L]
        double bierMin = 0.0;        // im Bier nach Austreiben durch die Gaerung (−60 %) [µg/L]
        double bierMax = 0.0;        // im Bier (−30 %) [µg/L]
        double ausschlagTemperatur = 0.0; // Temperatur nach der Whirlpoolruhe [°C]
    };

    /**
     * @brief DMS-Verlauf Kochen -> Whirlpool -> Kuehlen bzw. Abkuehlen im Behaelter
     * SMM zerfaellt mit smmRate(T); freies DMS wird ausgetrieben: sprudelnd Halbwertszeit 5 min,
     * offen ohne Kochen 60 min, abgedeckt nicht [U].
     */
    static DmsErgebnis dms(const DmsEingabe &e);
};

#endif // BIERCALC_H
