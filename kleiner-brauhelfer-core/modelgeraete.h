#ifndef MODELGERAETE_H
#define MODELGERAETE_H

#include "kleiner-brauhelfer-core_global.h"
#include "sqltablemodel.h"

class Brauhelfer;

// Geraete einer Brauanlage (Stueckliste). Bis DB-Version 2013 nur Bezeichnung; ab 2014 (ext-s18a)
// mit Art, Anzahl, Behaeltermassen, Material, Heizleistung und Standard-Einsatz je Brauschritt.
// Leere Felder = unbekannt bzw. bisheriges Verhalten.
class LIB_EXPORT ModelGeraete : public SqlTableModel
{
    Q_OBJECT

public:

    enum Column
    {
        ColID,
        ColBezeichnung,
        ColAusruestungAnlagenID,
        // DB-Version 2014 (ext-s18a)
        ColArt,
        ColAnzahl,
        ColVolumen,
        ColDurchmesserOben,
        ColDurchmesserUnten,
        ColHoehe,
        ColMaterial,
        ColMaxTemperatur,
        ColLeistung,
        ColWirkungsgrad,
        ColEinsatz,
        ColReinigung,
        ColDesinfizieren,
        ColBeschreibung,
        // virtual
        ColDeleted,
        ColVolumenMasse,
        ColInfo,
        // number of columns
        NumCols
    };
    Q_ENUM(Column)

    enum class Art
    {
        Sonstiges = 0,
        Topf = 1,
        Laeutereinsatz = 2,
        Laeuterbottich = 3,
        Behaelter = 4,
        KuehlerTauch = 5,
        KuehlerDurchlauf = 6,
        HeizungGas = 7,
        HeizungPlatte = 8,
        Tauchsieder = 9,
        Messgeraet = 10,
        AllInOne = 11,
        Beutel = 12
    };
    Q_ENUM(Art)

    enum class Material
    {
        Edelstahl = 0,
        HDPE = 1,
        PP = 2,
        Aluminium = 3,
        Emaille = 4,
        Glas = 5
    };
    Q_ENUM(Material)

    // Brauschritte (Bitmaske Einsatz)
    enum Einsatz
    {
        EinsatzHauptguss = 0x001,
        EinsatzMaischen = 0x002,
        EinsatzLaeutern = 0x004,
        EinsatzZwischenbehaelter = 0x008,
        EinsatzKochen = 0x010,
        EinsatzWhirlpool = 0x020,
        EinsatzKuehlen = 0x040,
        EinsatzGaerung = 0x080,
        EinsatzNachguss = 0x100
    };
    static const int AnzahlEinsatz = 9;

public:

    ModelGeraete(Brauhelfer* bh, const QSqlDatabase &db = QSqlDatabase());
    QVariant dataExt(const QModelIndex &index) const Q_DECL_OVERRIDE;
    void defaultValues(QMap<int, QVariant> &values) const Q_DECL_OVERRIDE;

    static QString artText(int art);
    static QString materialText(int material);
    static QString einsatzText(int bit);
    static QString einsatzListe(int einsatz);
    static bool istBehaelter(int art);
    static bool istHeizquelle(int art);
    // Vorschlaege beim Anlegen bzw. Wechsel der Art / des Materials
    static int einsatzStandard(int art);
    static QVariant wirkungsgradStandard(int art);   // % oder ungueltig
    static QVariant maxTemperaturStandard(int material); // °C oder ungueltig (unkritisch)
    // Emissionsgrad der Wand fuer das Abkuehlmodell (ext-s18c): Metall 0,3, sonst 0,9
    static double emissionsgrad(int material);
    // Volumen eines Kegelstumpfs [L] aus Durchmessern [cm] und Hoehe [cm]; unten <= 0 = Zylinder
    static double volumenAusMassen(double dOben, double dUnten, double hoehe);

    // Stueckliste einer Anlage als HTML (Dialog Ausruestung, Braumodus-Startseite)
    QString stuecklisteHtml(const QVariant &anlageId) const;
};

#endif // MODELGERAETE_H
