# CHROME//OVERDRIVE – Run-Spezifikation (Phase 2)

**Version 1.2** · 2026-12-24 · Status: **freigegeben** (R21–R40, R56–R70; wo R56–R70 ältere Werte ersetzen, gilt der neue Wert; R71–R75 Auftrag Nutzer 2026-12-23, umgesetzt; R101–R105 Auftrag Nutzer 2026-12-24, umgesetzt)

Diese Spezifikation beschreibt den Run-Prototyp aus Phase 2 der ROADMAP: "4–6 verbundene Bereiche,
zufällig verbunden" und "Tod → Rückkehr zum Start, eine permanente Freischaltung". Gebaut ist alles
in Build 14 (`B14-run`). Alle Zahlen sind Startwerte; jede Lücke ist als Vorschlag R21–R40 in
Abschnitt 11 aufgeführt, das Tempo (R56–R70) in Abschnitt 12; alle sind seit 2026-12-22 freigegeben.
Freigegebene Regeln aus GDD und COMBAT_SPEC bleiben unverändert.

## Versionsverlauf

| Version | Datum | Änderung |
|---|---|---|
| 0.1 | 2026-12-22 | Erste Fassung (Build 14), Vorschläge R21–R40; Build 17 ergänzt R56–R70 |
| 1.0 | 2026-12-22 | R21–R40 und R56–R70 freigegeben, ohne Änderung |
| 1.1 | 2026-12-23 | Abschnitt 13 neu: Drohnen nur als Unterstützung, Drohnenschwarm (R71–R75). Auftrag Nutzer 2026-12-23, umgesetzt in Build 20 |
| 1.2 | 2026-12-24 | Abschnitt 17 neu: Miniboss „Enforcer“ im Elite-Raum, Beute und XP für Boss und Enforcer (R101–R105; R104 entscheidet das offene R80). Auftrag Nutzer 2026-12-24 (Roadmap), umgesetzt in Build 24 |

## 1. Zweck und Grundidee

- Ein Run ist ein kleiner Graph aus Räumen (GDD 4: "Stadtviertel als Graph aus Modulen"). Der
  Prototyp benutzt 4–6 Räume statt der späteren 8–12 Module pro Ebene (R21).
- Ein Seed bestimmt die ganze Karte: gleiche Zahl, gleiche Karte. Das macht Fehler nachspielbar.
- Code: `src/run/runmap.c` (Karte), `src/game/run_flow.c` (Ablauf), `src/run/meta.c` (Meta-Fortschritt),
  `src/core/meta_file.c` (Datei auf dem Memory Stick), `src/game/draw_run.c` (Graubox).

## 2. Die Run-Karte

- Räume liegen in **Schichten** nach Tiefe: Start (Tiefe 0) unten, Ausgang ganz oben (R22).
- Zwischen Start und Ausgang liegen 1–3 Schichten. Mindestens eine davon hat 2 Räume, deshalb gibt es
  immer mindestens **2 Wege** zum Ausgang (GDD: 2–3 Wege zum Boss).

  | Räume | Schichten zwischen Start und Ausgang |
  |---|---|
  | 4 | [2] |
  | 5 | [2, 1] oder [1, 2] |
  | 6 | [2, 2] oder [1, 2, 1] |

- Verbunden werden nur Nachbarschichten. Von 2 auf 2 Räume: zwei gerade Verbindungen, mit 50 % eine
  Querverbindung dazu (dann 3 Wege).
- Jede Tür geht in beide Richtungen: Man darf in geräumte Räume zurück (R24).
- Raumtypen (R23): genau ein Start, ein Shop, ein Elite-Raum, ein Ausgang; die übrigen sind
  Kampfräume. Shop und Elite liegen in den Zwischenschichten; der Elite-Raum bevorzugt die tiefere Hälfte.

## 3. Räume

- Rechteckige Arena, Halbmaße 150–230 E in 10er-Schritten; Start 180 × 180, Ausgang 230 × 230 wie die
  Wellen-Arena (R25).
- 0–2 Säulen (32 × 32 E), punktsymmetrisch, nur in Kampf-, Elite- und Ausgangsräumen. Sie halten
  Figuren auf; Drohnen fliegen darüber, Kugeln fliegen durch (R26).
- Türen sind 48 E breit. Türen zu tieferen Räumen sitzen in der hinteren Wand (−y, vom Betrachter weg),
  Türen zurück in der vorderen Wand (+y). Eine Tür auf einer Wand liegt nahe der Mitte, zwei Türen
  liegen bei ±halbe Breite, in derselben Reihenfolge wie in der Minikarte (R27).
- Der Eintrittspunkt (40 E innen vor jeder Tür) bleibt immer frei von Säulen.

## 4. Gegner-Budget

- Jeder Gegner kostet Punkte: Punk 1, Gunslinger 2, Drohne 2, Razor 5 (R30).
- Budget pro Raum: Start 2, Kampfraum 3 + 2 × Tiefe, Elite 7 + 2 × Tiefe, Ausgang 10 + 2 × Tiefe,
  Shop 0. Das Budget steigt also mit jeder Tiefe um 2.
- Gunslinger ab Tiefe 1, Drohnen ab Tiefe 2; Razor nur im Elite-Raum und im Ausgang, je genau einer.
- Höchstens 6 Gegner pro Welle (wie die Wellen-Arena).
- Kampfräume ab Tiefe 2 haben 2 Wellen (Budget halb und halb), sonst 1 (R28).
- Elite-Raum: eine Welle, Razor plus Begleiter. Ausgang (Platzhalter für den Boss): 2 Wellen, der Razor
  kommt in der zweiten (R29).
- Gegner erscheinen in der Raumhälfte, die vom Spieler weg liegt (R32).
- **Ab Build 17 (Vorschlag):** Wellen, Budgets und Gegnerarten folgen dem Tempo-Plan in Abschnitt 12
  (R57–R63). Die Punktkosten bleiben.

## 5. Ablauf eines Runs

1. Der Run beginnt im Startraum mit 2 Punks; der Spieler steht am vorderen Rand (R33).
2. Solange Gegner leben, sind die Türen **zu** (rote Sperre). Nach der letzten Welle eines Raums sind
   sie **offen** (cyan), Banner "ROOM CLEAR". Zwischen zwei Wellen liegen 45 Frames.
3. Wer in eine offene Tür läuft (bis 6 E vor der Wand im Türspalt), wechselt den Raum: 15 Frames
   Ausblenden, Raumwechsel, 15 Frames Einblenden. Der Kampf steht dabei still (R31).
4. Der Spieler behält HP, RAM, Overdrive, Munition und Nachladen. Kugeln verschwinden, das Lock-on
   endet. Er steht 40 E innen vor der Tür, durch die er kam.
5. Ein geräumter Raum bleibt geräumt: keine Gegner mehr, Türen sofort offen.
6. Der Shop-Raum hat keine Gegner, die Türen sind sofort offen. Dort steht ein Platzhalter-Händler.
   Die Shop-Logik kommt aus einem anderen Build und hängt sich an `run_on_enter_shop()` (R40).
7. Wer den Ausgang räumt, gewinnt: Ergebnisbild mit Zeit, Kills und gewonnenen Runs; X startet nach
   frühestens 60 Frames einen neuen Run (R36).
8. Erscheint ein Gegner über das Debug-Menü in einem offenen Raum, gehen die Türen wieder zu, bis er tot ist.
9. **Ab Build 17 (Vorschlag):** 90 Frames zwischen zwei Wellen (R65); wer einen Bereich räumt, bekommt die
   Hälfte der maximalen HP zurück (R64). Der Startraum hat dann 5 Wellen statt 2 Punks.

## 6. Tod und Meta-Fortschritt

- Tod: Bildschirm "FLATLINED" mit geräumten Räumen, Tiefe und Kills, 150 Frames lang (X überspringt
  nach 60). Danach beginnt ein **neuer Run mit neuem Seed** im Startraum (R36). Der neue Seed wird aus
  dem alten berechnet, damit Tests ihn kennen.
- Über alle Runs gezählt werden: Kills, Runs, Siege, tiefster Raum, Freischaltungen.
- **Eine permanente Freischaltung (R34, R35):** "OVERCLOCKED START". Nach **40 Kills insgesamt** (auch aus
  verlorenen Runs) beginnt jeder Run mit **50 Overdrive-Energie**. Overdrive braucht 30, ist also ab der
  ersten Sekunde bereit. Der Todesbildschirm zeigt den Fortschritt ("TOTAL KILLS 23/40"), beim
  Freischalten erscheint "UNLOCKED".

## 7. Speichern

- Datei `meta.sav` neben der EBOOT, wie `log.txt` (R37). Gelesen einmal beim Start, geschrieben in einem
  Öffnen-Schreiben-Schließen, sobald ein Run endet (auf dem Tod- oder Ergebnisbild; ein Öffnen kostet
  15–18 ms, im Kampf nie).
- Format (R38): 32 Bytes, little endian: Kennung `CODM`, Version 1, fünf Zahlen (Kills, Runs, Siege,
  tiefster Raum, Freischaltungen), FNV-1a-Prüfsumme über die ersten 28 Bytes.
- Fehlt die Datei, ist sie kürzer oder länger, stimmt Kennung, Version oder Prüfsumme nicht: frischer
  Meta-Stand, nie ein Absturz. Die Datei wird beim nächsten Run-Ende neu geschrieben.
- Später (Phase 3, "Speichern"): Umzug nach `ms0:/PSP/SAVEDATA/` mit dem Savedata-Dialog der PSP.

## 8. Darstellung (Graubox)

- Raumwände mit Lücken für Türen; hintere Wände hoch, vordere niedrig (sie verdecken sonst den Spieler).
  Der Boden außerhalb des Raums wird dunkel.
- Tür zu: rote Sperre. Tür offen: cyan pulsierende Schwelle.
- Minikarte oben rechts: Schichten von unten (Start) nach oben (Ausgang); Buchstaben S Start, F Kampf,
  $ Shop, E Elite, X Ausgang. Weiß = hier, cyan = geräumt, grau = besucht, rot = Elite noch offen.
- Raumname oben rechts ("ROOM 2/5 COMBAT DEPTH 1"), Wellenzähler oben Mitte, "DOORS OPEN" nach dem Räumen.

## 9. Bedienung und Debug

- Auf der PSP startet das Spiel im Run-Modus (R39). Im Debug-Menü (Select) schaltet **MODE** zwischen RUN
  und WAVES um; beides startet neu. `game_init` (Unit-Tests, Autotest) bleibt im Wellen-Modus.
- Debug-Spawn funktioniert in beiden Modi.

## 10. Tests

`tests/test_run.c`: Karte über 2000 Seeds (4–6 Räume, zusammenhängend, Weg zum Ausgang, 2–3 Wege, genau ein
Shop, deterministisch), Türen auf Wänden ohne Überlappung, Säulen frei von Eintrittspunkten, Budget steigt
mit der Tiefe, Wellen geben genau das Budget aus; Türen zu/offen, Raumwechsel behält Ressourcen, Kampf
steht beim Überblenden, geräumte Räume bleiben geräumt, Wellen nacheinander, Shop-Hook, Sieg, Tod → neuer
Run mit neuem Seed, Freischaltung nach 40 Kills, Speicherformat (Rundreise, jedes gekippte Bit, fremde
Version, Länge).

Ab Build 17: `tests/test_pacing.c` (Stufen, Wellen pro Bereich, Razors, Budgets und Obergrenzen, HP pro
Stufe, Heilung beim Räumen, Gegner pro Run, Bot-Builds und Bot-Route) und `tests/test_run_gate.c`
(ganze Runs mit zwei Builds, siehe 12.3).

## 11. Festlegungen aus Build 14 (Run), freigegeben 2026-12-22

| ID | Frage | Entscheidung |
|---|---|---|
| R21 | Wie viele Räume hat ein Prototyp-Run? | 4–6, gleich häufig. Die 8–12 Module pro Ebene aus GDD 4 kommen mit dem Vertical Slice. |
| R22 | Wie wird der Graph gebaut? | In Schichten nach Tiefe; mindestens eine Schicht mit 2 Räumen; Verbindungen nur zwischen Nachbarschichten; 2 → 2 gerade plus mit 50 % eine Querverbindung. Ergebnis: immer 2 oder 3 Wege zum Ausgang. |
| R23 | Wo liegen Shop und Elite-Raum? | Je genau einer unter den Zwischenräumen; Shop zufällig, Elite bevorzugt in der tieferen Hälfte. Bei 4 Räumen führt also ein Weg über den Shop, einer über den Elite-Raum. |
| R24 | Darf man zurückgehen? | Ja, jede Tür geht in beide Richtungen; geräumte Räume bleiben leer. |
| R25 | Wie groß sind Räume? | Rechteckig, Halbmaße 150–230 E in 10er-Schritten; Start 180 × 180, Ausgang 230 × 230. |
| R26 | Hindernisse? | 0–2 Säulen 32 × 32 E, punktsymmetrisch, nicht in Start und Shop, nie auf Eintrittspunkten. Sie halten Figuren auf, nicht Kugeln; Drohnen fliegen darüber. |
| R27 | Wo sitzen Türen? | 48 E breit. Vorwärts in der hinteren Wand (−y), zurück in der vorderen (+y). Eine Tür nahe der Mitte (±⅓ Breite), zwei Türen bei ±½ Breite, sortiert wie die Minikarte. |
| R28 | Mehrere Wellen pro Raum? | Kampfräume ab Tiefe 2: 2 Wellen (Budget halb/halb), 45 Frames Pause; die Türen öffnen erst nach der letzten Welle. |
| R29 | Was ist im Elite-Raum und im Ausgang? | Elite: eine Welle mit genau einem Razor und Begleitern. Ausgang als Boss-Platzhalter: 2 Wellen, Razor in der zweiten. |
| R30 | Wie steigt die Schwierigkeit? | Punkte: Punk 1, Gunslinger 2, Drohne 2, Razor 5. Budget: Start 2, Kampf 3 + 2·Tiefe, Elite 7 + 2·Tiefe, Ausgang 10 + 2·Tiefe. Gunslinger ab Tiefe 1, Drohnen ab Tiefe 2, höchstens 6 Gegner pro Welle. |
| R31 | Wie funktioniert der Raumwechsel? | Offene Tür betreten (6 E vor der Wand im Spalt): 15 Frames aus, Wechsel, 15 Frames ein, Kampf steht still. HP, RAM, Overdrive, Munition bleiben; Kugeln weg, Lock-on aus; Spieler 40 E innen vor der Rücktür. |
| R32 | Wo erscheinen Gegner? | In der Raumhälfte weg vom Spieler: Kreis um (0, ±0,3·Tiefe des Raums), Radius 0,45 × kleinere Halbseite; Razor zuerst an der fernsten Stelle. |
| R33 | Was passiert im Startraum? | 2 Punks (Budget 2); der Spieler steht am vorderen Rand; die Türen öffnen nach dem Räumen. |
| R34 | Welche permanente Freischaltung? | "OVERCLOCKED START": jeder Run beginnt mit 50 Overdrive-Energie (über der Schwelle 30, sofort nutzbar). |
| R35 | Wann wird sie freigeschaltet? | Nach 40 Kills insgesamt über alle Runs, verlorene zählen mit (etwa 2–4 Runs). |
| R36 | Tod und Sieg? | Tod: "FLATLINED" 150 Frames (X überspringt nach 60), dann neuer Run mit neuem, aus dem alten berechnetem Seed. Sieg: Ergebnisbild, X startet nach frühestens 60 Frames neu. Beide Enden zählen in den Meta-Stand. |
| R37 | Wo wird gespeichert? | `meta.sav` neben der EBOOT, ein Öffnen-Schreiben-Schließen pro Run-Ende; Umzug nach `ms0:/PSP/SAVEDATA/` mit dem Savedata-Dialog in Phase 3. |
| R38 | Speicherformat und Fehler? | 32 Bytes: `CODM`, Version 1, 5 Zahlen, FNV-1a-Prüfsumme. Jede Abweichung gibt einen frischen Meta-Stand; neue Versionen fangen vorerst neu an (keine Umwandlung). |
| R39 | Welcher Modus läuft? | Auf der PSP der Run-Modus; Debug-Menü MODE schaltet auf die endlosen Wellen um und zurück. `game_init` bleibt im Wellen-Modus für Tests und Autotest. |
| R40 | Was macht der Shop-Raum heute? | Keine Gegner, Türen sofort offen, Platzhalter-Händler in der Mitte. `run_on_enter_shop()` ist der Haken für das Shop-Modul. |

## 12. Festlegungen aus Build 17 (Tempo des Runs), freigegeben 2026-12-22

Bis Build 16 war ein Run viel zu kurz: Der Bot brauchte im Mittel 0,7 Minuten für 3,4 Räume und stieg
2,1-mal auf. Das Phase-2-Gate verlangt aber einen Run von 15–20 Minuten mit zwei deutlich verschiedenen
Builds. Build 17 macht jeden Bereich größer und lässt zwei Bot-Builds ganze Runs spielen.

### 12.1 Aufbau eines Runs

- 4–6 Bereiche wie bisher. Jeder Bereich hat eine **Stufe** von 0 (Start) bis 4 (Ausgang), gerechnet aus
  der Tiefe im Verhältnis zur Tiefe des Ausgangs. Eine Karte mit 4 Räumen ist also nicht leichter als eine
  mit 6, nur kürzer.
- Ein Kampfbereich hat 5 Wellen, der Start 5, der Elite-Raum 5, der Ausgang 6. Eine Karte ohne Kampfraum
  (4 Räume) gibt Start und Elite je eine Welle mehr. Ein Run hat so 18–26 Wellen und im Mittel etwa
  100 Gegner (über 2000 Seeds: 87–130).
- Budget einer Welle w (0, 1, …): Begleiter `3 + 2 × Stufe + w` Punkte, gedeckelt durch das, was die
  Körper der Welle tragen. Dazu 5 Punkte je Razor. Das Budget steigt also in jedem Bereich von Welle zu
  Welle und mit jeder Stufe.
- Körper pro Welle (Razors mitgezählt): 4 auf Stufe 0–1, 5 auf Stufe 2–3, 6 auf Stufe 4. Schützen
  (Gunslinger und Drohnen) pro Welle: keine auf Stufe 0, sonst 2 je Stufe, nie mehr als die freien Körper.
  Gunslinger ab Stufe 1, Drohnen ab Stufe 2.
- Elite: der Razor kommt mit der letzten Welle, mit Begleitern. Ausgang als Boss-Kampf: je ein Razor in
  den letzten beiden Wellen, davor Wellen mit den stärksten Begleitern.
- Gegner werden mit der Stufe zäher: +45 % HP je Stufe (Stufe 4: 2,8-fach). Schaden und Haltung bleiben.
- 90 Frames Pause zwischen zwei Wellen. Wer einen Bereich räumt, bekommt die Hälfte der maximalen HP
  zurück (einmal pro Bereich).
- Levelkurve: von Stufe L zur nächsten `70 + 40 × (L − 1)` XP (ersetzt R3). Ein gewonnener Run bringt
  so 8–10 Aufstiege und etwa 1800 Credits, genug für 4–5 Käufe.

### 12.2 Bot-Zeit und Menschen-Zeit

Der Bot spielt ohne Pausen, reagiert in einem Frame und liest keine Karten. Seine Zeit ist darum kürzer
als die eines Menschen. Die Umrechnung stützt sich auf die einzige echte Messung:

- **Grundlage:** Tester 1 hat in Build 5 auf der PSP in 4:03 Minuten 40 Punks besiegt
  (`docs/hw/b5_playtest_t1_log.txt`): 6,1 Sekunden pro Kill. Der Bot spielt dieselben Wellen
  (nur Punks) in 3,5 Sekunden pro Kill. Faktor also etwa **1,7**.
- **Menschen-Zeit = 1,7 × Bot-Zeit + 5 s pro Upgrade-Angebot + 30 s pro Händler-Besuch.** Die Bildschirme
  klickt der Bot sofort weg, ein Mensch liest dort.
- **Band:** Ein gewonnener Run hat etwa 9 Angebote und 2 Händler-Besuche, zusammen knapp 2 Minuten.
  15–20 Minuten Menschen-Zeit heißen dann **7,8–10,7 Minuten Bot-Zeit**. Der Test erlaubt 7–11 Minuten im
  Mittel der gewonnenen Runs und prüft zusätzlich, dass die Schätzung bei 15–20 Minuten liegt.
- **Ehrlich gesagt:** Das ist eine grobe Schätzung. Sie stützt sich auf eine Person beim ersten Spiel,
  nur auf Punks, mit Debug-Menü und Pausen dazwischen. Fernkämpfer und Razors kosten einen Menschen
  vermutlich mehr Zeit als den Bot, der Kugeln im ersten Frame pariert; die Schätzung ist also eher zu
  kurz als zu lang. Der Faktor muss neu gemessen werden, sobald jemand einen ganzen Run auf der PSP spielt.

### 12.3 Zwei Builds und der Gate-Test

- Der Bot hat drei Wahl-Regeln: **ERSTE** (alte Regel: erste Karte, kauft alles), **NAHKAMPF** und
  **FERNKAMPF**. Nahkampf nimmt Schaden, Haltungsschaden, Schockwelle und Parade heilt, kauft den
  Mono-Hammer, baut Scythe-Arme und Reflex-Tuner ein. Fernkampf nimmt Magazin, Bullet Reflection,
  Krit und Dash, kauft die Schrotflinte, baut Daten-Optik und Schwachstellen-Analyse ein.
- Der Bot spielt seinen Build auch: Nahkampf nimmt den Hammer in die Hand, nutzt die Armklinge und
  geladene schwere Schläge; Fernkampf schießt auf Gunslinger und Drohnen auf Abstand.
- Route: erst alle Kampfbereiche (der nächste zuerst), dann ein letzter Händler-Besuch, wenn Geld da ist,
  dann der Ausgang.
- `tests/test_run_gate.c` spielt 32 Runs je Build ohne PSP und prüft: kein Stillstand, jeder Build gewinnt
  20–90 % der Runs, gewonnene Runs liegen im Bot-Band und in 15–20 Minuten Menschen-Zeit, 6–10 Aufstiege,
  mindestens 2 Käufe, mindestens 80 Kills, und die Builds enden deutlich verschieden (eigene Upgrades,
  Waffe, Implantate).

**Gemessen (Build 17, 32 Runs je Build):**

| | vorher (B16, alter Bot) | Nahkampf | Fernkampf |
|---|---|---|---|
| gewonnen / tot / Stillstand | 6 / 10 / 0 (16 Runs) | 18 / 14 / 0 | 12 / 20 / 0 |
| Bot-Zeit gewonnener Runs | 0,7 min (alle Runs) | 9,2 min | 9,3 min |
| Menschen-Schätzung | – | 16,9 min | 17,2 min |
| Aufstiege | 2,1 | 8,8 | 9,2 |
| Credits / Käufe | 149 CR | 1773 CR / 4,3 | 1817 CR / 5,1 |
| Kills / Bereiche | – / 3,4 | 104 / 5,0 | 105 / 5,0 |

Builds am Ende: Nahkampf hat im Mittel 4,6 seiner eigenen Upgrades (Fernkampf davon 0,9), Fernkampf 1,9
seiner eigenen (Nahkampf 0,0). Hammer 20 / 0, Armklinge 12 / 0, Daten-Optik 0 / 12, Reflect oder Magazin
0 / 26 Runs (Nahkampf / Fernkampf).

**Offen:** Das echte Gate (ein Mensch spielt auf der PSP 15–20 Minuten mit zwei Builds) ist ein
Hardware-Testspiel und steht noch aus.

### 12.4 Vorschläge

| ID | Frage | Entscheidung |
|---|---|---|
| R56 | Wie lang ist ein Run, und wie wird Bot-Zeit zu Menschen-Zeit? | Ziel 15–20 min Menschen-Zeit. Menschen-Zeit = 1,7 × Bot-Zeit + 5 s pro Angebot + 30 s pro Händler (Faktor aus dem B5-Testspiel, 6,1 s gegen 3,5 s pro Punk). Bot-Band 7–11 min im Mittel gewonnener Runs. Neu messen nach dem ersten ganzen Run auf der PSP. |
| R57 | Wie steigt die Schwierigkeit? | Stufe 0–4 aus der relativen Tiefe: `(4 × Tiefe + Ausgangstiefe / 2) / Ausgangstiefe`. Ersetzt die Tiefe als Maß in R30. |
| R58 | Wie viele Wellen hat ein Bereich? | Start 5, Kampf 5, Elite 5, Ausgang 6; ohne Kampfraum Start und Elite je 6. Höchstens 6 Wellen pro Raum. Ersetzt R28 (Wellen), R29 (Wellenzahl) und R33 (2 Punks im Start). |
| R59 | Wie groß ist eine Welle? | Begleiter `3 + 2 × Stufe + Welle` Punkte, gedeckelt durch Körper und Schützen (R60), plus 5 je Razor. Ersetzt die Raum-Budgets von R30; die Punktkosten von R30 bleiben. |
| R60 | Wie viele Gegner und Schützen in einer Welle? | Körper `4 + Stufe / 2` (höchstens 6), Schützen `2 × Stufe`, höchstens die freien Körper. Gunslinger ab Stufe 1, Drohnen ab Stufe 2. Ersetzt "höchstens 6 Gegner, Arten ab Tiefe" in R30. |
| R61 | Was ist im Elite-Raum? | Der Razor kommt mit der letzten Welle, mit Begleitern; die Wellen davor sind nur Begleiter. Ersetzt den Elite-Teil von R29. |
| R62 | Wie sieht der Boss-Kampf am Ausgang aus? | 6 Wellen auf Stufe 4, je ein Razor in den letzten beiden. Ersetzt den Ausgang-Teil von R29. |
| R63 | Werden tiefe Gegner zäher? | +45 % HP je Stufe (Stufe 4: 2,8-fach), beim Erscheinen in der Welle; Schaden und Haltung bleiben. |
| R64 | Gibt es eine Atempause? | Wer einen Bereich räumt, bekommt 50 % der maximalen HP zurück, höchstens bis voll, einmal pro Bereich. |
| R65 | Wie lang ist die Pause zwischen zwei Wellen? | 90 Frames (1,5 s). Ersetzt die 45 Frames aus R28. |
| R66 | Wie steigt die Levelkurve? | Von Stufe L zur nächsten `70 + 40 × (L − 1)` XP (Stufe 10 bei 2070 XP). Ein Run mit etwa 100 Gegnern bringt 8–10 Aufstiege. Ersetzt R3 (PROGRESSION_SPEC). |
| R67 | Welchen Weg nimmt der Test-Bot? | Erst der nächste ungeräumte Kampfbereich (Weg über alle Türen), dann ein letzter Händler-Besuch ab 100 Credits, dann der Ausgang. |
| R68 | Wie spielt der Bot zwei Builds? | Wahl-Regeln NAHKAMPF und FERNKAMPF mit Punkten für Upgrades, Waffen und Implantate (12.3); ERSTE bleibt die alte Regel. Beim Händler: Medkit bei Bedarf, RAM-Chip, Upgrade-Chip, eigene Waffe und Implantate, höchstens 2 Rerolls. Schlechtere Implantate werden für bessere ausgebaut. |
| R69 | Was prüft der Gate-Test? | 32 Runs je Build: kein Stillstand, 20–90 % gewonnen, Bot-Band und Menschen-Schätzung (R56), 6–10 Aufstiege, mindestens 2 Käufe, mindestens 80 Kills, deutlich verschiedene Builds. Ersetzt die Laufprüfung von R55 (PROGRESSION_SPEC); der kurze Test mit der Regel ERSTE bleibt. |
| R70 | Wann ist das Phase-2-Gate wirklich erfüllt? | Erst wenn ein Mensch auf der PSP einen Run von 15–20 Minuten mit zwei verschiedenen Builds spielt. Der Bot-Test ist nur der Nachweis, dass der Inhalt dafür reicht. |

## 13. Festlegungen aus Build 20 (Drohnen als Unterstützung), Auftrag Nutzer 2026-12-23, umgesetzt

Der Nutzer sagt: Es kommen zu viele Drohnen; sie sollen eher Unterstützung sein. Vorher konnte eine
Welle ab Stufe 2 fast nur aus Drohnen bestehen (über 2000 Karten gezählt: 10 715 Wellen nur aus
Drohnen). Code: `src/run/runmap.c` (`fill_wave`, `build_waves`), `src/game/game.c` (Arena-Wellen).
Tests in `tests/test_feedback.c`; die Kampfwerte stehen in COMBAT_SPEC V61–V67.

| ID | Frage | Entscheidung |
|---|---|---|
| R71 | Wie viele Drohnen hat eine Welle? | Ab Stufe 2 **höchstens 1**, auf Stufe 4 (Ausgang) **höchstens 2** (`runmap_wave_drones`). Eine Drohne kommt nie allein: jede Welle hat genug Punkte für andere Gegner. Auftrag Nutzer 2026-12-23, umgesetzt. |
| R72 | Was passiert mit einer Drohne über der Grenze? | Sie wird ein **Punk**. Die Punkte, die die Welle danach nicht mehr ausgeben kann, verfallen (`RoomWave.dropped`); `runmap_room_budget` zieht sie ab. Ein Gunslinger statt der Drohne war im Bot-Test viel zu schwer (melee 9, gun 3 von 32 gewonnen). Auftrag Nutzer 2026-12-23, umgesetzt. |
| R73 | Wie viele Drohnen hat ein Raum, und die Arena? | Ein Raum hat über alle Wellen **höchstens 3** Drohnen (`RUN_ROOM_DRONES`). Arena (Wellen-Modus): ab Welle 4 **eine** Drohne pro Welle (vorher ab Welle 5 zwei), sie ersetzt einen Punk. Auftrag Nutzer 2026-12-23, umgesetzt. |
| R74 | Wann kommt der Drohnenschwarm? | Selten: erst ab **Stufe 3**, in **35 %** dieser Räume (ein Wurf pro Raum), dann **genau einer** pro Raum. Er nimmt den Platz der ersten Drohne ein (kostet 2 Punkte wie sie, zählt als Schütze); im Raum mit Schwarm kommen **keine Drohnen** (sie werden Punks wie in R72). In der Arena ersetzt er die Drohne in Welle 8, 12, 16 … Er bringt 24 XP und Beute wie eine reiche Drohne. Auftrag Nutzer 2026-12-23, umgesetzt. |
| R75 | Bleibt das Tempo gleich? | Ohne die vielen (jetzt leichten) Drohnen waren die Runs kürzer (Menschen-Schätzung melee 14,9 min, unter R56). Darum wächst die HP pro Stufe um **+50 %** statt +45 % (R63; Stufe 4: ×3,0 statt ×2,8). Bot-Test danach: melee 13, gun 8 von 32 gewonnen; Bot 8,2 / 9,0 min, Menschen 15,2 / 16,5 min. Auftrag Nutzer 2026-12-23, umgesetzt. |

## 14. Festlegungen aus Build 21 (Boss im Ausgang), Auftrag Nutzer 2026-12-23, umgesetzt

Der Ausgang war bisher ein „Boss-Ersatz“: ein Raum mit 6 Wellen. Jetzt steht dort der Boss (COMBAT_SPEC
24, V69–V77). Code: `src/game/run_flow.c` (`enter_room`), `src/game/boss.c` (`boss_scale`),
`src/game/bot.c` (rote Angriffe), Gate in `tests/test_run_gate.c`.

| ID | Frage | Entscheidung |
|---|---|---|
| R76 | Was ist im Ausgang? | Eine **Arena nur mit dem Boss**. Er steht im Raumteil gegenüber der Tür (35 % der Tiefe), es kommen **keine Wellen**. Seine Leute ruft er selbst (V76). Der Run ist gewonnen, wenn der Boss fällt (seine Leute fliehen dann). Die Wellen-Daten des Ausgangs in der Karte bleiben unverändert (sie zählen für Budget-Tests), werden aber nicht mehr erzeugt. Oben in der Mitte steht statt „WAVE x/y“ die Boss-Leiste. Auftrag Nutzer 2026-12-23, umgesetzt. |
| R77 | Wie stark ist er im Run? | Wie alle Gegner im Ausgang mit den HP der **Stufe 4** (R63, R75: ×3,0): 4500 HP. Grenzen der Phasen wachsen mit. Seine Leute haben normale HP (V76). Auftrag Nutzer 2026-12-23, umgesetzt. |
| R78 | Bleibt das Tempo des Runs? | Der Ausgang dauerte beim Bot 138 s (melee) bzw. 175 s (gun) mit 31 Kills. Ein Boss allein (540 HP, ohne Leute) war in 20 s besiegt: Runs nur noch 11–12 min statt 15–20 (R56), 71 Kills statt ≥ 80. Darum: 1500 HP mal Stufe, Finisher nur 3 % (V71), und in Phase 2 und 3 je 14 Leute, hinter denen er bleibt (V72, V76). Bot-Kampf jetzt im Mittel **148 s** (melee) bzw. **165 s** (gun) mit **29** Kills, beim Menschen also etwa 4–5 Minuten. Gate unverändert grün: melee 15, gun 13 von 32 Runs gewonnen; Bot 8,3 / 8,6 min, Menschen 15,4 / 16,0 min, 98 / 99 Kills. Wer einen kürzeren Bosskampf will, muss die Zielzeit R56 oder die anderen Räume ändern. Auftrag Nutzer 2026-12-23, umgesetzt. |
| R79 | Ist er schaffbar? | Neuer Gate-Test: Von den Runs, die ihn erreichen, gewinnt jede Bot-Strategie mindestens die Hälfte (gemessen: melee 15 von 18, gun 13 von 14), jeder besiegte Boss ging durch alle drei Phasen, kein Kampf hängt, Dauer 1–4 Bot-Minuten, mindestens 15 Kills. Der Bot weicht roten Angriffen jetzt mit einem Dash aus (zur Seite beim Ansturm, weg vom Schlag mit Fläche), statt zu blocken. Auftrag Nutzer 2026-12-23, umgesetzt. |
| R80 | Was bringt der Boss an XP und Beute? | **Ersetzt durch R104 (Build 24).** Bis dahin: **Vorläufig nichts.** Die Tabellen in `src/progress` (XP, Beute) haben noch keine Zeile für `AI_BOSS`, und dieser Build durfte sie nicht ändern. Damit nichts über das Tabellenende gelesen wird, löscht `boss.c` das Gehirn des toten Bosses, bevor die Beute gewürfelt wird. Vorschlag für später: eine Zeile `[AI_BOSS]` in `k_drop` (z. B. 150–250 CR, sicher ein Implantat) und XP in `progress_xp_for_kill`, auch für die Meta-Freischaltungen. Offen. |

## 15. Festlegungen aus Build 21 (neue Händler im Run; beim Zusammenführen von R76–R80 auf R96–R100 umnummeriert, weil der Boss R76–R80 belegt), Auftrag Nutzer 2026-12-23, umgesetzt

Der Nutzer will die Händler aus Phase 3: Chromeklinik (Cyberdoc), Waffenhändler und Black Market.
Was sie verkaufen, steht in PROGRESSION_SPEC 12 (R81–R95). Hier steht, wo sie auf der Karte liegen.
Code: `src/run/runmap.c` (`runmap_generate`, `runmap_generate_core`), Tests in `tests/test_vendor_map.c`.

| ID | Frage | Entscheidung |
|---|---|---|
| R96 | Welche neuen Raumarten gibt es? | `ROOM_CLINIC`, `ROOM_WEAPONS`, `ROOM_BLACKMARKET`, hinten an die Liste angehängt (vor `ROOM_TYPE_COUNT`). Alle drei sind **Händler-Räume**: keine Wellen, keine Säulen, beim Betreten geräumt (`runmap_peaceful`). Auftrag Nutzer 2026-12-23, umgesetzt. |
| R97 | Wie viele Händler hat ein Run? | **1 oder 2** (Wurf 50/50), nie zwei derselben Art, nie zwei in derselben Schicht. Höchstens so viele, wie es mittlere Schichten gibt. Auftrag Nutzer 2026-12-23, umgesetzt. |
| R98 | Wo liegt ein Händler? | In einer **mittleren Schicht** (nicht Start, nicht Ausgang), links oder rechts neben den Räumen dieser Schicht. Er ist ein **Umweg**: er hängt nur am nächsten Kernraum der Schicht davor und der Schicht danach. Kein Weg zum Ausgang muss durch ihn. Eine Wand hat höchstens 3 Türen. Auftrag Nutzer 2026-12-23, umgesetzt. |
| R99 | Ändert sich der Rest der Karte? | **Nein.** Der alte Generator heißt jetzt `runmap_generate_core`; die Händler kommen mit einem eigenen Zufalls-Strom dazu. Kernräume, Wellen und Türen der alten Räume bleiben für jeden Seed gleich (Test `core_is_unchanged`). Darum bleibt das Tempo (R56–R66). Auftrag Nutzer 2026-12-23, umgesetzt. |
| R100 | Bleibt der alte Shop? | **Ja**, `ROOM_SHOP` bleibt der allgemeine Händler. Grund: Dort gibt es Medkits, RAM-Chips, Implantate aus dem Beutel und den Tab CYBERWARE. Die neuen Händler sind ein Zusatz auf einem Umweg, kein Ersatz. So bleiben die alten Tests und das Tempo gleich. Auftrag Nutzer 2026-12-23, umgesetzt. |

## 16. Hinweis: handgemachte Raum-Vorlagen (Editor „WORKSHOP“, EDITOR_SPEC D8–D10, Vorschläge D21–D31)

`runmap_generate` bleibt zufällig und an den Seed gebunden. Jeder Raum würfelt einmal auf einem
eigenen Strom: mit `ROOM_TPL_PCT` = 45 % bekommt er eine passende Vorlage aus `data/maps/rooms/`
(erzeugt nach `src/gen/rooms_gen.c`, `make data`), sonst wird er genau wie bisher gebaut. Eine Vorlage
gibt Größe, bis zu 8 Säulen (`RUN_PILLARS_MAX` 2 → 8; Zufallsräume weiter 0–2), erlaubte Türstellen,
Requisiten (statt der Straße, Laternen und Schilder) und Spawn-Punkte der Wellen. Typ, Stufe,
Wellen und Raum-Seed bleiben, also bleibt das Budget (R57–R75). Händler und Shop haben auch mit
Vorlage keine Säulen (R98). Kernräume brauchen in der Vorlage eine Türstelle mehr pro Wand, weil ein
Händler dort noch andocken kann (R97, D28). Ohne Vorlagen ist die Karte Byte für Byte die alte
(`tests/test_room_templates.c`). Gate nach dem Einbau: melee 15 / gun 14 von 32 gewonnen (vorher
17 / 13), Grenzen unverändert.

## 17. Festlegungen aus Build 24 (Miniboss „Enforcer“, Beute und XP für Boss und Enforcer), Auftrag Nutzer 2026-12-24 (Roadmap), umgesetzt

Wer der Enforcer ist und wie er kämpft, steht in COMBAT_SPEC 25 (V78–V84). Hier steht, wo er im Run
steht und was Boss und Enforcer bringen. Code: `src/run/runmap.c` (`runmap_wave_enforcers`,
`runmap_room_enforcers`), `src/game/run_flow.c` (`spawn_wave`), `src/game/boss.c`,
`src/game/progress_flow.c` (`on_kill`), Zahlen in `data/enemies.json` (`boss.rewards`, `boss.drop`,
`enforcer.*`). Tests in `tests/test_enforcer.c`, `tests/test_run_gate.c`, `tests/test_run.c`,
`tests/test_pacing.c`.

| ID | Frage | Entscheidung |
|---|---|---|
| R101 | Wo steht der Enforcer? | Er bewacht den **Elite-Raum**, wenn dieser auf **Stufe 2 oder tiefer** liegt (`RUN_ENFORCER_TIER`): Er kommt mit der **letzten Welle** an die Stelle des Razors (R61), mit denselben Begleitern, und kostet wie der Razor **5 Punkte**. Darunter bleibt der Razor. Sonst steht er nirgends (nicht im Ausgang, nicht in Kampfräumen). Der Tausch passiert nach den Würfen des Raums: alle Zufalls-Ströme, alle anderen Räume und das Budget bleiben gleich (R99, Vorlagen-Test Byte für Byte mit derselben Regel). Weil der Elite-Raum die tiefere Hälfte bevorzugt (R23), trifft man ihn in den meisten Runs (über 400 Seeds deutlich mehr als die Hälfte). Ergänzt R61. Auftrag Nutzer 2026-12-24 (Roadmap), umgesetzt. |
| R102 | Wie stark ist er im Run? | Wie alle Gegner einer Welle mit den HP der Stufe (R63, R75): auf Stufe 2 800, Stufe 3 1000 HP. Schaden und Haltung bleiben. Er erscheint am weitesten weg vom Spieler (vor dem Razor in der Reihenfolge von `spawn_wave`). Auftrag Nutzer 2026-12-24 (Roadmap), umgesetzt. |
| R103 | Was zeigt das HUD? | Solange er lebt, die Boss-Leiste mit seinem Namen und seinen HP (V83) statt „WAVE x/y“. Auftrag Nutzer 2026-12-24 (Roadmap), umgesetzt. |
| R104 | Was bringen Boss und Enforcer an XP und Beute? | **Boss:** **250 XP** (Razor 60) und eine sichere Beute: **150–250 CR**, RAM und HP sicher, **sicher ein Implantat** (alle schon da: +50 CR wie immer, R10). Weil der Run mit seinem Fall endet, geht das Implantat **sofort ins Inventar** statt auf den Boden. **Enforcer:** **120 XP** und **100–150 CR**, RAM und HP sicher, je **30 %** Waffe oder Implantat (ein Wurf, wie beim Razor 25/20). Beides steht in `data/enemies.json` (`rewards`, `drop`) und läuft durch dieselbe Bezahlung wie jeder Kill (`pf_events`, `EV_DEATH` des Spielers): **genau einmal** pro Kill, auch mit Finisher (+5 XP wie immer). `boss.c` löscht das Gehirn des toten Bosses nicht mehr. Die Meta-Freischaltungen und DATA zählen wie bisher Kills, Tiefe und Sieg; der Sieg über den Boss zählt dort schon. Ersetzt R80. Auftrag Nutzer 2026-12-24 (Roadmap), umgesetzt. |
| R105 | Ist er schaffbar, und bleibt das Tempo? | Neuer Gate-Test wie R79: Von den Runs, die ihn treffen (mindestens ein Viertel), schlägt jede Bot-Strategie ihn in **mindestens der Hälfte**, kein Kampf hängt, im Mittel 10–90 Bot-Sekunden (V84). Gemessen: Nahkampf trifft ihn in 16 von 32 Runs und schlägt ihn 13-mal (37 s), Fernkampf 17 / 10 (41 s). Zum Vergleich mit dem Razor an derselben Stelle: 14 von 16 und 11 von 17; der Fernkampf-Bot stirbt dort meist, weil er schon mit wenig HP in die letzte Welle geht, nicht am Enforcer (im Mittel 25 Schaden von ihm in den 10 verlorenen Kämpfen beider Strategien). Das Run-Gate bleibt grün mit unveränderten Grenzen: Nahkampf 14 / Fernkampf 13 von 32 gewonnen (vorher 15 / 14), Bot 8,2 / 9,0 min (vorher 8,3 / 8,7), Menschen 15,7 / 17,1 min (vorher 15,9 / 16,7), Aufstiege 8,1 / 8,5 (vorher 7,3 / 7,7; mehr XP durch R104), Kills 96 / 99 (vorher 99 / 97). Boss-Gate: 16 / 14 und 13 / 13 (vorher 17 / 15 und 14 / 14). Auftrag Nutzer 2026-12-24 (Roadmap), umgesetzt. |
