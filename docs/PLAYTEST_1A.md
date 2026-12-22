# Testspiel Phase 1a – "Kampfgefühl"

**Version 1.1** · 2026-12-22 · P1 freigegeben · gehört zu ROADMAP Phase 1a · Build 5 oder neuer

## 1. Wozu

Das Gate von Phase 1a (ROADMAP) hat drei Bedingungen:

| Bedingung | Wie sie geprüft wird | Stand |
|---|---|---|
| 60 fps mit 3 Gegnern auf der PSP-3000 | `log.txt` | **erfüllt** (B4: 59,9 fps, 0 verpasste VBlanks) |
| 2 von 3 wollen weiterspielen, ohne dass man sie fragt | Beobachtung (Abschnitt 5) | offen |
| Parieren ist nach 5 Minuten lernbar | `log.txt` (Abschnitt 6) und Beobachtung | offen |

## 2. Was heißt "lernbar"? (P1, freigegeben 2026-12-22)

Die Roadmap sagt nicht, woran man "Parieren ist nach 5 Minuten lernbar" erkennt. **P1, von dir
freigegeben:**

> Ein Tester hat Parieren gelernt, wenn er **vor 3:00 Spielzeit zum ersten Mal pariert** und in
> **Minute 5 mindestens ein Drittel (33 %) der Gegnerangriffe, die ihn erreichen, pariert**.
> Erreichen = pariert, geblockt, ausgewichen oder getroffen. Das Gate gilt als erfüllt, wenn das bei
> **2 von 3** Testern zutrifft.

Beides steht für jeden Tester direkt im Log. Die Zahlen sind Startwerte; nach dem ersten Testspiel
können wir sie anpassen.

## 3. Vorbereitung

- PSP geladen, Build 5 auf dem Stick, Ton an (Lautsprecher reicht).
- Kein Tester hat das Spiel vorher gesehen. Am besten Leute, die Actionspiele kennen, aber nicht
  ausschließlich Profis.
- Dieser Bogen (Abschnitt 5) ausgedruckt oder offen, eine Uhr.
- **Debug-Menü (Select während des Spiels) nicht benutzen.** Sonst steht `DEBUG USED` im Log und die
  Zahlen dieses Testers zählen nicht für das Gate.

## 4. Ablauf pro Tester (etwa 10 Minuten)

1. **Spiel starten** (beim ersten Tester) oder in der Pause **Select** drücken: Das startet den
   nächsten Tester mit einem frischen Lauf. Der Pausenbildschirm zeigt `TESTER 2`, `TESTER 3`.
2. **Einweisung, höchstens 1 Minute.** Nur das hier sagen, nicht mehr:
   > "Du kämpfst gegen Wellen von Punks. □ ist ein leichter Angriff, △ ein schwerer, × ist ein
   > Dash. Mit L blockst du – drückst du L genau bevor ein Angriff trifft, parierst du. Wenn eine
   > Klinge weiß aufleuchtet, kommt gleich ein Angriff. R hält ein Ziel fest, L und R zusammen
   > ist Overdrive, wenn die Leiste voll ist. Steht ein Gegner taumelnd und grau da, gibt □ einen
   > Finisher. Start ist Pause. Spiel einfach – ich sage nichts, bis du fertig bist."
3. **Start drücken lassen, 6 Minuten spielen.** Nicht helfen, nicht kommentieren. Fragen nur mit
   "Probier es aus" beantworten. Notizen machen (Abschnitt 5).
4. **Bei 6:00** sagen: *"Die Testzeit ist um. Du kannst aufhören oder weiterspielen, wie du magst."*
   Nicht fragen, ob es Spaß gemacht hat. Beobachten: Spielt er weiter? Wie lange?
5. Wenn er aufhört oder nach höchstens 10 Minuten: **Start** (Pause), dann drei Fragen
   (Abschnitt 5, unten). Danach **Select** für den nächsten Tester.
6. Nach dem letzten Tester: **HOME → Beenden**, damit `log.txt` geschrieben wird. (Bei jedem
   Tester-Wechsel speichert das Spiel das Log ohnehin sofort.)

## 5. Beobachtungsbogen

Pro Tester eine Spalte.

| | Tester 1 | Tester 2 | Tester 3 |
|---|---|---|---|
| Name / Erfahrung mit Actionspielen (keine, etwas, viel) | | | |
| Erste Parade bemerkt (Uhrzeit, freut er sich, sagt er etwas?) | | | |
| Benutzt er L bewusst vor Angriffen, oder nur zufällig / als Block? | | | |
| Schaut er auf das weiße Aufblitzen? (Blick, Reaktion) | | | |
| Wo stirbt er, und versteht er warum? | | | |
| Benutzt er Dash, Lock-on (R), Overdrive (L+R), Finisher? | | | |
| Momente von Frust (Seufzen, "unfair", Tasten hämmern) | | | |
| Momente von Spaß (Lachen, "nochmal", vorbeugen) | | | |
| **Spielt nach 6:00 von sich aus weiter?** (ja/nein, wie lange) | | | |
| Frage 1: "Was hat sich gut angefühlt?" | | | |
| Frage 2: "Was hat genervt?" | | | |
| Frage 3: "Wie funktioniert Parieren?" (in eigenen Worten) | | | |

Frage 3 zeigt, ob er die Regel verstanden hat oder nur Glück hatte.

## 6. Was das Spiel mitschreibt (`log.txt`)

Jede Minute eine Zeile, beim Tester-Wechsel und beim Beenden eine Zusammenfassung:

```
3600 I T1 min 1: attacks 24, parried 25% (6, perfect 1), blocked 9, dodged 2, hit 7, kills 3, deaths 0
...
21600 I T1 total 6:12, first parry 0:48, perfect 2:10, best wave 4, kills 18, deaths 2, fin 3, OD 2, min 5 parried 41%
```

- **Spielzeit** zählt nur, wenn gekämpft wird: Pause und Debug-Menü zählen nicht mit.
- **attacks**: Gegnerangriffe, die den Spieler erreicht haben. **parried** ist der Anteil davon.
- **first parry**: Spielzeit der ersten Parade; `-` = keine.
- **min 5 parried**: der Wert für P1.
- **DEBUG USED** am Ende: Debug-Menü oder Zeitlupe benutzt, Tester zählt nicht für das Gate.

Bring nach dem Testspiel `log.txt` und den ausgefüllten Bogen mit, ich werte beides aus und trage
das Ergebnis im Testlog und in der Roadmap ein.

## 7. Wenn Parieren klar nicht geht

Werte **nicht zwischen den drei Testern ändern** – sonst sind die Ergebnisse nicht vergleichbar.
Wenn nach allen drei Testern niemand vor 3:00 pariert hat, probieren wir danach im Debug-Menü
(mit dir oder einem vierten Tester) in dieser Reihenfolge:

1. **PERFECT PARRY / PARRY UNTIL** größer (z. B. 6 / 12 statt 4 / 10): Fenster zu knapp?
2. **PUNK REACTION** größer (z. B. 26 statt 20): Gegner zu schnell?
3. **HITSTOP %** höher (z. B. 150): Treffer zu wenig spürbar, Timing schwer zu lesen?

Jede Änderung, die bleiben soll, wird ein Vorschlag für die Combat-Spec.

## 8. Ergebnisse

### Tester 1 – Zeljko (2026-12-22, Build 5)

Zeljko entwickelt das Spiel mit und kannte es vorher. Nach Abschnitt 3 zählt er deshalb **nicht für
das Gate** (es braucht 3 Tester, die das Spiel nicht kennen); seine Beobachtungen sind trotzdem
wertvoll.

| | Beobachtung |
|---|---|
| Erste Parade | bemerkt und geschafft; "nicht leicht, aber gut so" |
| Gegnersignal | Timing geht; später soll man Angriffe besser an der Animation lesen können |
| Wo stirbt er | in späteren Wellen, weil es viele Gegner sind; "ok so" |
| Tasten | werden benutzt; Finisher fühlen sich gut an, Overdrive auch ("Sandevistan"-Gefühl) |
| Frust / Spaß | ein wenig Frust, viel Spaß |
| Spielt weiter | ja |
| Nicht benutzt | RAM (noch ohne Funktion), Schießen (noch nicht eingebaut) – beides Phase 1b |

Zahlen aus `log.txt` (`docs/hw/b5_playtest_t1_log.txt`):

| Minute | Angriffe erreicht | pariert | geblockt | ausgewichen | getroffen | Kills | Tode |
|---|---|---|---|---|---|---|---|
| 1 | 16 | 1 (6 %) | 0 | 0 | 15 | 10 | 1 |
| 2 | 12 | 1 (8 %) | 0 | 0 | 11 | 8 | 1 |
| 3 | 20 | 2 (10 %) | 0 | 0 | 18 | 12 | 1 |
| 4 | 23 | 1 (4 %) | 1 | 0 | 21 | 10 | 2 |

- Spielzeit 4:03, erste Parade bei **0:27**, alle 5 Paraden perfekt, beste Welle 4, 40 Kills,
  5 Tode, 13 Finisher, 13 Overdrives. Debug-Menü in Minute 3 geöffnet (`DEBUG USED`).
- **P1 nicht beurteilbar**: Minute 5 wurde nicht erreicht. Erste Parade vor 3:00 wäre erfüllt.
- Auffällig: Fast jeder Angriff, der ankommt, trifft (15 von 16 in Minute 1); L wird selten vor
  einem Angriff gedrückt, Dash zum Ausweichen gar nicht. Gespielt wird offensiv: viele Kills,
  Finisher und Overdrives. Das passt zu "Parade nicht leicht" und "stirbt in späteren Wellen".
- Danach liefen zwei kurze Runden als T2 (0:52, mit Debug-Menü) und T3 (1:16). Laut Bogen gab es
  nur einen Tester; beide zählen nicht.

Hinweise für später (als Vorschläge in der Roadmap, nichts davon ist entschieden):
- Angriffe an der Animation lesbar machen, nicht nur am Aufblitzen.
- Gegner greifen koordinierter an, statt dass es sich nach "alle gleichzeitig" anfühlt.
