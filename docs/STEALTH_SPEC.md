# Infiltration – Stealth-Spielmodus (Spezifikation v1, 2026-12-23)

Auftrag des Nutzers (2026-12-23): neuer Spielmodus mit Stealth und Zielen. Räume sind mehr wie ein
Labyrinth, man findet Codes an Computern oder befreit jemanden, Gegner haben einen Sichtbereich, bis
sie einen entdecken und aggressiv werden, Kameras sehen einen und lassen sich mit RAM hacken und
ausschalten. "Bitte noch erweitern die Ideen und implementieren": die Erweiterungen S1–S20 sind damit
zur Umsetzung freigegeben; Werte sind Startwerte und werden nach dem PSP-Test angepasst.

Schnittstelle: `src/stealth/stealth.h` (reines C, auf dem Mac getestet). Einbindung ins Spiel:
`src/game/stealth_flow.c`, Zeichnen: `src/game/draw_stealth.c`.

## Modus und Ablauf
- **S1 Moduswahl:** Titelbildschirm: Hoch/Runter wählt `RUN` oder `INFILTRATION`, Start/X startet.
- **S2 Einsatz:** Eine Infiltration besteht aus 3 Etagen (level 0, 1, 2) mit wachsender Größe,
  mehr Wachen und Kameras. Nach Etage 3: Einsatzbericht. Tod: Einsatz vorbei, zurück zum Titel.
- **S3 Karte:** Kachelraster 48 × 40, Kachel 16 E. Labyrinth aus Gängen (2 Kacheln breit) und
  kleinen Räumen (Büros, Serverraum); Erzeugung per Seed, jede Bodenkachel vom Start erreichbar,
  einige Schleifen (keine reinen Sackgassen-Bäume), damit man Wachen umgehen kann.
- **S4 Ziele je Etage** (eins davon, per Seed): 
  - `MIS_CODES`: 3 Terminals mit Codefragmenten finden, dann die Tresortür öffnen, dann zum Ausgang.
  - `MIS_RESCUE`: Geisel finden und befreien; sie folgt dem Spieler (Abstand 20 E) bis zum Ausgang.
    Wird die Geisel getroffen und stirbt, ist die Etage verloren.
  - `MIS_DATA`: Serverraum finden, dort 5 s lang Daten ziehen (Hoch halten, Fortschrittsbalken);
    jede Unterbrechung hält den Balken an, er läuft nicht zurück.
  - Der Ausgang ist gesperrt, bis das Hauptziel erfüllt ist.
- **S5 Nebenziel:** ein Credit-Versteck (`OBJ_CACHE`, +40 Credits) pro Etage, optional.
- **S6 Schlüsselkarten:** ab Etage 2 eine verschlossene Tür; die Karte liegt irgendwo auf der Karte.

## Wachen und Sicht
- **S7 Sichtkegel:** 70° breit, 130 E Reichweite, in dunklen Kacheln (Spieler steht im Dunkeln)
  halbe Reichweite. Sichtlinie wird von Wänden und verschlossenen Türen blockiert.
- **S8 Entdeckungsbalken** je Wache, 0..1. Sieht die Wache den Spieler, steigt er pro Frame um
  `1/45 × (1.5 − Entfernung/Reichweite)`; schleichend (Stick < 55 %) halb so schnell. Sonst
  sinkt er um 1/240 pro Frame. Ab 0,35 wird die Wache **misstrauisch**, bei 1,0 **alarmiert**.
- **S9 Zustände:** `PATROL` (läuft Wegpunkte ab, langsam) → `SUSPICIOUS` ("?", geht zur zuletzt
  gesehenen Stelle, bleibt 3 s dort und schaut sich um) → `ALERT` ("!", die normale Kampf-KI
  übernimmt) → `SEARCH` (Sicht 5 s verloren: sucht um die letzte Stelle, 8 s) → `PATROL`.
  Wer im Nahkampf getroffen oder angeschossen wird, ist sofort alarmiert.
- **S10 Weitergabe:** Eine alarmierte Wache alarmiert alle Wachen in 110 E mit Sichtlinie
  (Zuruf); alle anderen in 200 E werden misstrauisch.
- **S11 Geräusche:** Dash 40 E, Nahkampftreffer 60 E, Schuss 170 E Radius: Wachen im Radius
  (ohne Sichtlinie halber Radius) werden misstrauisch und gehen zur Quelle.
- **S12 Leise Ausschaltung:** Viereck von hinten (Winkel zur Blickrichtung der Wache > 110°,
  Abstand ≤ 28 E) an einer Wache, die nicht alarmiert ist: sofortiges Ausschalten ohne Lärm.
- **S13 Körper:** Eine ausgeschaltete oder getötete Wache bleibt liegen. Sieht eine andere Wache
  den Körper, wird sie misstrauisch und geht hin; dort angekommen, löst sie Alarm aus.

## Kameras
- **S14 Kameras** hängen an Wänden, schwenken ±40° um ihre Grundrichtung (Periode 4 s), Kegel 50°,
  Reichweite 150 E. Der Entdeckungsbalken einer Kamera füllt sich doppelt so schnell; bei 1,0
  löst sie Alarm aus (S16) statt selbst zu kämpfen.
- **S15 Kamera hacken:** Kameras lassen sich anvisieren (R). Hack `CAM LOOP` (2 RAM, Upload 20):
  Kamera 20 s blind. Hack `SHUTDOWN` (4 RAM, Upload 45): dauerhaft aus. Eine Kamera ist auch mit
  einem Schuss zerstörbar (aber laut, S11).
- **S16 Alarm:** 30 s lang. Alle Wachen werden misstrauisch und gehen zum Ort; nach 10 s Alarm
  kommt eine Wachdrohne als Verstärkung (höchstens 2 pro Etage). Alarm endet, wenn 30 s lang keine
  Wache den Spieler sieht.

## Interaktion, Wertung, Anzeige
- **S17 Interaktion:** Hoch in ≤ 24 E zu einem Ziel (Terminal, Tresor, Geisel, Server, Karte,
  Versteck) interagiert statt zu hacken; Terminal/Geisel brauchen 1 s Halten.
- **S18 Wertung je Etage:** `GHOST` (nie entdeckt, niemand getötet), `SILENT` (kein Alarm),
  `LOUD` (Alarm ausgelöst). Bonus-Credits 60 / 30 / 0. Einsatzbericht zeigt alle drei Etagen.
- **S19 HUD:** Zielzeile oben rechts (z. B. "CODES 1/3", "RESCUE", "DOWNLOAD 40%"), Alarmbalken,
  über jeder Wache "?" / "!" und ihr Entdeckungsbalken; Kegel als halbtransparente Fächer am Boden
  (Wachen weiß, Kameras rot, aus = grau).
- **S20 Karte:** Select zeigt eine Übersichtskarte der bisher gesehenen Kacheln (Nebel), mit
  gefundenen Zielen.

## Asset-Namen (Fallback: Graybox, wenn ein Name im Pak fehlt)
Requisiten (`prop`): `prop_terminal` (Bildschirm flackert, anim), `prop_server_rack` (anim),
`prop_vault_door`, `prop_keycard`, `prop_door_locked`, `prop_exit_hatch`, `prop_camera`,
`prop_cache`, `prop_desk`, `prop_locker`. NPC: `npc_hostage` (gefesselt sitzend, anim).
Texturen (`world`): `tex_floor_facility_a`, `tex_floor_facility_b`, `tex_wall_facility_a`.
UI: `icon_alert_suspicious`, `icon_alert_spotted`, `icon_obj_code`, `icon_obj_hostage`,
`icon_obj_data`, `icon_obj_exit`, `icon_keycard`, `icon_camera_off`, `hud_obj_panel`.

## Umsetzung (Simulation, B20)
`src/stealth/stealth_map.c` (Karte, Geometrie), `src/stealth/stealth.c` (Wachen, Kameras, Ziele).
Festgelegt, wo die Spezifikation offen war:
- **Karte:** Zellen zu 3 Kacheln (2 Boden + 1 Wand); Etage 1/2/3 nutzt 9×8, 12×10, 15×13 Zellen.
  Labyrinth = zufälliger Spannbaum, dazu 2/3/4 Räume (2×2 Zellen) und ~10 % zusätzliche Kanten als
  Schleifen. Start in der Ecke oben links, Ausgang (eine `ST_EXIT`-Kachel) in der fernsten Zelle.
- **Tür (S6):** zwei `ST_DOOR_LOCKED`-Kacheln quer über einen Gang, auf einer Baumkante, hinter der
  15–40 % der Zellen liegen; Räume und Schleifen umgehen sie nie. Das Hauptziel (Tresor, Geisel,
  Server) liegt immer dahinter, die Karte immer davor. Die Tür öffnet sich von selbst, sobald der
  Spieler mit Karte ≤ 32 E davor steht.
- **Wachen:** Ping-Pong-Patrouille über die Ecken eines Gangpfads (≤ 8 Wegpunkte, Sichtlinie
  zwischen allen), 1/3 Gunslinger. Keine Patrouille kommt mit Sicht näher als 150 E an den Start,
  keine Kamera sieht ihn. Nicht alarmierte Wachen drehen sich erst auf der Stelle, wenn der Weg
  > 0,6 rad neben ihrer Blickrichtung liegt (max. 0,12 rad/Frame), und gehen mit Stick 0,45.
- **ALERT:** sieht ohne Kegel 195 E weit (Sichtlinie nötig). Ohne Sichtlinie überschreibt `st_step`
  auch hier die Bewegung (Weg um Wände zur letzten Stelle) und löscht Schuss/Hack.
  SEARCH beginnt mit Balken 0,5 und sucht Punkte bis 48 E um die letzte Stelle.
- **„Entdeckt“ (S18)** = eine Wache wird ALERT oder ein Kamerabalken ist voll. Ausschalten (S12)
  zählt nicht als Töten; ein Körper wird gemeldet, wenn die Wache ≤ 24 E davor steht.
- **Alarm:** Wachen gehen nur bei einem neuen Alarm zum Ort. Verlängert wird er von Wachen, die den
  Spieler sehen, und von Kameras mit vollem Balken. Je Alarm eine Drohne nach 10 s (max. 2 je Etage),
  `rx,ry` 160–360 E vom Spieler außer Sicht.
- **Ziele:** Terminal/Geisel 60 Frames ununterbrochen (Loslassen setzt zurück), Server 300 Frames
  (pausiert), Tresor sofort, wenn alle Codes da sind, Karte/Versteck sofort. Sieg, wenn der Ausgang
  offen ist und der Spieler ≤ 16 E davor steht (Geisel ≤ 48 E bei ihm); der Wertungsbonus wird dann
  auf `credits` addiert (`rating_bonus`).
- **Spiel-Haken:** `hostage_actor` (optional, sonst bewegt `st_step` `hx,hy` selbst), Ereignisse aus
  `st_on_hit`/`st_cam_hack` kommen mit dem nächsten `st_step`, `st_aggressive` ist für Akteure, die
  weder Wache noch Kamera sind (Verstärkungsdrohnen), immer 1.

## Handgezeichnete Etagen (Editor, EDITOR_SPEC D11–D13, D41–D46)
`st_generate` nimmt in `ST_TPL_PCT` = 50 % der Etagen, für die eine passende Vorlage aus
`data/maps/infil/` existiert (Etage und Mission), diese statt des Labyrinths (gewichtet, per Seed).
Die Mission bleibt die des Labyrinths (`st_mission_of`); ohne Vorlagen ist jede Karte bytegleich wie
vorher. Vorlagen erfüllen dieselben Regeln (Start sicher, Karte vor der Tür, Ziele erreichbar);
`st_generate_maze` ist das Labyrinth allein, `make infil-export` schreibt es als Vorlage.
