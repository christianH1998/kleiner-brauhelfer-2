"""Prueft einen Export ins Datenbankformat 2009 (ext-s17).

Aufruf: py -3.10 pruefe_export2009.py <export.sqlite> <quelle.sqlite> <referenz-2009.sqlite>

- Version 2009, gleiche Tabellen und gleiche Spalten (Name, Reihenfolge) wie die Referenz
  (Vorlage-Datenbank des Original-Programms, z. B. per
  `git show master:kleiner-brauhelfer/data/kb_daten.sqlite > referenz.sqlite`).
- Typen/Defaults abweichend: nur Hinweis.
- Alle Zeilen und Werte der gemeinsamen Spalten wie in der Quelle; einzige erlaubte
  Aenderung: Sud.berechnungsArtHopfen 2 -> -1.
Exit 0 = OK.
"""
import sqlite3
import sys


def tabellen(con):
    return sorted(r[0] for r in con.execute(
        "SELECT name FROM sqlite_master WHERE type='table' AND name NOT LIKE 'sqlite_%'"))


def spalten(con, t):
    return [(r[1], (r[2] or '').upper(), r[3], r[4], r[5]) for r in con.execute(f"PRAGMA table_info({t})")]


def main():
    exp, quelle, ref = (sqlite3.connect(p) for p in sys.argv[1:4])
    fehler = []
    hinweise = []
    v = exp.execute("SELECT db_Version FROM Global").fetchone()[0]
    if v != 2009:
        fehler.append(f"db_Version {v} statt 2009")
    te, tr = tabellen(exp), tabellen(ref)
    if te != tr:
        fehler.append(f"Tabellen weichen ab: nur Export {sorted(set(te) - set(tr))}, nur Referenz {sorted(set(tr) - set(te))}")
    for t in sorted(set(te) & set(tr)):
        se, sr = spalten(exp, t), spalten(ref, t)
        if [s[0].lower() for s in se] != [s[0].lower() for s in sr]:
            fehler.append(f"{t}: Spalten {[s[0] for s in se]} statt {[s[0] for s in sr]}")
        else:
            for a, b in zip(se, sr):
                if a[1:] != b[1:]:
                    hinweise.append(f"{t}.{a[0]}: Typ/Default {a[1:]} statt {b[1:]}")
    # Daten
    for t in te:
        namen = [s[0] for s in spalten(exp, t)]
        liste = ", ".join(f'"{n}"' for n in namen)
        try:
            q = quelle.execute(f'SELECT rowid, {liste} FROM "{t}" ORDER BY rowid').fetchall()
        except sqlite3.Error as e:
            fehler.append(f"{t}: Quelle nicht lesbar ({e})")
            continue
        e_ = exp.execute(f'SELECT rowid, {liste} FROM "{t}" ORDER BY rowid').fetchall()
        if t == "Global":
            continue
        if len(q) != len(e_):
            fehler.append(f"{t}: {len(e_)} Zeilen statt {len(q)}")
            continue
        for zq, ze in zip(q, e_):
            for i, (a, b) in enumerate(zip(zq, ze)):
                if a == b:
                    continue
                name = (["rowid"] + namen)[i]
                if t == "Sud" and name.lower() == "berechnungsarthopfen" and a == 2 and b == -1:
                    continue
                fehler.append(f"{t} rowid {zq[0]} {name}: {b!r} statt {a!r}")
    hopfen2 = quelle.execute("SELECT COUNT(*) FROM Sud WHERE berechnungsArtHopfen=2").fetchone()[0]
    rest2 = exp.execute("SELECT COUNT(*) FROM Sud WHERE berechnungsArtHopfen=2").fetchone()[0]
    if rest2:
        fehler.append(f"{rest2} Sude noch mit berechnungsArtHopfen=2")
    ok = exp.execute("PRAGMA integrity_check").fetchone()[0]
    if ok != "ok":
        fehler.append(f"integrity_check: {ok}")
    print(f"Tabellen: {len(te)}, Sude: {exp.execute('SELECT COUNT(*) FROM Sud').fetchone()[0]}, "
          f"Hopfen-Modus 2 -> -1: {hopfen2}")
    for h in hinweise:
        print("Hinweis:", h)
    for f in fehler[:50]:
        print("FEHLER:", f)
    print("Export 2009: OK" if not fehler else f"Export 2009: {len(fehler)} Fehler")
    return 0 if not fehler else 1


if __name__ == "__main__":
    sys.exit(main())
