# CHROME//OVERDRIVE – Run-Spezifikation (Phase 2)

**Version 0.1** · 2026-12-22 · Status: Vorschläge, noch nicht freigegeben

Diese Spezifikation beschreibt den Run-Prototyp aus Phase 2 der ROADMAP: "4–6 verbundene Bereiche,
zufällig verbunden" und "Tod → Rückkehr zum Start, eine permanente Freischaltung". Gebaut ist alles
in Build 14 (`B14-run`). Alle Zahlen sind Startwerte; jede Lücke ist als Vorschlag R21–R40 in
Abschnitt 11 aufgeführt und wartet auf deine Freigabe. Freigegebene Regeln aus GDD und
COMBAT_SPEC bleiben unverändert.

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

## 11. Vorschläge aus B14-run, noch nicht freigegeben

| ID | Frage | Vorschlag |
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
