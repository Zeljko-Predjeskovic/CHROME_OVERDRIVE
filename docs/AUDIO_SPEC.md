# CHROME//OVERDRIVE – Musik und Soundeffekte (B21)

**Auftrag Nutzer 2026-12-23, umgesetzt.** ROADMAP Phase 3 „Musik und Soundeffekte“.

Alles wird zur Laufzeit synthetisiert. Es gibt keine Sample-Dateien. Der Code liegt in
`src/audio/` (Synth, Musik-Engine, Songs) und `src/game/music_pick.c` (welcher Song gerade läuft).

## Musik

**M1 – Zehn Songs, zehn Stimmungen** (acht aus B21, zwei für die Stadt aus B23). Jeder Wert aus `MusicTrack` (`src/audio/music.h`) hat einen Song:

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
| CITY_DAY (B23) | 102 BPM, Swing 10 % | F-Dorisch, Septakkorde | entspannter Neon-Synth-Groove (M13) |
| CITY_NIGHT (B23) | 80 BPM | F-Äolisch (gleicher Grundton) | langsamer, dunkler; tiefes Pad, sparsames Arpeggio (M13) |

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
- Offene Stadt (B23): CITY_DAY oder CITY_NIGHT nach der Uhr (M14).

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
22-kHz-Mono-WAV (je 1,3 MB) in `docs/audio_previews/` (Pegel = Spiel + 6 dB); die Stadt-Songs
sind `09_city_day.wav` und `10_city_night.wav`.

**M13 – Die Stadt (B23, CITY_SPEC C36).** Zwei Songs für NEON ROW, beide auf F, damit das
Überblenden mit der Uhr nach derselben Straße klingt.
- **CITY_DAY** (102 BPM, Swing 10 %, F-Dorisch, Akkorde i–IV–VII–IV): entspannter Neon-Groove.
  Synkopierter Säge-Bass, Puls-Arpeggio in Achteln, Kick auf 1 und „und“ von 2, Backbeat-Snare,
  offene Hi-Hats auf der Off-Beat, eine Frage-Antwort-Melodie über vier Takte. 24 Takte (56 s),
  Schleife ab Takt 3. Unter RUN (112 BPM), über HUB (76 BPM).
- **CITY_NIGHT** (80 BPM, F-Äolisch, Akkorde i–VI–iv–VII): langsamer und dunkler. Ein tiefes,
  geschlossenes Pad trägt (lauter und dunkler gefiltert als am Tag), das Arpeggio sind drei ferne
  Sinus-Pings in vier Takten mit langem Echo, ein langsamer Dreieck-Lead, Kick ohne Snare.
  16 Takte (48 s), Schleife ab Takt 3.
- Test `music_city_day_grooves_and_night_is_slower_and_darker` prüft das (Tempo, Swing, gleicher
  Grundton, Moll-Terz und -Sexte in der Nacht, Pad lauter und dunkler, Arpeggio ≤ 3 Töne pro Takt,
  keine Snare). Pegel nach dem Intro: Tag rms 0,049, Nacht 0,062; Spitze 0,41 / 0,39.
  Kosten wie die anderen Songs: 0,42 / 0,41 ms pro Sekunde Musik auf dem Mac.

**M14 – Welcher Stadt-Song.** `music_pick` gibt in `GAME_MODE_CITY` CITY_NIGHT zurück, wenn
`world_is_night` gilt (20:00–06:00), sonst CITY_DAY. `life_update` merkt sich den Song in
`LifeState.music` und ändert ihn nicht, solange ein Dialog läuft (`dlg_active`): ein Gespräch über
den Sonnenaufgang behält die Nacht-Musik bis zu seinem Ende. Der Wechsel selbst ist das normale
Überblenden (M3, 1 s). Test `music_pick_city_day_night_and_dialogue_keeps_it`.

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
- HORN (B23, C77): Autohupe, zwei Rechtecke eine große Terz auseinander (400 + 500 Hz), flach gehalten, leicht
  gedämpft, 0,32 s. Kommt, wenn ein Auto für den Spieler anhält (einmal pro Halt), nur wenn das Auto im Bild ist.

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
