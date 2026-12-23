# CHROME//OVERDRIVE – Musik und Soundeffekte (B21)

**Auftrag Nutzer 2026-12-23, umgesetzt.** ROADMAP Phase 3 „Musik und Soundeffekte“.

Alles wird zur Laufzeit synthetisiert. Es gibt keine Sample-Dateien. Der Code liegt in
`src/audio/` (Synth, Musik-Engine, Songs) und `src/game/music_pick.c` (welcher Song gerade läuft).

## Musik

**M1 – Acht Songs, acht Stimmungen.** Jeder Wert aus `MusicTrack` (`src/audio/music.h`) hat einen Song:

| Song | Tempo | Tonart | Stimmung |
|---|---|---|---|
| TITLE | 84 BPM | A-Moll | düster, langsam; Pad und fernes Arpeggio, später halbe Drums und eine Melodie |
| HUB | 76 BPM, Swing 12 % | D-Dorisch, Septakkorde | ruhig, Lo-Fi; weiche Sinus-Töne |
| RUN | 112 BPM | E-Moll | treibender Synthwave; Oktav-Bass in Achteln, Four-on-the-Floor |
| COMBAT | 138 BPM | Fis-harmonisch-Moll | intensiv, Darksynth; galoppierender Bass, Sechzehntel-Hats |
| SHOP | 96 BPM, Swing 8 % | C-Dorisch | entspannt; synkopierter Bass, Frage-Antwort-Melodie |
| BOSS | 150 BPM | D-harmonisch-Moll | aggressiv; pumpender Bass, Doppel-Kicks, hohe Leitmelodie |
| INFIL | 92 BPM | H-Phrygisch | angespannt und sparsam; kaltes Pad, Puls, Uhr-Ticken, ferne Pings, keine Snare |
| ALARM | 132 BPM | H-Phrygisch (wie INFIL) | dringend; Sirenen-Melodie im Halbton, treibende Achtel |

Die Tempi ordnen die Stimmung: BOSS > COMBAT > RUN > SHOP > HUB, ALARM > INFIL.
ALARM hat dieselbe Tonart wie INFIL. So klingt der Wechsel nach demselben Ort.

**M2 – Länge.** Jeder Song dauert 30 bis 90 Sekunden und läuft in einer Schleife.
Ein Intro wird nur einmal gespielt: die Schleife springt an den Takt `loop_bar` zurück.

**M3 – Überblenden.** Ein Songwechsel blendet in 1 Sekunde über (linear, beide Pegel zusammen = 1).
`MUS_NONE` blendet aus. Wechselt das Spiel schnell zurück, spielt der alte Song weiter und wird
wieder lauter (kein Neustart). Wollen drei Songs gleichzeitig, wartet der neue, bis eine Spur frei ist.

**M4 – Stimmen.** Zwei Spuren (Decks) mit je 6 festen Stimmen: Pad (3 Sägezähne), Bass
(Oszillator + resonanter Tiefpass mit Hüllkurve), Arpeggio (Zupfton), Lead (Glide, Vibrato),
Kick (Sinus mit Pitch-Abfall), Rauschen (Hi-Hat oder Snare mit Körper). Dazu ein Echo je Spur
(höchstens 0,37 s).

**M5 – Lautstärke.** Die Musik liegt unter den Effekten: eine Spur kommt höchstens auf
`MUSIC_GAIN` = 0,42 des Vollausschlags. Ein weicher Begrenzer hält jede Spur unter 1.
Ein schwerer Treffer ist immer lauter als die Musik. Effekte ducken die Musik nicht.

**M6 – Ebenen.** Jeder Song hat bis zu 8 Abschnitte (A–H). Ein Abschnitt schaltet Ebenen an:
Pad, Bass, Kick, Snare, Hats, Arpeggio, Lead. So baut sich ein Song auf und ab.

**M7 – Songs als Daten.** Ein Song ist ein `MusicDef` in `src/audio/music_tracks.c`: Tempo,
Swing, Grundton, Tonleiter, Akkorde (ein Zeichen pro Takt), Form (ein Abschnitt pro Takt) und
Muster als Text. Ein Zeichen ist ein Sechzehntel. `0`–`9`, `a`–`e` = Tonleiter-Stufe über dem
Akkord-Grundton (Bass, Arpeggio) oder über dem Grundton (Lead). `-` = halten, `.` = Pause.
Drums: `x` Schlag, `X` Akzent, `o` offene Hi-Hat.

**M8 – Kein Song ist stumm.** Nach dem Intro hat jeder Song einen deutlich hörbaren Pegel.

**M9 – Welcher Song läuft.** `music_pick(const Game *g)` ist eine reine Funktion. `main.c`
setzt jedes Bild `g.music = music_pick(&g)` und gibt den Wert an die Audio-Seite.
- Titelbild: TITLE (setzt die Titel-Schleife in `main.c`).
- Run: im Shop-Raum SHOP. Leben Gegner, oder hat der Raum noch Wellen (auch die Pause zwischen
  zwei Wellen): COMBAT. Raum frei: RUN. Tod: keine Musik (der Todeston steht allein).
  Ergebnis-Bild: TITLE.
- Lebt ein Gegner der Boss-Art: BOSS (vor allem anderen in einem Kampf).
- Infiltration: INFIL, während der Alarm läuft ALARM. Tod: keine Musik. Bericht: TITLE.
- Endlose Wellen (Debug): COMBAT, Tod: keine Musik.
- Hub: Haken in `music_pick.c` („HUB HOOK“), wird beim Zusammenführen eingesetzt.

**M10 – Boss-Art.** `MUSIC_BOSS_KIND` in `music_pick.h` ist `AI_SWARM + 1`. Dort hängt das
Boss-Paket `AI_BOSS` an. Nach dem Zusammenführen: `MUSIC_BOSS_KIND` auf `AI_BOSS` setzen.

**M11 – Kosten.** Gemessen auf dem Mac (Test `music_cost_stays_in_the_budget`, `-O1`):
etwa 0,41–0,50 ms für 1 Sekunde Musik je Song; schlimmste Mischung (zwei Spuren im Überblenden
+ 12 Effekt-Stimmen) etwa 2,5–2,7 ms. Grenzen im Test: 1,5 ms und 5 ms. Die PSP ist pro Sample
grob 30–50-mal langsamer; geschätzt 1,5–2,5 % CPU für Musik, im schlimmsten Fall bis ~13 %.
Gemessen wird auf der PSP selbst: die Log-Zeile „sound: … audio thread x.y % CPU“ alle 600 Bilder.
Keine `double`, kein `sinf` pro Sample (eine Tabelle), `powf`/`expf` nur beim Start eines Songs
oder Effekts.

**M12 – Vorhören.** `make music` schreibt jeden Song ganz nach `build/music/` (44,1 kHz) und
einen Überblend-Test `xfade_run_combat.wav`. Die ersten 30 Sekunden jedes Songs liegen als
22-kHz-Mono-WAV (je 1,3 MB) in `docs/audio_previews/` (Pegel = Spiel + 6 dB).

## Soundeffekte

**E1 – Zwei Schichten.** Ein Effekt hat Schicht A (Welle, Tonhöhe f0 → f1, Dauer, Lautstärke)
und optional Schicht B (eigene Welle, Tonhöhe, kürzere Dauer). Beispiel: ein Knall plus ein Körper.

**E2 – Form.** Tonhöhen gleiten exponentiell (klingt natürlicher als linear). `curve` 1–4 ist
die Abklingkurve (3 = knackig). `att` ist der Anstieg. `jump` springt die Tonhöhe ab einem
Zeitpunkt (Zweiklang). `vib_hz`/`vib` wackeln die Tonhöhe (Sirene, Knurren). `lp` färbt Rauschen dunkler.

**E3 – Knackig.** Treffer, Schuss, Block und Takedown sind in den ersten 6 ms am lautesten und
nach der halben Dauer fast weg (Abklingkurve 3, Anstieg 0,5–0,8 ms). Schwerer Treffer und Schuss
haben einen tiefen Körper.

**E4 – Neue Effekte.**
- BOSS_PHASE: tiefer Sägezahn-Fall + langes dunkles Rauschen (fast 1 s).
- BOSS_ROAR: knurrendes Rauschen mit Vibrato + tiefer Sägezahn (0,7 s).
- ALARM: Sirene (Rechteck, 3 Hz Tonhöhen-Wackeln ±20 %), 0,8 s.
- CAM_OFF: „Abschalten“ – Sinus fällt von 1600 auf 200 Hz, kurzer Funke.
- TAKEDOWN: dumpfer, leiser Schlag (leiser als der Finisher).
- BUY: Münz-Zweiklang nach oben.
- DOOR: Zischen + tiefer Schlag.
- MENU_MOVE: kurzes Ticken (30 ms). MENU_OK: Zweiklang nach oben.

**E5 – Grenzen.** Jeder Effekt ist allein hörbar und bleibt unter `SYNTH_PEAK`. Dauer ≤ 1,5 s,
Lautstärke je Schicht ≤ 0,6, beide zusammen ≤ 0,8. Die neuen Effekte klingen alle verschieden.

**E6 – Overdrive.** Die Tonhöhe fällt während des Spieler-Overdrives weiter um eine Oktave
(beide Schichten).

**E7 – Mischung.** Musik und Effekte werden addiert und hart bei `SYNTH_PEAK` begrenzt.

**E8 – Vorhören.** `make sounds` schreibt jeden Effekt nach `build/sfx/`.

**E9 – Wo die Effekte kommen.**
- Infiltration: Alarm beginnt → ALARM (vorher DANGER). Kamera aus (Hack oder Abschuss) → CAM_OFF.
  Takedown → TAKEDOWN (vorher FINISHER).
- Run: Raum frei, Türen gehen auf → DOOR (dazu wie bisher WAVE_CLEAR).
- Shop: Kauf und Reroll → BUY (vorher RELOAD). Kein Geld / ausverkauft / Implantat geht nicht →
  HACK_ABORT. Hoch/Runter, L/R → MENU_MOVE. Shop öffnen, Implantat ein/aus → MENU_OK.
- Level-up-Angebot: links/rechts → MENU_MOVE, Wahl → MENU_OK (vorher WAVE_CLEAR).
- Titel: hoch/runter → MENU_MOVE, Start/X → MENU_OK (in `main.c`).
- BOSS_PHASE, BOSS_ROAR und Hub-Käufe kommen aus den Boss- und Hub-Paketen.
