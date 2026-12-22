# CHROME//OVERDRIVE – Plan: Combat ausarbeiten und prototypen

**Version 0.1** · 2026-12-22 · Vorschlag, noch nicht freigegeben

Ziel: In vier Schritten von "gute Ideen" zu "fühlt sich gut an", mit Messpunkten statt Bauchgefühl.

## Schritt 1 – Combat-Spezifikation v1 (Dokument, ~1 Woche)

Ein Dokument `COMBAT_SPEC.md`, das ein Programmierer ohne Rückfragen umsetzen kann:

1. **Verben und Eingaben** (GDD 5.2, 5.7), inklusive Eingabepuffer (z. B. 8 Frames) und Prioritäten,
   wenn zwei Tasten im selben Frame kommen.
2. **Frame-Daten-Tabelle** für jede Aktion des Prototyps, bei 60 Bildern pro Sekunde:

   | Aktion | Anlauf | Aktiv | Erholung | Abbruch in | Schaden | Haltung |
   |---|---|---|---|---|---|---|
   | Katana leicht 1 | 5 | 3 | 12 | Dash/Guard ab Frame 10, Leicht 2 ab Frame 9 | 10 | 8 |
   | Katana leicht 2 | 5 | 3 | 12 | wie oben | 10 | 8 |
   | Katana leicht 3 | 8 | 4 | 20 | Dash ab Frame 16 | 16 | 15 |
   | Katana schwer | 18 (+ Aufladen) | 5 | 24 | Dash ab Frame 30 | 30 | 40 |
   | Dash | 0 | 12 (davon 8 unverwundbar) | 6 | Angriff ab Frame 10 | – | – |
   | Parieren | 0 | 8 (Fenster) | 14 bei Fehlschlag | – | – | 25 beim Angreifer |
   | Pistole | 3 | 1 | 10 | alles ab Frame 4 | 6 | 4 |

   (Startwerte zum Ausprobieren, nicht final.)
3. **Schadensmodell**: HP, Haltung mit Erholung, Stagger-Dauer, Guard/Guard Break, kritische Treffer.
4. **Overdrive-Regeln**: Faktoren, Kosten pro Sekunde, Regeneration, Verhalten bei zwei Overdrives.
5. **Quickhack-Regeln**: Zielwahl, Upload-Zeit, Unterbrechung, RAM-Regeneration.
6. **Signalsprache** (GDD 5.6) mit Mindestdauer jeder Ankündigung (z. B. ≥ 20 Frames bei
   nicht parierbaren Angriffen).
7. **Feedback-Tabelle**: Hitstop pro Trefferart (leicht 3 Frames, schwer 6, Parieren 8, Finisher 12),
   Kamerashake, Sound.

## Schritt 2 – Graubox-Arena (Prototyp 1a)

Ein Raum, eine Spielfigur, ein Gegner, Debug-Werkzeuge:

- Hitboxen und Hurtboxen einblendbar, aktuelle Aktion und Frame als Text über jeder Figur
- Schieberegler für Zeitfaktor, Parier-Fenster, Hitstop, Dash-Länge (Werte live ändern, ohne Neustart)
- Aufnahme der letzten 10 Sekunden Eingaben, um einen Moment exakt zu wiederholen

## Schritt 3 – Messen statt raten

Pro Testsitzung (10 Minuten, neue Testperson) automatisch protokollieren:

- Anteil gelungener Paraden nach Minute 1, 5, 10 (Lernkurve)
- Wie oft wird schwerer Angriff, Dash, Guard benutzt (wird etwas ignoriert?)
- Zeit vom Gegner-Signal bis zur Reaktion
- Treffer, die die Testperson als "unfair" markiert (eine Taste dafür)

Dazu drei Fragen nach der Sitzung: Was hat sich am besten angefühlt? Was war frustrierend? Würdest
du weiterspielen?

## Schritt 4 – Ausbau zum Werkzeugkasten (Prototyp 1b)

Erst wenn Schritt 3 zeigt, dass der Nahkampf trägt: Pistole, Overdrive, ein Quickhack, die übrigen
Gegnertypen. Jede neue Fähigkeit wird zuerst in der Spezifikation ergänzt, dann gebaut, dann gemessen.

## Was ich als Nächstes konkret liefern würde

Plattform entschieden (GDD v0.2: PSP, pspdev, C11):

1. `COMBAT_SPEC.md` v1 (Schritt 1) zur Freigabe, mit Frame-Daten für 60 Hz auf der PSP.
2. Projektgerüst aus ECHO (Build, `make test`, CI, Log, Arena), Kampflogik als reines C mit
   Unit-Tests auf dem Mac (Parier-Fenster, Haltung, Zeit pro Figur).
3. Technik-Spike "Render-Pipeline" auf der PSP-3000 mit Messwerten.
