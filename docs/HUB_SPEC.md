# CHROME//OVERDRIVE – Versteck, Speichern, permanente Progression (Phase 3)

**Version 1.0** · 2026-12-23 · Status: **H1–H24 Auftrag Nutzer 2026-12-23, umgesetzt** (Build 21, `B21-hub`)

Diese Spezifikation beschreibt den Punkt "Minimal-Hub, Speichern, permanente Progression" aus Phase 3
der ROADMAP. Gebaut ist alles in Build 21. Alle Zahlen sind Startwerte für das Balancing.
Die freigegebenen Regeln aus RUN_SPEC (R34–R38: OVERCLOCKED START, `meta.sav`) bleiben gültig;
wo H-Regeln sie erweitern, steht es dabei.

Code: `src/game/hub.c/.h` (Logik), `src/game/draw_hub.c/.h` (Zeichnen), `src/run/meta.c/.h`
(Speicherformat), `src/run/meta_store.c/.h` (sichere Schreib-Reihenfolge), `src/core/meta_file.c`
(Memory Stick). Tests: `tests/test_hub.c`, `tools/art/test_prop_hub.py`.

## Versionsverlauf

| Version | Datum | Änderung |
|---|---|---|
| 1.0 | 2026-12-23 | Erste Fassung, H1–H24, umgesetzt in Build 21 |

## 1. Ablauf

```
Titel (PRESS START) → Versteck → Missions-Terminal → RUN oder INFILTRATION
                         ↑                                   │
                         └── Zusammenfassung ← Ende (Sieg, Tod, Abbruch) ┘
```

## 2. Das Versteck

- Ein Raum, 240 × 160 E, im Iso-Stil der Run-Räume. Hinten (−x, −y) hohe Wände mit Neonleiste,
  vorne niedrige. In der Mitte ein Teppich. Keine Gegner.
- Der Spieler läuft wie im Kampf (Stick, X = Dash, Schlagen geht auch). Oben ist im Versteck nie ein Hack.
- Drei Stationen (H2). Steht der Spieler nah an einer, zeigt das HUD "UP: <NAME>".
  Oben öffnet die Station (H3). Ein offener Bildschirm hält den Spieler an.
- Möbel ohne Funktion: Sofa, Spind, Server-Schrank, Automat, Kiste, zwei Neonschilder, Laternen.
- Oben rechts steht immer der DATA-Stand.

## 3. DATA

- DATA ist die Währung des Verstecks. Jeder Run und jede Infiltration bringt DATA, auch bei Tod
  oder Abbruch. DATA bleibt beim Tod erhalten (H6, H7).
- Credits (CR) bleiben die Währung im Run und verfallen wie bisher am Ende.

## 4. Upgrades beim Fixer

12 dauerhafte Upgrades, zusammen 23 Stufen und 2065 DATA (H9–H11). Sie wirken ab dem nächsten
Run bzw. der nächsten Infiltration (H13).

| # | Name | Wirkung je Stufe | Stufen | Preis je Stufe (DATA) | Gilt in |
|---|---|---|---|---|---|
| 1 | REINFORCED FRAME | +10 max. HP | 3 | 40 / 90 / 150 | beiden |
| 2 | RAM EXPANSION | +2 RAM | 2 | 50 / 110 | beiden |
| 3 | SEED MONEY | +40 Credits am Start | 3 | 30 / 60 / 100 | Run |
| 4 | COLD BOOT | +25 Overdrive am Start (mit OVERCLOCKED START höchstens 100) | 2 | 60 / 120 | beiden |
| 5 | FIELD UPGRADE | +1 Upgrade-Angebot am Start | 2 | 80 / 160 | Run |
| 6 | IMPLANT CACHE | ein zufälliges Implantat, schon eingebaut | 1 | 150 | Run |
| 7 | HAMMER LICENSE | Mono-Hammer im 2. Nahkampf-Platz | 1 | 100 | beiden |
| 8 | SHOTGUN LICENSE | Schrotflinte statt Pistole | 1 | 120 | beiden |
| 9 | FIELD MEDIC | +10 % Heilung nach einem geräumten Bereich / zwischen Etagen | 2 | 45 / 90 | beiden |
| 10 | GHOST STEP | Dash-Lärm −10 E (40 → 30 → 20) | 2 | 50 / 100 | Infiltration |
| 11 | LOOP DAEMON | CAM LOOP +5 s (20 → 25 → 30 s) | 2 | 40 / 80 | Infiltration |
| 12 | DATA MINER | +10 % DATA aus jeder Mission | 2 | 80 / 160 | beiden |

## 5. Speichern

- Dateien neben der EBOOT: `meta.sav` (Stand), `meta.tmp` (während des Schreibens), `meta.bak`
  (Stand vor dem letzten Schreiben), `meta.bad` (eine kaputte `meta.sav`, aufgehoben).
- Gespeichert wird am Ende jedes Runs und jeder Infiltration und nach jedem Kauf. Nie im Kampf.
- Der Bildtest (AUTOTEST/SHOTS) speichert nie, damit er den Stand des Spielers nicht überschreibt.

## 6. Vorschläge H1–H24

| Nr. | Frage | Vorschlag |
|---|---|---|
| H1 | Wann ist man im Versteck? | Nach dem Titel (PRESS START, keine Modus-Wahl mehr) und nach jedem Ende eines Runs oder einer Infiltration. Das Versteck ist ein eigener Spielmodus `GAME_MODE_HUB`; Musik und Zeichnen erkennen es an `g->mode`. |
| H2 | Wie sieht es aus? | Ein Raum 240 × 160 E. Stationen: Missions-Terminal hinten links (2 × `prop_terminal`), Fixer hinten rechts (`prop_desk` + `npc_fixer`), Rekord-Wand links (`prop_hub_records`). Möbel: `prop_hub_couch`, `prop_locker`, `prop_server_rack`, `prop_vending`, `prop_crate_a`, `neon_sign_c/e`, `prop_lantern`. Fehlt eine Grafik, steht ein Graubox-Klotz. |
| H3 | Wie benutzt man eine Station? | Wie S17: Oben, wenn der Spieler höchstens 30 E vom Block der Station entfernt ist. Ton `SFX_MENU_OK`. Kein Hack im Versteck. |
| H4 | Welche Bildschirme? | Terminal: RUN / INFILTRATION / BACK. Fixer: Liste der 12 Upgrades (7 Zeilen sichtbar, scrollt, läuft rund). Rekorde: 8 Zeilen. Oben/Unten wählt (`SFX_MENU_MOVE`), X bestätigt, O geht zurück. |
| H5 | Woher kommt der Seed der Mission? | Das Versteck bekommt beim Betreten nach dem Titel einen Seed aus der Uhr. Jede Mission nimmt den nächsten Seed der Kette (`run_next_seed`); zwei Missionen hintereinander haben verschiedene Seeds. |
| H6 | Wie viel DATA bringt ein Run? | Kills + 3 × tiefster Raum + 50 bei Sieg. Beispiel: Tod mit 30 Kills in Tiefe 4 = 42 DATA, Sieg mit 50 Kills in Tiefe 7 = 121 DATA. |
| H7 | Wie viel DATA bringt eine Infiltration? | 10 je geschaffte Etage + 4 je Wertungspunkt + 1 je Takedown + 30 bei Sieg. |
| H8 | Was ist der Wertungspunkt? | Je Etage GHOST 3, SILENT 2, LOUD 1, nicht gespielt 0. Höchstens 9 pro Infiltration. Die Rekord-Wand zeigt den besten Wert ("BEST INFILTRATION 7/9"). |
| H9 | Welche Upgrades? | Die 12 aus Abschnitt 4. Bescheiden: zusammen +30 HP, +4 RAM, kein Schaden, keine Rüstung. |
| H10 | Wie teuer? | Jede Stufe teurer als die vorige, Tabelle Abschnitt 4. |
| H11 | Wie lange bis alles gekauft ist? | 2065 DATA ≈ 40–50 verlorene Runs oder ≈ 20 gewonnene. |
| H12 | Was ist mit den alten Freischaltungen? | OVERCLOCKED START (R34, R35) bleibt, zählt jetzt auch Kills aus Infiltrationen. COLD BOOT kommt dazu, zusammen höchstens 100 Energie. |
| H13 | Wann wirken die Upgrades? | Am Start jedes Runs (`run_begin`) und jeder Infiltration (`sf_begin`), über `hub_apply_run_start`. HP und RAM direkt am Actor (spätere Level-ups addieren nur Unterschiede, der Bonus bleibt). Credits, Angebote, Implantat und Waffenbesitz gehen in den `Progress` des Runs. |
| H14 | Welches Speicherformat? | Version 2, 64 Bytes, little endian: `CODM`, Version 2, die 5 Zahlen von Version 1, DATA, DATA gesamt, Infiltrationen, Infiltrationen gewonnen, beste Wertung, 12 Bytes Upgrade-Stufen, FNV-1a über Bytes 0–59 an Byte 60. |
| H15 | Was ist mit fremden Werten im Speicher? | Eine Stufe über dem Maximum zählt als Maximum. Jede andere Länge, Kennung, Version oder Prüfsumme gibt einen frischen Stand. |
| H16 | Wie wird geschrieben? | 1. `meta.tmp` schreiben und zurücklesen. 2. Ist `meta.sav` gültig, wird sie nach `meta.bak` kopiert. 3. `meta.sav` löschen. 4. `meta.tmp` in `meta.sav` umbenennen. Lehnt der Memory Stick das Umbenennen ab, wird `meta.sav` direkt geschrieben (die Sicherung gibt es dann schon). Volle Pfade (`ms0:/PSP/GAME/CHROME/...`), weil `sceIoRename` sie braucht. |
| H17 | Und alte Spielstände? | Eine Version-1-Datei (32 Bytes, Build 14–20) wird gelesen, alle alten Werte bleiben, die neuen sind 0. Der nächste Speichervorgang schreibt Version 2; die alte Datei liegt dann als `meta.bak` daneben. Ersetzt R38 "neue Versionen fangen neu an". |
| H18 | Wie wird geladen? | `meta.sav`, sonst `meta.tmp` (Strom weg zwischen Löschen und Umbenennen), sonst `meta.bak`, sonst frisch. Das Log sagt, woher. |
| H19 | Wann wird gespeichert? | Bei jedem Run- und Infiltrations-Ende und nach jedem Kauf (`meta_dirty`, main.c schreibt im selben Frame). |
| H20 | Was, wenn `meta.sav` kaputt ist? | Sie wird als `meta.bad` kopiert und nie gelöscht; geladen wird die Sicherung oder ein frischer Stand. Der nächste Speichervorgang repariert `meta.sav`. |
| H21 | Was passiert am Ende einer Mission? | Run: Tod-Bild (150 Frames, X nach 60) bzw. Ergebnis-Bild (X nach 60), dann das Versteck. Infiltration: Bericht, X führt ins Versteck. Über den alten Zeilen "NEW RUN" / "X: TITLE" steht jetzt "+N DATA … TO THE HIDEOUT". |
| H22 | Was zeigt das Versteck danach? | Eine Zusammenfassung: Ergebnis, Kills, Tiefe bzw. Etagen und Wertung, "+N DATA", DATA-Stand, neue Freischaltung. X schließt sie frühestens nach 30 Frames. |
| H23 | Kann man eine Mission abbrechen? | Ja, im Pause-Bild: Dreieck zeigt "AGAIN: ABANDON - COUNTS AS A LOSS", ein zweites Dreieck geht ins Versteck. Zählt als verlorener Run bzw. verlorene Infiltration (DATA wie bei Tod). Start zum Weiterspielen setzt die Frage zurück. War das Ende schon gezählt (Tod-Bild, Bericht), wird nicht doppelt gezählt. Im Wellen-Modus (Debug, Autotest) gibt es das nicht. |
| H24 | Welche neuen Grafiken? | Code-gezeichnet in `tools/art/prop_hub.py`: `prop_hub_couch` (64 × 32, 1 Frame) und `prop_hub_records` (32 × 64, 2 Frames Bildschirm-Flackern), 16 Farben, Anker unten Mitte, Einträge in `tools/sprite_pack/spec.py`. Alles andere ist vorhandene Grafik. |
| H25 | (B23, CITY_SPEC C2) Wie kommt man in die Stadt? | Station **STREET** an der vorderen Wand (60, 70), Block 28 × 10 E. Oben davor: hinaus auf die Straße vor `hideout_door` (`city_enter_at`). Die Zusammenfassung gilt danach als gelesen. Missionen vom Terminal enden weiter im Versteck. |

## 7. Offene Punkte

- Günstigerer Händler (Rabatt) und ein zusätzlicher Cyberware-Platz brauchen Änderungen in
  `src/progress/` (Preise, Kapazität); in diesem Build nicht enthalten.
- Trainings-Puppe im Versteck: nicht gebaut.
- Umzug nach `ms0:/PSP/SAVEDATA/` mit dem Savedata-Dialog (R37): weiterhin offen.
- Musik im Versteck: ein anderer Teil wählt sie über `g->mode == GAME_MODE_HUB`.
- Auf der PSP noch nicht getestet; Bildtest-Szene `s12_hub` angelegt, nicht gelaufen.
