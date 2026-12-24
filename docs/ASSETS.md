# CHROME//OVERDRIVE – Asset-Liste für Phase 3 (Vertical Slice "Undercity")

**Version 1.1** · 2026-12-22 · Status: **freigegeben** (A1–A14)

Diese Liste sagt, welche Grafiken wir für den Vertical Slice brauchen, in welcher Größe, in welchem
Format, und wie du sie bei ChatGPT anfragst. Freigegebene Regeln aus GDD, COMBAT_SPEC, PROGRESSION_SPEC
und RUN_SPEC gelten unverändert; vor allem die Signalfarben aus COMBAT_SPEC 9.

## Versionsverlauf

| Version | Datum | Änderung |
|---|---|---|
| 0.1 | 2026-12-22 | Erste Fassung: Größen aus dem laufenden Spiel abgeleitet, Liste, Prompt-Vorlagen |
| 1.0 | 2026-12-22 | A1–A14 freigegeben, ohne Änderung |
| 1.1 | 2026-12-22 | Korrektur: Die Tabelle in A7 hat 28 Farben, nicht 32. Es gilt die Tabelle; A3 ("32 Farben") ist die Obergrenze, 4 Plätze bleiben frei. Dein Asset-Sheet (`concept-art/asset-sheets/`) ist die Stilvorlage |

---

## 1. Woher die Größen kommen

- Bildschirm der PSP: **480 × 272 Pixel** (GDD 6).
- Kamera heute: isometrisch, 45° gedreht, 30° geneigt, Zoom 1,45 (`src/game/draw.c`).
  Ein Weltmaß **E** erscheint waagrecht als etwa **1,45 Pixel**, senkrecht als etwa **1,26 Pixel**.
- Eine Figur ist 36 E hoch (Körper 28 + Kopf 8) und damit **etwa 45 Pixel hoch** auf dem Bildschirm.
  Das passt zur Vorgabe im GDD (40–48 Pixel).
- Texturen auf der PSP: Seitenlängen sind **Zweierpotenzen** (8, 16, 32, 64, 128, 256, höchstens 512),
  Farben als **Palette mit 16 Farben (T4) oder 256 Farben (T8)** (GDD 6). Darum sind alle Endgrößen
  unten Zweierpotenzen.

## 2. Die wichtigste Regel: ChatGPT liefert Vorlagen, das Spiel bekommt umgerechnete Dateien

ChatGPT erzeugt Bilder in 1024 × 1024, 1536 × 1024 oder 1024 × 1536 Pixeln. Es kann **keine** echten
64-×-64-Pixel-Sprites mit festem Raster liefern: Die "Pixel" sind unterschiedlich groß, die Kanten
weich, die Frames nicht genau ausgerichtet. Deshalb:

1. Du lässt bei ChatGPT **große Vorlagen** im Pixel-Art-Stil erzeugen (Format unten in Abschnitt 6).
2. Ich baue in Phase 3 einen **Konverter auf dem Mac** (`tools/sprite_pack`, steht schon in der
   ROADMAP). Er schneidet die Figuren am Hintergrund aus, verkleinert sie pixelgenau
   (nächster Nachbar) auf die Endgröße, richtet die Füße auf einer Grundlinie aus, rechnet die Farben
   auf unsere Palette um und packt alles in T4/T8-Atlanten für die PSP.
3. Was danach unsauber aussieht (ein verrutschter Arm, ein Frame passt nicht), korrigierst du in
   einem Pixel-Editor (Aseprite, LibreSprite oder Piskel) **in der Endgröße**.

Erwartung, ehrlich: Einzelbilder (Texturen, Requisiten, Icons, Porträts) gelingen mit ChatGPT gut.
**Animationen** sind die Schwachstelle: Von Frame zu Frame ändern sich Details. Plane für jede
Animation Nacharbeit ein, oder lass ChatGPT nur die Schlüsselposen machen und zeichne die
Zwischenbilder selbst.

## 3. Feste Vorgaben für jede Grafik (Vorschläge A1–A6)

| ID | Vorgabe |
|---|---|
| A1 | **Endgrößen:** Figuren in Zellen von **64 × 64** Pixeln (Figur selbst 44–48 Pixel hoch, der Rest ist Platz für Waffe und Ausholbewegung). Elite: Zelle 64 × 64, Figur bis 52 Pixel. Miniboss **128 × 128**, Boss **128 × 128** (Figur bis 110 Pixel). Kleine Gegner (Drohne) **48 × 48** in einer 64er-Zelle |
| A2 | **Richtungen:** 5 gezeichnete Richtungen **S, SO, O, NO, N** (Bildschirmrichtungen); SW, W, NW entstehen durch Spiegeln (GDD 6). Bei ChatGPT immer **eine Richtung pro Bild** anfragen |
| A3 | **Palette:** eine gemeinsame Hauptpalette mit 32 Farben (Abschnitt 4). Pro Figur höchstens 16 Farben daraus (T4); Umgebung bis 256 (T8). Der Konverter rechnet auf die Palette um |
| A4 | **Reservierte Farben:** Die Signalfarben aus COMBAT_SPEC 9 gehören dem Spiel, nicht den Sprites. Figuren dürfen **kein** reines Weiß als große Fläche, **kein** grelles Signal-Rot, **kein** Signal-Gelb, **kein** Cyan-Leuchten und **kein** Violett-Leuchten tragen. Diese Effekte legt der Code darüber |
| A5 | **Licht:** Licht kommt von oben links. Umrisse 1 Pixel, dunkel (nicht schwarz, sondern das dunkelste Blau der Palette). Keine weichen Verläufe, kein Anti-Aliasing, keine Bewegungsunschärfe |
| A6 | **Dateien von dir:** PNG, RGBA mit **transparentem Hintergrund**. Wenn ChatGPT keinen transparenten Hintergrund schafft: einfarbig **#FF00FF** (Magenta), diese Farbe nirgends in der Figur. Ablage in `assets/src/<gruppe>/` mit Dateinamen nach Abschnitt 7 |

## 4. Hauptpalette (Vorschlag A7)

Abgeleitet aus den Konzeptbildern in `concept-art/` und den Farben im heutigen Code.

| Gruppe | Farben (Hex) |
|---|---|
| Nacht, Umrisse, Schatten | `#08091A` `#121528` `#1E2036` `#2A2D48` `#3A3D5E` |
| Asphalt, Beton, Metall | `#4A4E6E` `#62678A` `#7E84A6` `#A3A9C4` `#CDD2E4` |
| Neon Pink (Welt) | `#5E1048` `#A3207A` `#E03CB4` `#FF7AD8` |
| Neon Blau (Welt) | `#10305E` `#1E5AA8` `#3C8CF0` |
| Warm (Lampions, Haut, Rost) | `#4A2418` `#8A4428` `#C8743C` `#F0B070` `#FFD8A8` |
| Gang-Orange (Chrome Jackals) | `#B04A10` `#E87A20` |
| Grün (Leuchtschrift, selten) | `#1E6040` `#3CC080` |
| Spieler-Akzent | `#7A1E2E` `#C83048` (Mantelfutter, Augen) |
| Reserviert für Signale (nur Code) | `#FFFFFF` Weiß · `#FF3240` Rot · `#FFDC3C` Gelb · `#28E6FF` Cyan · `#BE50FF` Violett |

## 5. Die Liste

Spalten: **Datei** (Name ohne Endung), **Endgröße**, **Frames** (Anzahl Bilder der Animation),
**Richt.** (gezeichnete Richtungen), **Bilder bei ChatGPT** (wie viele Anfragen, wenn eine Anfrage
eine Animation in einer Richtung ist).

### 5.1 Spieler (Prio 1)

Der Spieler hat Katana und Mono-Hammer im Nahkampf (B12). Vorschlag **A8**: Körper mit Nahkampfwaffe
**als ein Sprite pro Waffe** (ein Satz "Katana", ein Satz "Hammer"); die Fernkampfwaffe (Pistole,
Shotgun) als **kleines eigenes Sprite**, das der Code an die Hand setzt. Das spart die Hälfte der
Arbeit gegenüber Körper und Waffe ganz getrennt.

| Datei | Endgröße | Frames | Richt. | Hinweis |
|---|---|---|---|---|
| `player_ref` | 256 × 256 | 1 | 5 auf einem Bild | Referenzblatt (Turnaround), Grundlage für alle weiteren Anfragen |
| `player_idle` | 64 × 64 | 4 | 5 | Atmen, Mantel bewegt sich leicht |
| `player_run` | 64 × 64 | 6 | 5 | |
| `player_dash` | 64 × 64 | 3 | 5 | flach nach vorn, Mantel weht |
| `player_katana_light1` / `_light2` / `_light3` | 64 × 64 | 4 / 4 / 5 | 5 | 3er-Combo; Frame 1 = Ausholen, dann Schlag, dann Erholung |
| `player_katana_heavy` | 64 × 64 | 6 | 5 | 2 Frames Aufladen (wird gehalten), 4 Frames Schlag |
| `player_hammer_light1` / `_light2` | 64 × 64 | 5 / 5 | 5 | langsamer, schwerer |
| `player_hammer_heavy` | 64 × 64 | 7 | 5 | Aufladen, dann Rundum-Schlag (360°) |
| `player_guard` | 64 × 64 | 2 | 5 | Klinge quer vor dem Körper |
| `player_parry` | 64 × 64 | 3 | 5 | kurzer Gegenstoß |
| `player_shoot` | 64 × 64 | 3 | 5 | Arm ausgestreckt, ohne Waffe (Waffe kommt aus `weapon_*`) |
| `player_hack` | 64 × 64 | 3 | 5 | Hand am Kopf-Interface |
| `player_armblade` | 64 × 64 | 4 | 5 | Klinge fährt aus dem Unterarm, Ausfallschritt |
| `player_switch` | 64 × 64 | 2 | 5 | Waffe wechseln |
| `player_hit` | 64 × 64 | 2 | 5 | |
| `player_stagger` | 64 × 64 | 4 | 5 | |
| `player_finisher_katana` | 64 × 64 | 8 | 3 (S, O, N) | Exekution, gespiegelt für die anderen |
| `player_death` | 64 × 64 | 6 | 2 (S, O) | |
| `weapon_pistol` / `weapon_shotgun` | 32 × 16 | 2 (ruhig, Rückstoß) | 5 | Waffe allein, für die Hand |
| `portrait_player` | 64 × 64 | 1 | – | für das HUD wie im Konzeptbild |

### 5.2 Gegner der Chrome Jackals (Prio 2)

Vorschlag **A9**: Gegner tragen ihre Waffe **im Sprite** (kein Waffenwechsel). Gegner brauchen
**sichtbares Ausholen**: Frame 1 jedes Angriffs ist eine deutliche Ausholbewegung (Hinweis H1 aus dem
Testspiel 1a). Das weiße bzw. rote Aufblitzen legt der Code darüber (A4).

| Datei | Endgröße | Frames | Richt. | Hinweis |
|---|---|---|---|---|
| `punk_ref` | 256 × 256 | 1 | 5 | Street Punk: Irokese pink, Lederweste, Messer |
| `punk_idle` / `_run` / `_attack` / `_hit` / `_stagger` / `_death` | 64 × 64 | 4 / 6 / 5 / 2 / 4 / 6 | 5 (Tod: 2) | Angriff: 2 Frames Ausholen, 1 Stich, 2 Erholung |
| `gunslinger_ref` | 256 × 256 | 1 | 5 | langer Mantel, Hut, Pistole |
| `gunslinger_idle` / `_run` / `_aim` / `_shoot` / `_hack` / `_hit` / `_stagger` / `_death` | 64 × 64 | 4 / 6 / 2 / 3 / 3 / 2 / 4 / 6 | 5 (Tod: 2) | `_aim` = Waffe angelegt (dazu zeichnet der Code die Laserlinie) |
| `drone_ref` | 128 × 128 | 1 | 1 | Wachdrohne der Machine Division, Stahl, 4 Rotoren |
| `drone_fly` / `_shoot` / `_low` / `_hit` / `_death` | 48 × 48 | 4 / 3 / 2 / 2 / 5 | 3 (S, O, N) | Rotoren drehen; `_low` = tief fliegend nach dem Schuss |
| `shield_ref` + Satz wie Punk, dazu `_block` | 64 × 64 | wie Punk, `_block` 2 | 5 | **neuer 4. Gegnertyp** aus dem Konzeptbild (Schildträger); Regeln folgen als Vorschlag, wenn wir ihn bauen |
| `razor_ref` | 256 × 256 | 1 | 5 | Elite: schwarzes Chrom, rote Schulterplatten, Katana |
| `razor_*` | 64 × 64 | Satz wie `player_katana_*` ohne Hammer, dazu `_od` (2) | 5 | gleiche Bewegungen wie der Spieler (gleiche Frame-Daten) |

### 5.3 Miniboss und Boss (Prio 4)

| Datei | Endgröße | Frames | Richt. | Hinweis |
|---|---|---|---|---|
| `miniboss_ref` | 512 × 512 | 1 | 3 | z. B. schwerer Sicherheits-Mech wie im 2. Konzeptbild |
| `miniboss_*` | 128 × 128 | idle 4, walk 6, 3 Angriffe je 6, hit 2, stagger 4, death 8 | 3 (S, O, N) | |
| `boss_ref` | 512 × 512 | 1 | 3 | Gang-Anführer der Chrome Jackals, 2–3 Phasen |
| `boss_*` | 128 × 128 | pro Phase idle 4, walk 6, 3–4 Angriffe je 6, Phasenwechsel 8 | 3 | |

Die Angriffe des Bosses legen wir erst in einer Boss-Spezifikation fest; die Liste hier ist der Rahmen.

**Umsetzung als Code-Pixelart (Phase 3, `tools/art/boss.py`, Dateien in `assets/fix/boss/`).**
Noch nicht freigegeben, deine Entscheidung:

- **Miniboss = "Enforcer"** aus deinem Asset-Sheet A: ein massiger Schläger der Chrome Jackals mit
  Chrom-Arm (rechts), grauem Flat-Top, Cyber-Auge, Weste mit Jackal-Zeichen. Der schwere Mech
  ("Aegis Unit-03") aus den Sheets ist **nicht** gebaut; er passt besser zu einer späteren
  Aegis-Zone.
- **Boss = Anführer der Chrome Jackals** mit schwerer Cyberware: Chrom-Arm mit eingebauter Kanone
  (links), Hackmesser (rechts), Chrom-Kiefer, pinker Irokese. **Phase 1** Gang-Mantel (schwarz,
  orange Kanten, Jackal-Wappen auf dem Rücken). **Phase 2** Mantel abgerissen, Chrom-Brustplatten
  frei, eine Platte beschädigt. **Phase 3** Overdrive: pinke Neon-Nähte, leuchtender Brustkern,
  beide Augen pink, geduckte Haltung. Kein Cyan (reserviert). Alle drei Phasen teilen eine
  Palette mit 16 Farben (eine T4-CLUT).
- Dateinamen: `miniboss_<anim>_<s|e|n>.png` mit `idle` 4, `walk` 6, `attack_a` 6 (Überkopf-Schlag),
  `attack_b` 6 (Ansturm), `attack_c` 6 (Bodenschlag mit flachem pinkem Schockring), `hit` 2,
  `stagger` 4, `death` 8. Boss: `boss_p<1|2|3>_<anim>_<s|e|n>.png` mit `idle` 4, `walk` 6,
  `attack_a` 6 (Hackmesser-Hieb), `attack_b` 6 (Armkanone, 2 Schüsse), `attack_c` 6 (Phase 1
  Schulter-Ansturm, Phase 2 Sprung mit Schockring, Phase 3 Drehangriff), `phase` 8 (Phase 1:
  Auftritt, Phase 2: Mantel ab, Phase 3: Overdrive zündet, mit Schockring).
- Frame 1 (bzw. 1 und 2) jedes Angriffs ist das Ausholen (H1). Füße auf Zeile 116, Körper auf
  Spalte 64 in `idle`. Mündungsfeuer und Kugeln kommen aus `fx_*`.
- Build 24 benutzt den Enforcer im Spiel (COMBAT_SPEC V83): Kombo `attack_a`, Ansturm `attack_b`,
  Bodenschlag `attack_c`, dazu `idle`, `walk`, `hit`, `stagger`, `death`.
- Nicht in der Liste und darum nicht gebaut: `boss_*_hit`, `boss_*_stagger`, `boss_death`. Wenn
  die Boss-Spezifikation sie braucht, kommen sie dazu.

### 5.4 Welt: Texturen für die 3D-Module (Prio 3)

Die Welt bleibt 3D (Kästen und Flächen), die Texturen liegen darauf. Vorschlag **A10**: **1 Texel ≈
1 Bildschirmpixel**. Eine Bodenkachel **64 × 64** deckt damit ein Feld von **44 × 44 E** ab. Alle
Texturen müssen **nahtlos kachelbar** sein.

| Datei | Endgröße | Anzahl | Hinweis |
|---|---|---|---|
| `tex_floor_asphalt_a..d` | 64 × 64 | 4 Varianten | nass, Risse, Ölflecken |
| `tex_floor_concrete_a..b` | 64 × 64 | 2 | Gehweg |
| `tex_floor_metal_grate` | 64 × 64 | 1 | Gitter, Gully |
| `tex_floor_markings_a..c` | 64 × 64 | 3 | gelbe Linien, Zahlen, Warnstreifen (dunkles Gelb, nicht Signal-Gelb) |
| `tex_wall_brick_a..b` | 64 × 128 | 2 | Hauswand unten |
| `tex_wall_concrete_a..b` | 64 × 128 | 2 | |
| `tex_wall_shutter` | 64 × 64 | 1 | Rolltor |
| `tex_wall_window_lit` / `_dark` | 64 × 64 | 2 | Fenster für Fassaden |
| `tex_wall_graffiti_a..c` | 64 × 64 | 3 | eigene Motive, keine echten Marken |
| `tex_roof_edge` | 64 × 32 | 1 | Dachkante |
| `tex_railing` | 64 × 32 | 1 | Geländer, mit Transparenz |
| `tex_pipe_cable` | 64 × 32 | 1 | Rohre und Kabel, mit Transparenz |
| `tex_door_module` | 64 × 64 | 2 (zu / offen) | Übergang zwischen Bereichen (RUN_SPEC) |
| `tex_skyline_far` | 256 × 128 | 2 | Hintergrund-Hochhäuser, Silhouetten mit Lichtern |

### 5.5 Requisiten und Neon (Prio 3)

Requisiten als **Sprites** (Billboards), weil sie auf der PSP günstiger sind als eigene Modelle.
Jeweils **eine** Ansicht aus der Spielkamera (isometrisch von SO).

| Datei | Endgröße | Hinweis |
|---|---|---|
| `prop_crate_a..b` | 32 × 32 | Holz- und Metallkiste |
| `prop_barrel` | 32 × 32 | |
| `prop_dumpster` | 64 × 32 | |
| `prop_vending` | 32 × 64 | Getränkeautomat, leuchtet |
| `prop_ramen_stall` | 128 × 64 | Garküche wie im Konzeptbild, mit Hocker |
| `prop_lantern` | 16 × 32 | rote Papierlaterne, 2 Frames Flackern |
| `prop_streetlamp` | 16 × 64 | |
| `prop_ac_unit` | 32 × 32 | Klimaanlage an der Wand |
| `prop_pillar` | 32 × 64 | Säule (RUN_SPEC: Säulen in Räumen) |
| `prop_merchant_stand` | 64 × 64 | Händler (Waffenhändler) |
| `prop_cyberdoc_chair` | 64 × 64 | Chromeklinik |
| `prop_blackmarket_crate` | 64 × 32 | Black Market |
| `npc_merchant` / `npc_cyberdoc` / `npc_fixer` | 64 × 64 | je idle 4 Frames, Richtung S |
| `neon_sign_a..f` | 64 × 32 bis 64 × 128 | 6 Leuchtschilder: Ramen, Werkzeug, Totenkopf, Pfeil, Kanji-artige Zeichen, Bar. Eigene Fantasietexte, keine echten Marken und keine echten Firmennamen |
| `neon_sign_*_off` | gleiche Größe | ausgeschaltete Version zum Flackern |

### 5.6 Effekte (Prio 2)

Vorschlag **A11**: Effekte zeichnest du **weiß bzw. hell auf transparent**; der Code färbt sie ein
(so bleiben die Signalfarben beim Code). Mit Transparenz und additiv gezeichnet.

| Datei | Endgröße | Frames | Hinweis |
|---|---|---|---|
| `fx_slash_light` | 64 × 64 | 4 | Schwungbogen Katana |
| `fx_slash_heavy` | 128 × 64 | 5 | |
| `fx_slam_ring` | 128 × 64 | 6 | Hammer-Rundumschlag, flacher Ring am Boden |
| `fx_hit_spark` | 32 × 32 | 4 | Funken bei Treffern |
| `fx_parry_flash` | 64 × 64 | 4 | Parade |
| `fx_muzzle` | 16 × 16 | 2 | Mündungsfeuer |
| `fx_bullet` | 8 × 8 | 1 | Kugel; Shotgun-Schrot nutzt dasselbe kleiner |
| `fx_shock_trail` | 32 × 16 | 4 | Schockspur beim Dash (B16) |
| `fx_hack_glyphs` | 32 × 32 | 6 | Datenzeichen beim Upload |
| `fx_od_glitch` | 64 × 64 | 4 | Glitch-Streifen (Overdrive, wird cyan eingefärbt) |
| `fx_dust` | 32 × 16 | 4 | Staub beim Dash und Landen |
| `fx_explosion_small` | 64 × 64 | 6 | Tod der Drohne |
| `fx_oil_splat` / `fx_blood_splat` | 32 × 32 | 3 | Treffer an Maschine bzw. Mensch |
| `fx_puddle_ripple` | 16 × 8 | 4 | Regentropfen in Pfützen |

Regen, Nachbilder im Overdrive und Bodenspiegelungen macht der Code; dafür brauchst du nichts.

### 5.7 HUD und Menüs (Prio 2)

| Datei | Endgröße | Anzahl | Hinweis |
|---|---|---|---|
| `hud_frame_top_left` | 128 × 64 | 1 | Rahmen für Porträt, HP, RAM wie im Konzeptbild (Balken zeichnet der Code) |
| `hud_frame_slot` | 32 × 32 | 1 | Rahmen für Waffen-/Fähigkeits-Icons |
| `icon_weapon_katana` / `_hammer` / `_pistol` / `_shotgun` | 32 × 32 | 4 | |
| `icon_hack_block` / `_short` / `_odbreak` | 32 × 32 | 3 | Quickhacks |
| `icon_status_burn` / `_slow` / `_blocked` / `_jammed` / `_stun` / `_odblocked` | 16 × 16 | 6 | |
| `icon_upgrade_*` | 32 × 32 | 12 | die 12 Upgrades aus PROGRESSION_SPEC R5 |
| `icon_implant_*` | 32 × 32 | 6 | die 6 Implantate aus PROGRESSION_SPEC R16 |
| `icon_pickup_credits` / `_ram` / `_hp` / `_item` | 16 × 16 | 4 | Pickups am Boden, 2 Frames Glänzen |
| `card_frame` | 128 × 128 | 1 | Karte für die Level-Auswahl (Text schreibt der Code) |
| `shop_frame` | 256 × 256 | 1 | Händler-Fenster |
| `minimap_icons` | 8 × 8 | 6 | Start, Kampf, Händler, Elite, Ausgang, Spieler |
| `font_main` | 8 × 8 pro Zeichen, Atlas 128 × 64 | 1 | Bitmap-Schrift, ASCII 32–127; besser selbst zeichnen oder eine freie Pixelschrift nehmen |
| `logo_title` | 256 × 64 | 1 | CHROME//OVERDRIVE-Schriftzug |
| `title_background` | 480 × 272 | 1 | Titelbild |

### 5.8 PSP-Startbild im XMB (Prio 5)

Feste Größen der PSP (für `EBOOT.PBP`):

| Datei | Größe | Hinweis |
|---|---|---|
| `ICON0` | 144 × 80 | Spielsymbol im Menü |
| `PIC1` | 480 × 272 | Hintergrund im Menü |
| `PIC0` | 310 × 180 | optional, Infobild über dem Hintergrund |

### 5.9 Umfang auf einen Blick

| Gruppe | Anfragen bei ChatGPT (ca.) | Endbilder (ca.) |
|---|---|---|
| Spieler | 1 Referenz + 21 Animationen × 5 Richtungen ≈ 100 | 380 Frames |
| Gegner (4 Typen + Razor) | 5 Referenzen + ≈ 150 | 560 Frames |
| Miniboss und Boss | 2 Referenzen + ≈ 60 | 230 Frames |
| Welt-Texturen | ≈ 30 | 30 |
| Requisiten, NPCs, Neon | ≈ 35 | 45 |
| Effekte | ≈ 16 | 60 Frames |
| HUD, Icons, Menüs | ≈ 15 Sammelbilder | 60 |
| XMB-Bilder | 3 | 3 |

Speicher: Eine 64-×-64-Zelle in T4 braucht 2 KB. Alle Figuren zusammen sind damit etwa 2,5 MB im
RAM (die PSP-3000 hat 64 MB); im VRAM liegen nur die gerade sichtbaren. Das passt.

## 6. So fragst du ChatGPT

### 6.1 Reihenfolge (Vorschlag A12)

1. **Stilprobe:** eine Bodenkachel, eine Kiste, ein Leuchtschild. Ich baue daran den Konverter und
   zeige dir das Ergebnis im Spiel, bevor wir in die Masse gehen.
2. **Spieler-Referenzblatt**, dann Spieler `idle` und `run` in einer Richtung (S). Prüfen im Spiel.
3. Restliche Spieler-Animationen, dann die Gegner in der Reihenfolge Punk, Gunslinger, Drohne,
   Razor, Schildträger.
4. Effekte und HUD, dann Welt und Requisiten, dann Boss und Miniboss, zuletzt XMB-Bilder.

### 6.2 Allgemeine Regeln für jeden Prompt

- Prompts auf **Englisch** schreiben; das versteht der Bildgenerator am zuverlässigsten.
- Immer **dasselbe Stil-Kopfstück** (6.3) an den Anfang setzen.
- Bei Figuren **immer das Referenzblatt mit anhängen** und schreiben "same character as the attached
  reference". Für jede weitere Animation auch **ein fertiges Bild derselben Figur** mit anhängen.
- **Eine Animation, eine Richtung, ein Bild.** Die Frames **in einer Reihe von links nach rechts**,
  mit deutlichem Abstand, alle gleich groß, Füße auf derselben Höhe.
- Format **1536 × 1024** (quer) für Animationen, **1024 × 1024** für Einzelbilder und Referenzen.
- Wenn ChatGPT den Hintergrund nicht transparent macht: "solid flat #FF00FF magenta background".
- Bilder **als PNG herunterladen**, nicht als Screenshot.
- Bekommst du etwas Unbrauchbares: nicht viele Korrekturen hintereinander, sondern einen **neuen
  Chat** mit Kopfstück, Referenz und dem verbesserten Prompt.

### 6.3 Stil-Kopfstück (immer zuerst einfügen)

```
STYLE: 16-bit era pixel art for a handheld game, crisp hard pixels, no anti-aliasing, no blur,
no gradients, no text, no watermark. Dark cyberpunk city at night in the rain, neon pink and
electric blue accents, warm lantern light. Light comes from the upper left. 1-pixel dark navy
outlines (#08091A), not pure black. Limited palette, at most 16 colors per character.
Do NOT use bright pure white, bright signal red, bright yellow, glowing cyan or glowing violet
on characters (the game adds those as effects).
Camera: isometric view from above at about 30 degrees, like a classic isometric action RPG.
```

### 6.4 Vorlage: Referenzblatt einer Figur

```
[STYLE block]

TASK: Character reference sheet (turnaround) for a pixel art sprite.
Character: <description, e.g. "the player: a lean cyber-ronin, silver short hair, black long coat
with dark red inner lining, red glowing eyes visor, katana on the back, black boots">.
Show the SAME character 5 times in one row, standing idle, facing: south (toward the camera),
south-east, east, north-east, north (away from the camera).
Each figure about 180 pixels tall in this image, same height, feet on one baseline, wide gaps.
Transparent background (if not possible: solid flat #FF00FF magenta).
Image size 1024x1024.
```

### 6.5 Vorlage: eine Animation in einer Richtung

```
[STYLE block]

TASK: Sprite animation strip for a pixel art game.
Use EXACTLY the same character as in the attached reference sheet (same colors, same proportions,
same outfit). Facing: <south-east>.
Animation: <katana light attack 1: frame 1 wind-up with the blade pulled back clearly,
frame 2 fast horizontal slash, frame 3 follow-through, frame 4 recovery back to guard>.
<4> frames in ONE horizontal row, left to right, equal spacing, every frame the same size,
feet on the same baseline, the character fully visible in every frame (weapon included).
Each figure about 180 pixels tall. No motion blur, no effects, no slash trails (the game adds them).
Transparent background (if not possible: solid flat #FF00FF magenta).
Image size 1536x1024.
```

### 6.6 Vorlage: nahtlose Textur

```
[STYLE block]

TASK: Seamless tileable texture, viewed straight from above (top-down, flat, no perspective).
Subject: <wet dark asphalt street with small cracks and a faint oil stain, reflections of pink
neon in small puddles>.
The texture must tile seamlessly on all four sides. Large readable pixel clusters (it will be
reduced to 64x64 pixels, so keep details big). No objects, no text.
Image size 1024x1024.
```

### 6.7 Vorlage: Requisit oder Leuchtschild

```
[STYLE block]

TASK: Single game prop sprite, seen from the isometric game camera (from the south-east, from above).
Subject: <a street ramen stall with a red cloth roof, two stools, steam, a paper lantern>.
Centered, fully visible, nothing cut off, nothing else in the image.
For neon signs: invented text or symbols only, no real brands, no real company names.
Transparent background (if not possible: solid flat #FF00FF magenta).
Image size 1024x1024.
```

### 6.8 Vorlage: Effekt

```
[STYLE block, but ignore the color rules]

TASK: Pixel art visual effect animation strip, WHITE and light grey only on a transparent
background (the game tints it).
Effect: <a fast curved katana slash arc, from thin to thick to fading>.
<4> frames in one horizontal row, equal spacing, same frame size, centered.
Image size 1536x1024.
```

### 6.9 Vorlage: Icon-Sammelbild

```
[STYLE block]

TASK: A grid of game UI icons, 4 columns x 3 rows, each icon in its own equal square cell with
wide gaps, simple bold shapes readable at 32x32 pixels, one icon per cell, no text.
Icons: <1 parry that heals, 2 lightning trail behind a dash, 3 bullet bouncing back, ...>.
Transparent background (if not possible: solid flat #FF00FF magenta).
Image size 1024x1024.
```

## 7. Dateinamen und Ablage (Vorschlag A13)

```
assets/src/<gruppe>/<name>_<richtung>.png        Animation in einer Richtung
assets/src/<gruppe>/<name>.png                    Einzelbild oder Referenz
```

- Gruppen: `player`, `enemy`, `boss`, `world`, `prop`, `fx`, `ui`, `xmb`.
- Richtung: `s`, `se`, `e`, `ne`, `n`. Beispiel: `assets/src/player/player_katana_light1_se.png`.
- Nur Kleinbuchstaben, Ziffern und `_`.
- Die Original-PNGs von ChatGPT bleiben in `assets/src/` (Quelle). Was der Konverter erzeugt, liegt
  in `assets/build/` und wird nicht von Hand geändert. Deine Pixel-Korrekturen in Endgröße kommen
  nach `assets/fix/` mit demselben Namen; der Konverter nimmt dann diese Datei statt der Vorlage.

## 8. Rechte (Vorschlag A14)

- Keine echten Marken, Firmennamen, Logos oder Figuren aus anderen Spielen oder Filmen, auch nicht
  in Graffiti oder auf Leuchtschildern ("KAZE CORP." im Konzeptbild ist erfunden; so soll es bleiben).
- Prüfe vor einer Veröffentlichung die aktuellen Nutzungsbedingungen von OpenAI für erzeugte Bilder.

## 9. Festlegungen, freigegeben 2026-12-22

| ID | Frage | Entscheidung |
|---|---|---|
| A1 | Welche Endgrößen? | Zellen 64 × 64 für Figuren (Figur 44–48 Pixel), Elite bis 52, Drohne 48 × 48, Miniboss und Boss 128 × 128 |
| A2 | Wie viele Richtungen? | 5 gezeichnet (S, SO, O, NO, N), 3 gespiegelt; eine Richtung pro Anfrage |
| A3 | Wie viele Farben? | gemeinsame Hauptpalette mit 32 Farben, Figur T4 (16 Farben), Umgebung T8 |
| A4 | Signalfarben? | bleiben dem Code vorbehalten, nie groß in Sprites |
| A5 | Licht und Umriss? | Licht oben links, 1-Pixel-Umriss in Dunkelblau, kein Anti-Aliasing |
| A6 | Dateiformat von dir? | PNG RGBA, transparent, sonst Magenta #FF00FF |
| A7 | Welche Palette? | die Tabelle in Abschnitt 4 |
| A8 | Körper und Waffe getrennt? | Spieler: ein Satz pro Nahkampfwaffe, Fernkampfwaffe als eigenes kleines Sprite (ersetzt "Körper und Waffe getrennt" aus GDD 6, das dort als Vorschlag steht) |
| A9 | Gegnerwaffen? | im Gegner-Sprite; jeder Angriff beginnt mit einem deutlichen Ausholen (H1) |
| A10 | Texeldichte der Welt? | 1 Texel ≈ 1 Bildschirmpixel, Bodenkachel 64 × 64 = 44 × 44 E |
| A11 | Effektfarben? | Effekte weiß auf transparent, der Code färbt ein |
| A12 | Reihenfolge? | Stilprobe, Spieler, Gegner, Effekte und HUD, Welt, Bosse, XMB |
| A13 | Ablage? | `assets/src`, `assets/fix`, `assets/build` wie in Abschnitt 7 |
| A14 | Rechte? | keine echten Marken und fremden Figuren |

## 10. Vorschläge aus Build 18 (Konverter und Engine), noch nicht freigegeben; ab A29 Auftrag Nutzer 2026-12-23, umgesetzt

| ID | Frage | Vorschlag |
|---|---|---|
| A15 | Archivformat? | Eine Datei `chrome.pak` neben der EBOOT, Version 1, Kopf 64 Byte, Adler-32 über den Rest, Seiten/Sprites/Frames als Tabellen (je 16 Byte ausgerichtet); beim Start einmal öffnen, lesen, schließen |
| A16 | Wie viele Farben je Figur? | Höchstens 15 Farben + transparent je T4-Seite (eine CLUT mit 16 Einträgen). 68 Streifen der Grafik haben 16 Farben: der Konverter legt die seltenste Farbe (1–3 % der Pixel) auf die nächste und warnt. Besser: die Grafik-Generatoren begrenzen auf 15 |
| A17 | Seitenformat? | Figuren, Effekte, Icons T4 (eine CLUT je Seite, Seiten nach Familie), Welt-Texturen T8 mit gemeinsamer 256er-CLUT (A7-Palette), jede Textur auf eigener Seite (GU_REPEAT) |
| A18 | Nicht ganz nahtlose Texturen aus `assets/src`? | Der Konverter blendet an einer sichtbaren Kante 8 Pixel weich über (Asphalt: Naht 1,70 → 0,80) und meldet die Naht je Achse. Gemeldet, noch nicht kachelbar: `tex_floor_concrete_b` (x 1,9 / y 1,8), `tex_wall_brick_a/b`, `tex_wall_concrete_a` (beide Achsen); nur waagerecht gedachte (Rolladen, Dachkante, Skyline, Tür) sind in y absichtlich nicht kachelbar |
| A19 | Figurenhöhe bei ChatGPT-Quellen? | Eine Figur aus `assets/src` wird auf 46 px Höhe (64er-Zelle), 104 px (128er) bzw. 34 px (Drohne 48er) skaliert, mit einem Maßstab für alle Frames |
| A20 | Waffen-Griffpunkt? | (16, 8) in der 32 × 16-Zelle, wie die Spieler-Grafik ihn festlegt; die Hand je Frame kommt aus `player_anchors.json` ins Archiv |
| A21 | Tiefe der Figuren? | Billboards stehen 3 E zur Kamera hin vor ihrem Fußpunkt, damit Füße und Schatten nicht im Boden flimmern |
| A22 | Parier-Animation? | 15 Frames nach `EV_PARRY` / `EV_PERFECT_PARRY` beim Parierenden |
| A23 | Was liegt im VRAM? | 1168 KB frei: Seiten in der Reihenfolge Spieler, Punk, Gunslinger, Drohne, Razor, Schild, Waffen, Effekte, Welt; der Rest (Boss, UI, Requisiten, Schilder, 2,6 MB) wird aus dem RAM gelesen |
| A24 | Bodenkacheln? | 64 × 64 Texel auf 44 × 44 E (A10), meist `tex_floor_asphalt_a`, b–d gestreut; außerhalb der Arena 60 % dunkler wie bisher |
| A25 | Wie lange liegen Leichen? | 120 Frames (2 s): Todesanimation, dann das letzte Frame gehalten, bis der Platz neu vergeben wird |
| A26 | Wo stehen Requisiten und der Händler? (Build 19, schon eingebaut, rückbaubar) | Säulen bleiben 32 × 32 E Kollision, sehen aber aus wie ein Stapel aus Kisten und Fass; im Shop steht der Händler neben seinem Stand (dahinter verdeckte ihn das Bild des Stands); Laternen hängen paarweise an einer Leine über der hinteren Wand, nie auf dem Boden; Straßen-Requisiten stehen nur hinter den hinteren Wänden (−x, −y), nie vor der Arena und nie in einer Tür; 1–2 Leuchtschilder auf der hinteren Wand. Anordnung fest je Raum (`src/game/decor.c`, getestet). Fehlt eine Grafik, bleibt der graue Kasten |
| A27 | HUD aus den UI-Grafiken (Build 19, schon eingebaut, rückbaubar) | Oben links `hud_frame_top_left` mit Porträt-Ausschnitt (Gesicht und Visor), HP-Balken und Zahl, RAM-Pips in den Rinnen des Rahmens; OD-Balken in einer gleich aussehenden Rinne darunter, Dash-Pips darunter; Hack als Icon-Feld mit Name und RAM-Kosten; Zustände als 16×16-Icons mit Sekunden oder Stapeln; unten links Nahkampf-Icon, zweite Nahkampfwaffe gedimmt, Schusswaffen-Icon mit Name und Munition. Alle Texte in `font_main`. Fehlt eine Grafik, bleibt das alte HUD |
| A28 | Boden-Mischung (Build 19) | Asphalt a 56 %, b 34 %, Öl c 6 %, Pfütze d 3 %; Boden-Quellen aus `assets/src` werden ohne Neon-Farben umgerechnet (ihre Spiegelpunkte wiederholten sich als Raster) |
| A29 | Stealth-Gebäude: Texturen und Requisiten (Auftrag Nutzer 2026-12-23, umgesetzt) | Böden `tex_floor_facility_a/b` (64 × 64, Fliesen mit Fugen, b mit Leitstreifen) und Wand `tex_wall_facility_a` (64 × 128, Paneele mit Sockel), nahtlos in x und y. Requisiten in `tools/art/prop_facility.py`: `prop_terminal` (32 × 64, 4 Frames Bildschirm-Flackern), `prop_server_rack` (32 × 64, 4 Frames blinkende LEDs), `prop_vault_door` und `prop_door_locked` (64 × 64, Frame 0 zu mit roter Lampe, Frame 1 offen mit grüner), `prop_exit_hatch` (64 × 32, zu/offen), `prop_keycard` (16 × 16, 2 Frames Glanz), `prop_camera` (32 × 32, Lampe an/aus), `prop_cache` (32 × 32), `prop_desk` (64 × 32), `prop_locker` (32 × 64). Ankerpunkt unten Mitte wie alle Requisiten. Zustands-Requisiten: Frame 0 = zu, Frame 1 = offen |
| A30 | Geisel und Mini-Drohne (umgesetzt) | `npc_hostage_s` (64 × 64, 4 Frames): sitzt gefesselt auf einem Stuhl, Seil und Knebel, atmet und dreht den Kopf; Füße auf Zeile 58 wie alle Figuren, höchstens 40 px hoch. Nur Richtung s (sie bewegt sich nicht). `drone_mini_*`: dieselben Animationen wie die Drohne (fly 4, shoot 3, low 2, hit 2, death 5; Richtungen s/e/n), halb so groß in einer 24 × 24-Zelle, Anker (12, 20). Arme, Naben und Rotorblätter sind 1,35× dicker, Rotorscheiben und Kufen fehlen, damit sie klein noch lesbar ist. Gedacht für den Drohnen-Schwarm mit gemeinsamer Trefferbox |
| A31 | Stealth-UI (umgesetzt) | `icon_alert_suspicious` (gelbes „?“) und `icon_alert_spotted` (rotes „!“), 16 × 16, über dem Kopf der Wache. 32 × 32-Icons mit blauem Rand: `icon_obj_code`, `icon_obj_hostage`, `icon_obj_data`, `icon_obj_exit`, `icon_keycard`; `icon_camera_off` mit pinkem Rand. `hud_obj_panel` (128 × 40): Icon-Feld links (4, 4, 32 × 32), Textrinne (42, 8, 76 × 9), Fortschrittsrinne (42, 26, 76 × 4). Alle Maße stehen in `src/game/hud_art.h` (`HUD_OBJ_*`) und ein Test vergleicht sie mit `tools/art/ui_stealth.py` |
| A32 | Shop, Level-up-Karten, LV/CR-Feld, Minimap im HUD-Stil (umgesetzt, rückbaubar) | Level-up: bis zu 3 `card_frame` (128 × 128) mittig nebeneinander, 10 px Abstand, y = 72; oben Seltenheits-Linie, Name, Icon, Seltenheit, Stapel n/m, Text in 5 Zeilen. Shop: `shop_frame` (256 × 256) bei x = 112; Reiter in der Titelleiste, Credits rechts; Liste links mit Zeilen zu 20 px (Name; Art und Preis darunter), rechts Icon und Text des gewählten Eintrags, Fußzeile mit Tasten. Unten rechts neu `hud_frame_bottom_right` (160 × 32) mit LV, XP-Balken, „UP“, Credits und Cyberware-Platz. Minimap oben rechts als gezeichnetes Feld im HUD-Stil mit `minimap_icons`. Fehlt eine Grafik, bleibt das alte Bild |
| A33 | Kachelnähte (umgesetzt) | `tex_floor_concrete_b`, `tex_wall_brick_a/b`, `tex_wall_concrete_a` (und die Dachkante in x) sind jetzt nahtlos: ihre Fugen lagen genau auf der Bildkante, wir haben das Muster um ein paar Pixel verschoben (gleiches Aussehen). Ein Test prüft jede `tex_*`-Datei mit dem Maß des Konverters (Kantensprung ÷ mittlerer Sprung ≤ 1,5) auf den Achsen, auf denen sie kacheln soll. Der Konverter muss nicht mehr weich überblenden |
| A34 | Wand-Texturen im Lauf (umgesetzt, (Zeile in draw_sprites.c beim Zusammenführen von B20 ergänzt) wartet auf eine Zeile in draw_sprites.c) | Die hinteren Wände (−x, −y) bekommen Ziegel/Beton als Textur, 1 Kachel = 44 E breit, ohne Lücken an den Türen; Shop `tex_wall_concrete_b`, Elite/Ausgang `tex_wall_concrete_a`, sonst Ziegel a/b je Raum. Eine Wand = höchstens 40 Vierecke, ein Seitenwechsel. `draw_run.c` holt die Seite über die schwache Funktion `draw_sprites_tex_page(name, &w, &h)`; solange `draw_sprites.c` sie nicht hat, bleibt die flache Wand. Die Funktion ist 6 Zeilen (`pak_find`, Seite muss `PAK_SF_TEXTURE` sein, gibt die GU-Seite zurück) |
| A35 | Speicher (gemessen, `make assets`) | Vorher 470 Sprites, 1705 Frames, 77 Seiten, 3869 KB (T4 3129, T8 686). Nachher 509 Sprites, 1791 Frames, 80 Seiten, 3893 KB (T4 3134, T8 702): +24 KB. VRAM bleibt voll belegt (1168 KB); die Mini-Drohne und die Facility-Böden liegen im VRAM, Requisiten, UI und Geisel wie bisher im RAM |
| A36 | Neue Requisiten aus Build 21 | `prop_weapon_rack` (64 × 64, Waffenhändler, `tools/art/prop_vendor.py`), `prop_hub_couch` und `prop_hub_records` (Versteck, `tools/art/prop_hub.py`, HUB_SPEC H24). Auftrag Nutzer 2026-12-23, umgesetzt. |
| A37 | Minikarte und Händlerräume | `minimap_icons` hat nur 6 Bilder (Start, Kampf, Shop, Elite, Ausgang, Spielermarke). Händlerräume zeigen das Shop-Bild mit einem Buchstaben darüber: `+` Klinik, `W` Waffenhändler, `?` Black Market (`hud_minimap_icon`, `hud_minimap_letter`). Auftrag Nutzer 2026-12-23, umgesetzt. |

## 11. City (B23)

Erzeugt mit `python3 -m tools.art.city_world`, `city_prop`, `city_people` (inkl. `city_cars`, `city_portraits`) und `city_ui`; Liste und Zellen in `tools/sprite_pack/spec.py` (`CITY`, `CITY_PROPS`, `CITY_UI`). Vorschauen: `docs/previews/city_{world,prop,people,ui}.png`. Tests: `tools/art/test_city_{world,prop,people,ui,pack}.py`.

| Name | Größe | Bilder | Hinweise |
|---|---|---|---|
| `tex_city_road`, `_road_line`, `_sidewalk`, `_crosswalk`, `_plaza`, `_alley`, `_park`, `_water` | 32 × 32 T8 | 1 | nahtlos in x und y (`axis_seam` ≤ 1,5). **`_road_line`: die gestrichelte Linie (18 px Farbe, 14 px Lücke) liegt an der OBEREN Kante (Zeilen 0–2) und läuft entlang u**; der Renderer dreht die Kachel in Vierteldrehungen auf die gewünschte Seite; sie wiederholt sich nur entlang u. Zebrastreifen alle 16 px quer zu u. |
| `tex_facade_0..7_day`, `_night` | 64 × 64 T8 | 1 | 0 Beton, 1 Glas, 2 Ziegel, 3 Lagerhalle, 4 Ladenfront, 5 Megaturm, 6 Slum, 7 Konzern-Weiß. Ein Stockwerk = 32 px, kachelt in x und y. Tag und Nacht haben dasselbe Fensterraster; nachts dunklere Wand und beleuchtete Fenster (warm, Cyan, Magenta). |
| `tex_roof_0..3` | 32 × 32 T8 | 1 | 0 Teer mit Klimagerät, 1 Kies, 2 Solar, 3 Hubschrauberlandeplatz |
| `prop_hydrant` 16×32, `prop_bench` 64×32, `prop_busstop` 64×64, `prop_billboard` / `_b` 64×64, `prop_trashbags` 32×32, `prop_streetsign` 16×64, `prop_manhole` 32×16, `prop_lamp_glow` 64×32 | | 1 | Anker unten Mitte (`w/2, h-1`). `prop_lamp_glow`: nur warme Töne, additiv als Lichtkegel unter Laternen gedacht. |
| `prop_traffic_light` 32×64 | | 2 | 0 Grün, 1 Rot |
| `prop_jobboard` 32×64, `prop_city_terminal` 32×64, `prop_street_cam` 32×64 | | 2 | 0 Ruhe, 1 aktiv / blinkend |
| `prop_door_city` 32×64 | | 2 | 0 verschlossen (rotes Licht), 1 offen (grünes Licht) |
| `prop_entrance_marker` 32×16 | | 2 | Bodenmarke vor betretbaren Gebäuden, nur Blautöne, Puls |
| `prop_shard` 16×32 | | 4 | schwebender Datensplitter, Drehung |
| `npc_rook`, `_glitch`, `_unit7`, `_han`, `_moth` | 64 × 64 T4 | `_s`: 4 | Idle, Füße Zeile 58, Mitte Spalte 32 (Rig von Gegnern/Spieler) |
| `civ_a..f` | 64 × 64 T4 | `walk_<s,se,e,ne,n>` 6, `idle_s` 4 | a Büro, b Punk, c Lieferfahrerin, d Rentner mit Stock, e Jogger, f Arbeiter mit Helm; Füße Zeile 58 |
| `car_a..c_<s,se,e,ne,n>` | 96 × 64 T4 | 1 | a Taxi (Dachschild mit Schrift), b Lieferwagen (Seitenlogo, Dachreling), c Limousine (Heckflügel); Scheiben mit Spiegelstreifen, Türfugen, Radkästen und Felgen; s/n-Ansicht breiter (≥ 36 px); Räder auf Zeile 58, Anker (48, 58); Scheinwerfer vorn, Rücklichter hinten, Seitenmarker |
| `portrait_vex`, `_rook`, `_glitch`, `_unit7`, `_han`, `_mara`, `_brick`, `_moth` | 64 × 64 T4 | 1 | Büste, rechter Neon-Randschein (rechte Kante und oben rechts); Gesicht als Pixel-Stempel über dem 3D-Kopf (Lid, Iris mit Glanzpunkt, Brauen, Nasenschatten, Mund), Gesichtsfeld mindestens 10 Farben; Rook mit Chrom-Kiefer (grau mit Glanzlinie), Moth mit Gesicht im Kapuzenschatten (leuchtende Augen, Halbmaske), Brick mit Mütze, oranger Umschlag und „B“-Abzeichen; Vex/Mara/Brick passen zu `npc_fixer`/`npc_cyberdoc`/`npc_merchant` |
| `ui_dialogue_frame` | 32 × 32 T4 | 1 | 9-Slice-Quelle, Ecken **10 px** (`spec.CITY_UI_SLICE`) mit Platinen-Leiterbahnen, Kanten entlang ihrer Länge gleich (dehnbar), Mitte mit dezenter Textur, kachelbar (Periode `city_ui.PERIOD` = 4 teilt die 12-px-Mitte: Mitte kacheln, nicht dehnen); Ziel 440 × 80 (Referenz `city_ui.nine_slice`) |
| `ui_job_card` | 192 × 96 T4 | 1 | Felder in `city_ui.JOB_CARD_LAYOUT` (Titel, Art-Icon, Gefahr, Text, Belohnung, Knopf) |
| `hud_clock_sun`, `hud_clock_moon` | 16 × 16 T8 | 1 | Tag / Nacht neben der Uhr |
| `hud_job_arrow` | 16 × 16 T8 | 8 | Bild k zeigt k × 45° im Uhrzeigersinn ab Bildschirm-Ost: 0 O, 1 SO, 2 S, 3 SW, 4 W, 5 NW, 6 N, 7 NO |
| `icon_talk`, `icon_enter`, `icon_jobs`, `icon_hack` | 16 × 16 T4 | 1 | Aufforderungs-Icons über Dingen in Reichweite |

Speicher (`make assets`): vorher 512 Sprites, 1795 Frames, 80 Seiten, 3894 KB; nachher 629 Sprites, 2111 Frames, 129 Seiten, 4353 KB (+459 KB, Stadt 49 Seiten). Die Stadtseiten liegen hinter allen Lauf-Seiten (Seiten 0–79 unverändert, `build.py` sortiert Stadt-Namen ans Ende). VRAM unverändert: 41 Seiten, 1168 KB, die Stadt liest aus dem RAM. **Mit `GFX_PAGES_MAX` 96 lädt die Engine nur die ersten 16 Stadtseiten** (Boden, UI, NPCs, ein Porträt, Requisiten); Fassaden, Dächer, Passanten, Autos und 7 Porträts fallen weg – siehe CITY_SPEC C80.
