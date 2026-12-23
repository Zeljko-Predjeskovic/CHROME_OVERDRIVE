# CHROME//OVERDRIVE – Progressions-Spezifikation

**Version 1.0** · 2026-12-22 · Status: **freigegeben** (R1–R20, R41–R55; R3 ersetzt durch R66 aus RUN_SPEC)

Gehört zu GDD v0.3 (Abschnitte 1, 4, 5.3, 5.8) und COMBAT_SPEC 1.11. Beschreibt die Progression
**innerhalb eines Runs** für Prototyp 2 (ROADMAP Phase 2, Punkte 3–5): Erfahrung und Levelaufstieg,
Loot und Credits, Händler, Cyberware. Die permanente Progression (Freischaltungen nach dem Tod, Hub)
ist nicht Teil dieses Dokuments.

Alle Zahlen sind **Startwerte** und Vorschläge (R1–R20, Abschnitt 10). Freigegebene Regeln aus
COMBAT_SPEC und GDD werden nicht geändert; PlayerMods (Abschnitt 7) verändern nur Werte, die die
Spezifikation als Startwerte nennt, und nur über den Weg, den der Integrator baut.

Markierungen wie im GDD: **[B]** bestätigt, **[V]** Vorschlag.

## Versionsverlauf

| Version | Datum | Änderung |
|---|---|---|
| 0.1 | 2026-12-22 | Erste Fassung (Build 13): Regeln und Modul `src/progress/`, Vorschläge R1–R20 |
| 1.0 | 2026-12-22 | R1–R20 und R41–R55 freigegeben, ohne Änderung (R3 gilt in der Fassung von R66) |

---

## 1. Grundsätze

1. **Spielweise statt Prozente.** Ein Upgrade oder Implantat soll, wo es geht, etwas Neues erlauben
   (Parade heilt, Dash hinterlässt eine Spur, Kugeln fliegen zurück), nicht nur eine Zahl erhöhen.
2. **Können vor Werten** (GDD 5.1): Bonus-Erfahrung gibt es für Finisher und perfekte Paraden.
3. **CHROME [B]:** Implantat-Builds mit begrenzter Kapazität. Man kann nicht alles gleichzeitig tragen.
4. **Deterministisch:** Alles hängt nur vom Run-Seed und den Entscheidungen des Spielers ab. Drei
   getrennte Zufallsströme (Angebote, Loot, Händler): ein zusätzlicher Drop verschiebt keine
   Upgrade-Angebote.
5. **Reines C** (`src/progress/`), ohne PSP-Aufrufe, ohne `malloc`, auf dem Mac getestet
   (`tests/test_progress.c`). Das Spiel ruft das Modul auf; das Modul kennt `game.c` nicht.

## 2. Erfahrung und Levelaufstieg

### 2.1 Erfahrung pro Kill (R1, R2)

| Gegner | XP |
|---|---|
| Street Punk | 10 |
| Gunslinger | 14 |
| Wachdrohne | 12 |
| Razor (Elite) | 60 |
| Bonus: Kill durch Finisher | +5 |
| Bonus: perfekte Parade | +2 |

### 2.2 Levelkurve (R3, R4)

Von Stufe L zur nächsten braucht man `40 + 20 × (L − 1)` XP. Start auf Stufe 1, Höchststufe 20.

**Ab Build 17 (Vorschlag R66 in RUN_SPEC 12, ersetzt R3):** `70 + 40 × (L − 1)` XP; Stufe 10 bei 2070 XP.
Die längeren Runs (etwa 100 Gegner) bringen damit 8–10 Aufstiege. Die Tabelle unten gilt für R3.

| Stufe | 2 | 3 | 4 | 5 | 6 | 8 | 10 | 15 | 20 |
|---|---|---|---|---|---|---|---|---|---|
| XP gesamt | 40 | 100 | 180 | 280 | 400 | 700 | 1080 | 2380 | 4180 |

Schätzung: Ein Run von 15–20 Minuten mit etwa 80–100 Gegnern bringt rund 1000–1300 XP, also
Stufe 9–11 und 8–10 Upgrades. Das reicht für einen erkennbaren Build, aber nicht für den ganzen Pool.

Mehrere Aufstiege auf einmal werden **gesammelt** (`pending`). Das Angebot erscheint nicht mitten
im Kampf, sondern wenn keine Gegner mehr leben (Wellenende) oder beim nächsten ruhigen Moment; für
jeden gesammelten Aufstieg ein Angebot nacheinander.

## 3. Upgrades

### 3.1 Angebot (R6, R7)

- Jeder Aufstieg bietet **3 verschiedene** Upgrades an; der Spieler nimmt eines.
- Gezogen wird **ohne Zurücklegen** nach Gewicht: gewöhnlich 6, selten 3, episch 1 (pro Upgrade).
  Bei 6 gewöhnlichen, 3 seltenen und 3 epischen Upgrades ist die erste Karte zu 75 % gewöhnlich,
  zu 19 % selten und zu 6 % episch.
- Ein Upgrade mit voller Stufenzahl wird nicht mehr angeboten. Sind weniger als 3 übrig, gibt es
  weniger Karten. Ist der Pool leer, wird der Aufstieg zu **50 Credits**.
- Ein offenes Angebot bleibt gleich, bis gewählt ist (kein Neuwürfeln durch erneutes Öffnen).

### 3.2 Pool (R5): 12 Upgrades

| Upgrade | Seltenheit | Stufen | Wirkung pro Stufe | Spielweise |
|---|---|---|---|---|
| Blutspiegel | selten | 2 | perfekte Parade heilt 5 HP | Parieren statt Ausweichen wird zur Heilung |
| Funkenspur | selten | 2 | Dash hinterlässt eine Schockspur, 8 Schaden | Dash durch Gegnergruppen |
| Datenernte | gewöhnlich | 2 | Finisher +2 RAM (zusätzlich zu den +2 aus 5.5) | Hacker-Build: Finisher füttern Hacks |
| Trommelmagazin | gewöhnlich | 3 | Pistole +4 Schuss | längeres Waffenweben |
| Kühlkreislauf | gewöhnlich | 2 | Overdrive-Verbrauch −20 % | längeres Overdrive |
| Bullet Reflection [B] | episch | 1 | parierte Kugeln fliegen zum Schützen zurück | Gunslinger durch Parieren besiegen (F2) |
| Blutrausch | selten | 2 | Kill im Overdrive +10 Energie (zusätzlich zu +10) | Overdrive durch Kills verlängern (8.3) |
| Bodenbrecher | episch | 1 | voll geladener schwerer Angriff sendet eine Schockwelle | Schwer-Build gegen Gruppen |
| Monoschliff | gewöhnlich | 3 | +15 % Schaden | – |
| Brecher | gewöhnlich | 3 | +20 % Haltungsschaden | schneller zum Finisher |
| Zweiter Puls | episch | 1 | +1 Dash-Ladung (3 statt 2) | Ausweich-Build |
| Chromhaut | gewöhnlich | 3 | +20 max. HP | – |

Die Wirkungen „Schockspur", „Schockwelle" und „Kugeln zurück" brauchen neue Regeln im Kampf-Kern;
das Modul liefert nur das Flag und die Zahl (Abschnitt 7). Frame-Daten dazu legt der Einbau fest.

## 4. Loot und Credits

### 4.1 Drops pro Gegner (R8, R9)

Jeder Kill wirft **immer Credits**, manchmal Aufsammelbares, selten einen Gegenstand.

| Gegner | Credits | RAM-Pickup | HP-Pickup | Waffe | Implantat |
|---|---|---|---|---|---|
| Street Punk | 8–14 | 15 % | 20 % | 2 % | 1 % |
| Gunslinger | 10–18 | 20 % | 15 % | 4 % | 1 % |
| Wachdrohne | 12–20 | 35 % | 5 % | – | 3 % |
| Razor | 60–90 | 100 % | 100 % | 25 % | 20 % |

- RAM-Pickup: +3 RAM. HP-Pickup: +15 HP. Beides wendet das Spiel an (das Modul kennt keine HP).
- Pro Kill höchstens **ein** Gegenstand (Waffe oder Implantat, ein gemeinsamer Wurf).

### 4.2 Nur neue Gegenstände (R10)

- Es fallen nur Waffen und Implantate, die der Spieler noch nicht hat. Ist keine mehr übrig, wird der
  Fund zu Credits: Waffe 25, Implantat 50. Dasselbe gilt, wenn ein schon besessenes Stück aufgehoben wird.
- Waffen im Loot: die 2. Nahkampf- und die 2. Fernkampfwaffe (ROADMAP Phase 2, Punkt 1). Das Modul
  kennt nur Nummern (`PW_MELEE2`, `PW_RANGED2`); die Waffendaten baut der Waffenwechsel.

## 5. Händler

### 5.1 Sortiment (R11)

Vier Plätze, aus dem Run-Seed erzeugt:

| Platz | Inhalt | Grundpreis |
|---|---|---|
| 1 | Medkit: +40 HP | 30 |
| 2 | RAM-Chip: +5 RAM | 25 |
| 3 | ein Implantat, das der Spieler noch nicht hat (sonst leer) | Preis des Implantats (Abschnitt 6.3) |
| 4 | 50 %: eine neue Waffe (160); sonst oder wenn keine übrig: Upgrade-Chip (120) | |

Der **Upgrade-Chip** gibt ein zusätzliches Upgrade-Angebot wie ein Levelaufstieg. So bleiben Credits
auch mit vollem Implantat-Satz nützlich.

### 5.2 Preise und Kaufen (R12)

- Preise steigen pro Bereich des Runs um 15 % (Bereich 0 = Start): Medkit in Bereich 2 kostet 39.
- Ohne genug Credits kein Kauf. Jeder Platz ist einmal pro Besuch kaufbar.

### 5.3 Neu würfeln (R13)

- Kostet 20 Credits, jedes weitere Mal im selben Besuch 15 mehr (20, 35, 50 …).
- Würfelt nur die Plätze 3 und 4 neu; Medkit und RAM-Chip bleiben (verkauft bleibt verkauft).
- Ein neuer Besuch beginnt wieder bei 20.

## 6. Cyberware

### 6.1 Slots (R14)

Drei Slots, je ein Implantat:

| Slot | Gedanke |
|---|---|
| Optik | was der Spieler sieht und anvisiert (Schwachstellen, Hack-Daten) |
| Körper | Arme, Haut, Skelett |
| Nervensystem | Reflexe und Overdrive-Kern |

### 6.2 Kapazität (R15)

Kapazität **12**. Jedes Implantat kostet 3–6 Punkte; die Summe der eingebauten darf 12 nicht
überschreiten. Die drei teuersten zusammen (3 + 5 + 6 = 14) passen nicht: man muss wählen.

### 6.3 Die 6 Implantate (R16)

Eigene Namen nach GDD 2.2 R7 und 5.8; „Phantom" ist ein bestätigter Modellname des Overdrive-Kerns [B].

| Implantat | Slot | Kosten | Preis | Wirkung |
|---|---|---|---|---|
| Schwachstellen-Optik | Optik | 3 | 140 | Schwachstellen sichtbar, Treffer darauf immer kritisch (GDD 5.3); +10 % Krit-Chance |
| Daten-Optik | Optik | 3 | 120 | +4 max. RAM, RAM lädt 50 % schneller (1 pro 80 statt 120 Frames) |
| Scythe-Arme | Körper | 5 | 200 | Armklingen als Cyberware-Fähigkeit (Steuerkreuz ←, GDD 5.7); +15 % Haltungsschaden |
| Subdermal-Panzerung | Körper | 4 | 160 | Panzerung +20, +10 max. HP, Laufen −5 % |
| Overdrive-Kern Phantom | Nervensystem | 6 | 220 | Welt im eigenen Overdrive mit 0,15 statt 0,25; Verbrauch +25 % |
| Reflex-Tuner | Nervensystem | 4 | 160 | beide Parier-Fenster 1 Frame länger: perfekt 1–5, Parieren 6–11, Blocken ab 12 |

Phantom ändert nur das eigene Overdrive. Die Asymmetrie F1 (Spieler 0,5 im gegnerischen Overdrive)
und Gegner-Overdrive bleiben unverändert.

### 6.4 Ein- und Ausbau (R17)

- Einbauen kann man nur Implantate, die man besitzt (Loot oder Händler).
- Ist der Slot belegt, muss das alte erst ausgebaut werden (kein stilles Tauschen).
- Einbau scheitert, wenn die Kapazität überschritten würde.
- Ausbauen ist immer möglich und kostenlos; das Implantat bleibt im Besitz.
- Wo: in Phase 2 beim Händler und zwischen zwei Bereichen; ab Phase 3 in der Chromeklinik.

## 7. PlayerMods: was das Spiel übernimmt

`progress_mods()` fasst Upgrades und eingebaute Implantate in **eine** Struktur zusammen
(`src/progress/progress.h`). Der Integrator überträgt sie auf den Actor des Spielers.

### 7.1 Zahlen (R18)

- Faktoren als Festkomma, **256 = ×1,0** (wie `FX_ONE` im Kampf-Kern).
- Prozente aus mehreren Quellen werden **addiert**, nicht multipliziert: 3 × Monoschliff = +45 %
  = ×1,45 (nicht ×1,52). Das bleibt vorhersehbar und lässt sich leicht deckeln.
- Boni sind ganze Zahlen, die zum Startwert der Spezifikation addiert werden.

| Feld | Bedeutung | Neutral |
|---|---|---|
| `damage_mul` | Schaden (Nah- und Fernkampf) | 256 |
| `poise_dmg_mul` | Haltungsschaden | 256 |
| `move_mul` | Laufgeschwindigkeit | 256 |
| `od_gain_mul` | alle Overdrive-Gewinne (vorerst von nichts verändert) | 256 |
| `od_drain_mul` | Overdrive-Verbrauch | 256 |
| `od_world_factor` | Weltfaktor im eigenen Overdrive | 64 (= 0,25) |
| `ram_regen_mul` | RAM-Nachladen (höher = schneller) | 256 |
| `max_hp_bonus`, `ram_max_bonus`, `armor_bonus`, `crit_pct_bonus` | Zuschläge | 0 |
| `pistol_mag_bonus`, `dash_charge_bonus`, `parry_window_bonus` | Zuschläge | 0 |
| `parry_heal`, `finisher_ram_bonus`, `od_kill_bonus`, `dash_trail_dmg` | Werte der Upgrades | 0 |
| `flags` | `PMF_PARRY_HEAL`, `PMF_SHOCK_TRAIL`, `PMF_BULLET_REFLECT`, `PMF_HEAVY_WAVE`, `PMF_WEAKSPOTS`, `PMF_ARM_BLADE` | 0 |

### 7.2 Obergrenzen (R19)

| Wert | Grenze |
|---|---|
| Schaden, Haltungsschaden | höchstens ×2,0 |
| Laufen | ×0,8 bis ×1,3 |
| Overdrive-Verbrauch | mindestens ×0,4 |
| Krit-Chance-Bonus | höchstens +50 % |
| Max-HP-Bonus | höchstens +100 |
| Parier-Fenster | höchstens +2 Frames |

Mit dem heutigen Pool werden die Grenzen nicht erreicht; sie schützen vor späteren Quellen
(Meta-Progression, mehr Upgrades).

## 8. Speichern (R20)

`progress_serialize` / `progress_deserialize` schreiben den ganzen Run-Zustand in **64 Bytes**
(Little Endian, erstes Byte = Version 1): Stufe, XP, Credits, offene Aufstiege, Upgrade-Stufen,
offenes Angebot, Implantate (Besitz und Slots), Waffen, die drei Zufallsströme, Händler.
Nach dem Laden geht der Run genau so weiter wie ohne Speichern.

Beim Laden wird geprüft und **abgelehnt, ohne etwas zu ändern**: falsche Version, zu kurz, Stufe
außerhalb 1–20, XP passt nicht zur Stufe, Upgrade über der Höchststufe, doppelte oder ungültige
Karte im Angebot, Implantat im falschen Slot oder nicht im Besitz, Kapazität überschritten,
ungültige Händlerplätze.

## 9. Modul und Aufrufe

| Datei | Inhalt |
|---|---|
| `src/progress/progress.h` | Typen, Konstanten, alle Funktionen |
| `src/progress/progress.c` | Zufall, XP, Angebote, PlayerMods, Speichern |
| `src/progress/loot.c` | Drops, Aufsammeln, Händler |
| `src/progress/cyberware.c` | Implantate, Ein- und Ausbau, Kapazität |

Ablauf im Spiel (für den Einbau):

1. Run-Start: `progress_init(&p, seed)`.
2. Kill: `progress_on_kill(&p, kind, finisher)`, dann `d = progress_roll_drop(&p, kind)`;
   beim Aufheben `progress_collect(&p, &d)` und `d.ram` / `d.hp` auf den Actor.
3. Perfekte Parade: `progress_add_xp(&p, PROG_XP_PERFECT_PARRY)`.
4. Wellenende: solange `p.pending > 0`: `progress_roll_offer`, Karten zeigen, `progress_pick`.
5. Händler: `progress_shop_open(&p, bereich)`, `progress_shop_buy`, `progress_shop_reroll`,
   `progress_shop_close`. Medkit und RAM-Chip wendet das Spiel an.
6. Nach jeder Änderung: `progress_mods(&p, &mods)` und auf den Actor übertragen.

## 10. Festlegungen aus Build 13 (Progression), freigegeben 2026-12-22

| ID | Frage | Entscheidung |
|---|---|---|
| R1 | Wie viel Erfahrung gibt ein Kill? | Street Punk 10, Gunslinger 14, Wachdrohne 12, Razor 60 |
| R2 | Gibt es Erfahrung für gutes Spielen? | Ja: Kill durch Finisher +5, perfekte Parade +2 (Können vor Werten, GDD 5.1) |
| R3 | Wie steigt die Levelkurve? | Von Stufe L zur nächsten `40 + 20 × (L − 1)` XP; Stufe 10 bei 1080 XP, etwa am Ende eines 15–20-Minuten-Runs |
| R4 | Höchststufe, mehrere Aufstiege, Zeitpunkt? | Höchststufe 20. Aufstiege werden gesammelt; das Angebot erscheint erst am Wellenende bzw. in einer ruhigen Phase, nie mitten im Kampf |
| R5 | Welche Upgrades gibt es? | 12 Upgrades nach Tabelle 3.2; 7 davon ändern die Spielweise (Parade heilt, Schockspur, Bullet Reflection, Schockwelle, Datenernte, Blutrausch, dritte Dash-Ladung) |
| R6 | Wie wirkt die Seltenheit? | Gewicht pro Upgrade: gewöhnlich 6, selten 3, episch 1 |
| R7 | Wie werden die 3 Karten gezogen? | Ohne Zurücklegen nach Gewicht, ausgereizte Upgrades nie; weniger als 3 übrig: weniger Karten; Pool leer: 50 Credits; ein offenes Angebot bleibt bis zur Wahl gleich |
| R8 | Wie viele Credits wirft ein Gegner? | Immer: Punk 8–14, Gunslinger 10–18, Drohne 12–20, Razor 60–90 |
| R9 | Was fällt sonst? | RAM-Pickup (+3) und HP-Pickup (+15) mit Chancen nach Tabelle 4.1; selten eine Waffe oder ein Implantat, höchstens ein Gegenstand pro Kill; Drohnen werfen keine Waffen |
| R10 | Was passiert mit doppelten Funden? | Es fallen nur neue Gegenstände; ist keiner übrig oder wird ein doppelter aufgehoben: Waffe 25, Implantat 50 Credits |
| R11 | Was verkauft der Händler? | 4 Plätze: Medkit (+40 HP), RAM-Chip (+5 RAM), ein neues Implantat, und zu 50 % eine neue Waffe, sonst ein Upgrade-Chip (ein zusätzliches Upgrade-Angebot) |
| R12 | Was kostet es? | Medkit 30, RAM-Chip 25, Implantat 120–220, Waffe 160, Upgrade-Chip 120; +15 % pro Bereich des Runs; jeder Platz einmal pro Besuch |
| R13 | Wie funktioniert Neu würfeln? | 20 Credits, dann jedes Mal 15 mehr; würfelt nur Implantat- und Sonderplatz neu; neuer Besuch beginnt wieder bei 20 |
| R14 | Welche 3 Cyberware-Slots? | Optik, Körper, Nervensystem, je ein Implantat, je 2 Implantate pro Slot im Prototyp |
| R15 | Wie groß ist die Kapazität? | 12 Punkte; Implantate kosten 3–6; die drei teuersten zusammen (14) passen nicht |
| R16 | Welche 6 Implantate? | Schwachstellen-Optik, Daten-Optik, Scythe-Arme, Subdermal-Panzerung, Overdrive-Kern Phantom, Reflex-Tuner, Werte nach Tabelle 6.3 |
| R17 | Wie baut man ein und aus? | Nur besessene; belegter Slot muss erst geleert werden; Kapazität darf nicht überschritten werden; Ausbau immer und kostenlos, Implantat bleibt; in Phase 2 beim Händler und zwischen Bereichen, ab Phase 3 in der Chromeklinik |
| R18 | Wie werden Upgrades und Implantate zusammengerechnet? | In eine Struktur PlayerMods; Faktoren als Festkomma 256 = ×1,0; Prozente aus mehreren Quellen werden addiert, nicht multipliziert |
| R19 | Gibt es Obergrenzen? | Ja, nach Tabelle 7.2 (Schaden ×2, Laufen ×0,8–1,3, Verbrauch ≥ ×0,4, Krit +50 %, HP +100, Parier-Fenster +2) |
| R20 | Wie wird der Run-Zustand gespeichert? | 64 Bytes mit Versionsbyte 1, Little Endian, inklusive der Zufallsströme; ungültige Daten werden abgelehnt, ohne den Zustand zu ändern |

## 11. Festlegungen aus Build 15 (Einbau ins Spiel), freigegeben 2026-12-22

Build 15 (`B15-integrate`) baut das Modul in den Run-Modus ein: `src/game/progress_flow.c`
(Logik, auf dem PC getestet), `src/game/ui_progress.c` (Graybox-Bildschirme). Erfahrung zählt nur,
wenn der Spieler tötet (auch durch seinen eigenen Statuseffekt) oder selbst perfekt pariert.
Nach jeder Wahl, jedem Kauf, jedem Fund und jedem Ein- oder Ausbau werden `progress_mods()` und
`progress_apply_mods()` auf den Spieler übertragen.

Hinweis zum Code: Die Waffen-Nummern des Moduls heißen jetzt `PW_KATANA`, `PW_PISTOL`,
`PW_MELEE2`, `PW_RANGED2` (vorher `WPN_…`), weil `combat/weapons.h` dieselben Namen benutzt.

| ID | Frage | Entscheidung |
|---|---|---|
| R41 | Wo lebt der Fortschritt eines Runs? | Im Spielzustand; jeder Run beginnt mit einem frischen Fortschritt aus dem Seed des Runs. Tod oder neuer Run setzen Stufe, XP, Credits, Upgrades, Implantate und Waffen zurück. Nur im Run-Modus; der Wellen-Modus bleibt ohne Fortschritt |
| R42 | Wann genau erscheint das Level-up-Angebot? | Wenn der Raum geräumt ist (Türen offen), kein Gegner lebt, der Spieler lebt und das seit 30 Frames so ist. Nie in der Pause zwischen zwei Wellen. Das Spiel steht, solange die Karten offen sind; schließen geht nur durch eine Wahl. Mehrere Aufstiege kommen direkt nacheinander |
| R43 | Wie sehen die Karten aus und wie wählt man? | 3 Karten nebeneinander: Seltenheit (Farbe und Wort), Name, Wirkung in einer Zeile, Stufe x/max. ←/→ wählt (rundum), ✕ nimmt |
| R44 | Wie kommen die Credits an? | Sofort beim Kill gutgeschrieben; über dem Körper schwebt 45 Frames lang „+12 CR“ |
| R45 | Wie verhalten sich Pickups am Boden? | RAM und HP liegen im Abstand von 12 E um den Körper, immer im Raum. Ab 24 E fliegen sie mit 2,5 E pro Frame zum Spieler, bei 8 E sind sie aufgenommen. RAM/HP verschwinden nach 600 Frames (10 s, die letzten 2 s blinken); Waffen und Implantate verschwinden nie. Höchstens 16 gleichzeitig |
| R46 | Was passiert mit liegengebliebenen Funden beim Raumwechsel? | Waffen und Implantate werden automatisch mitgenommen, RAM und HP sind weg |
| R47 | Nimmt man HP/RAM auf, wenn sie voll sind? | Nein: sie bleiben liegen (und laufen ab), bis man sie braucht |
| R48 | Wohin kommt eine gefundene oder gekaufte Waffe? | Sofort in die Hand: Mono-Hammer in den 2. Nahkampf-Platz (↓ wechselt), Schrotflinte ersetzt die Pistole. Die Pistole bleibt im Besitz; zurückwechseln erst ab Phase 3 beim Waffenhändler |
| R49 | Wie öffnet man den Händler? | Die Ware wird beim Betreten des Shop-Raums gewürfelt und beim Verlassen geschlossen. ✕ in höchstens 40 E Abstand zum Händler öffnet den Shop (statt Dash), beliebig oft, solange man im Raum ist. In Phase 2 ist ein Run ein Bereich: Preisaufschlag 0 % |
| R50 | Wie bedient man den Shop? | L/R wechselt zwischen SHOP und CYBERWARE, ↑/↓ wählt den Platz (rundum), ✕ kauft, □ würfelt neu, ○ verlässt. Kurze Meldungen: GEKAUFT, ZU WENIG CREDITS, AUSVERKAUFT |
| R51 | Wie baut man Cyberware ein? | Im Tab CYBERWARE stehen alle 6 Implantate (besessen hell, eingebaut cyan). ✕ baut ein oder, wenn schon eingebaut, aus. Belegter Slot: Meldung „erst ausbauen“ (kein stilles Tauschen, R17). Kapazität als Zahl und Balken. In Phase 2 nur beim Händler |
| R52 | Was tun Medkit, RAM-Chip und Upgrade-Chip? | Medkit +40 HP, RAM-Chip +5 RAM, beides sofort und höchstens bis zum Maximum. Upgrade-Chip: ein zusätzliches Angebot, sobald der Shop-Bildschirm zu ist |
| R53 | Wer setzt RAM-Maximum, Magazin und Regel-Flags? | Nur `progress_apply_mods()`: seit B16 verschiebt der Kampf-Kern damit RAM-Maximum (10 + Bonus, Daten-Optik +4), Magazin und Dash-Ladungen; beim Ausbau wird gekappt. Das Spiel rechnet nichts dazu. Regel-Flags, die der Fortschritt nicht gesetzt hat (Debug-Menü UPGRADE RULES), bleiben beim Übertragen erhalten |
| R54 | Wo stehen Stufe und Credits im HUD? | Kleine Leiste unten rechts: Stufe, XP-Balken bis zur nächsten Stufe, „LV UP“ blinkt bei offenem Aufstieg, Credits, CW eingebaut/besessen (pink, wenn ein besessenes Implantat nicht eingebaut ist). Das Panel oben links bleibt unverändert |
| R55 | Wie prüfen wir das Phase-2-Gate ohne PSP? | Test `tests/test_run_gate.c`: der Bot spielt 16 ganze Runs (Seeds fest), nimmt immer die erste Karte, kauft, was er sich leisten kann, baut ein, was passt, und geht weiter. Stillstand = 20 s ohne jede Änderung oder 25 Minuten ohne Ende. Geprüft: kein Stillstand, jeder Run endet am Ausgang oder mit dem Tod, XP und Aufstiege, Shop besucht, Credits, Pickups. Er meldet die mittlere Run-Länge (heute etwa 0,7 Minuten für den starken Bot: die Räume sind für 15–20 Minuten noch zu klein und zu leer) |

## 12. Festlegungen aus Build 21 (neue Händler), Auftrag Nutzer 2026-12-23, umgesetzt

Drei neue Händler aus der ROADMAP Phase 3. Wo sie liegen: RUN_SPEC 14 (R76–R80).
Code: `src/progress/vendor.c` (Regeln, rein), `src/game/progress_flow.c` (Bildschirm, Tasten,
Wirkung auf den Spieler), `src/game/ui_progress.c` (Zeichnung), `src/game/decor.c` (Figuren),
`src/game/bot_build.c` (Test-Bot). Tests: `tests/test_vendor.c`, `tests/test_vendor_flow.c`.

### 12.1 Chromeklinik (Cyberdoc)

| ID | Frage | Entscheidung |
|---|---|---|
| R81 | Was macht die Klinik mit Implantaten? | Tab IMPLANTS: alle 6 Implantate. ✕ auf ein besessenes Implantat baut es ein. Sitzt im Slot schon ein anderes, wird **getauscht** (ein Druck; Kapazität nach dem Tausch gezählt). ✕ auf ein eingebautes baut es aus. Kostet nichts. Beim normalen Shop bleibt R17 (erst ausbauen). Auftrag Nutzer 2026-12-23, umgesetzt. |
| R82 | Gibt es stärkere Stufen? | Ja: Mk I → Mk II **100 CR**, Mk II → Mk III **180 CR** (Taste □). Nur für besessene Implantate. Pro Stufe t (0–2): Schwachstellen-Optik Krit +10 +5t %; Daten-Optik RAM +4 +2t, RAM-Regeneration ×(1,5 + 0,25t); Scythe-Arme Haltung +15 +10t %; Subdermal Rüstung +20 +10t %, HP +10 +5t; Phantom Welt-Tempo (15 − 3t) %, Verbrauch +25 −10t %; Reflex-Tuner Parier-Fenster +1 (ab Mk II +2), Mk III +5 % Krit. Auftrag Nutzer 2026-12-23, umgesetzt. |
| R83 | Kann man sich heilen? | Tab CARE: „Notfall-Patch“ füllt die HP. Preis 1 CR je fehlendem HP, mindestens 10 CR. Bei vollen HP geht es nicht. Auftrag Nutzer 2026-12-23, umgesetzt. |
| R84 | Gibt es mehr Kapazität? | „Kapazitäts-Ausbau“: **+4** Kapazität (12 → 16), **150 CR**, **einmal pro Run**. Auftrag Nutzer 2026-12-23, umgesetzt. |

### 12.2 Waffenhändler

| ID | Frage | Entscheidung |
|---|---|---|
| R85 | Was verkauft der Waffenhändler? | Tab WEAPONS: Katana, Pistole, Mono-Hammer, Schrotflinte. Immer alle vier, kein Zufall. Auftrag Nutzer 2026-12-23, umgesetzt. |
| R86 | Was kostet eine Waffe? | **130 CR** (der Shop nimmt 160). Gekauft = gleich in der Hand. Eine besessene Waffe nimmt ✕ kostenlos in die Hand (Nahkampf in ihren Slot, Fernkampf ersetzt die Schusswaffe). Auftrag Nutzer 2026-12-23, umgesetzt. |
| R87 | Welche Waffen-Mods gibt es? | Tab MODS, je einmal pro Run: Keramik-Schliff +10 % Schaden, **110 CR**; Wuchtkern +20 % Haltungsschaden, **100 CR**; Trommelmagazin XL +4 Schuss, **90 CR**; Schnelllader: Nachladen dauert 40 % kürzer, **100 CR**; Hohlspitz +10 % Krit, **120 CR**. Auftrag Nutzer 2026-12-23, umgesetzt. |
| R88 | Für welche Waffe gilt ein Mod? | Für **alle** Waffen des Spielers und den ganzen Run, wie ein Upgrade. Sie laufen über `PlayerMods` (R18). Der Schnelllader ist die einzige Ausnahme: der Kampf-Kern kennt keine Nachlade-Zeit als Wert, darum verkürzt `progress_flow.c` das Nachladen selbst. Ein Schrot-Mod (mehr Kugeln) bräuchte eine Änderung im Kampf-Kern und fehlt darum. Auftrag Nutzer 2026-12-23, umgesetzt. |

### 12.3 Black Market (Fixer)

| ID | Frage | Entscheidung |
|---|---|---|
| R89 | Was sind verfluchte Teile? | Stark, aber mit Nachteil für den ganzen Run (Tab DEALS): Berserker-Chip +30 % Schaden, −20 max. HP, **120 CR**; Adrenalin-Pumpe +15 % Tempo und +1 Dash, aber Overdrive verbraucht 30 % mehr, **110 CR**; Blutcode (R91), **90 CR**. Die max. HP fallen höchstens um 50. Auftrag Nutzer 2026-12-23, umgesetzt. |
| R90 | Was ist die Blackbox? | **70 CR**, einmal pro Besuch. Zufall: 25 % ein neues Implantat, 20 % ein Upgrade-Chip (ein Angebot mehr), 10 % Hammer oder Schrotflinte, 25 % 30–150 CR, 20 % nichts. Was man schon hat, zahlt 100 CR (Implantat) oder 80 CR (Waffe). Eine Waffe aus der Box kommt in ihren Slot; ein Hammer wird **nicht** in die Hand genommen (mit ↓ wechseln). Auftrag Nutzer 2026-12-23, umgesetzt. |
| R91 | Wie geht Hacken mit HP? | Mit Blutcode: fehlt einem Hack RAM, zahlt der Spieler **4 HP je fehlendem RAM**, und der Hack läuft trotzdem. Er bleibt bei mindestens 1 HP; reicht das nicht, schlägt der Hack fehl wie vorher. Auftrag Nutzer 2026-12-23, umgesetzt. |
| R92 | Kann man Upgrades verkaufen? | Tab SELL: ein Stapel eines Upgrades zurück für Credits: gewöhnlich **40**, selten **60**, episch **90 CR**. Die Wirkung fällt sofort weg. Auftrag Nutzer 2026-12-23, umgesetzt. |

### 12.4 Bildschirm, Figuren, Bot, Speichern

| ID | Frage | Entscheidung |
|---|---|---|
| R93 | Wie bedient man einen Händler? | Wie den Shop: ✕ beim Händler öffnet, L/R wechselt die zwei Tabs, ↑/↓ wählt, ✕ kauft, □ hebt in der Klinik die Stufe, ○ schließt. Im `shop_frame` (A32): Liste links mit Name, Art, Preis; besessen cyan, zu teuer grau; rechts Icon und Text; mehr als 8 Zeilen scrollen. Töne: `SFX_MENU_MOVE`, `SFX_MENU_OK`, `SFX_BUY`. Im Raum steht „X: CLINIC / WEAPONS / BLACK MARKET“. Auftrag Nutzer 2026-12-23, umgesetzt. |
| R94 | Wie sehen die Händler-Räume aus? | Wie der Shop: in der Mitte die Requisite, rechts daneben die Figur. Klinik `prop_cyberdoc_chair` + `npc_cyberdoc` (Wand `tex_wall_facility_a`), Waffen `prop_weapon_rack` (neu, 64 × 64, `tools/art/prop_vendor.py`) + `npc_merchant`, Black Market `prop_blackmarket_crate` + `npc_fixer`. Auf der Minikarte ohne Grafik: „+“, „W“, „?“. Auftrag Nutzer 2026-12-23, umgesetzt. |
| R95 | Wie nutzt der Test-Bot die Händler? | NAHKAMPF und FERNKAMPF gehen zu einem Händler nur mit **mindestens 130 CR** und nur, wenn sie dort etwas kaufen würden. Klinik: heilen unter 60 % HP, eigene Implantate einbauen, Kapazität wenn ein gewolltes nicht passt, Stufe des besten eingebauten. Waffen: die eigene Waffe (Hammer / Schrot), dann die eigenen Mods (Schliff, Wucht / Trommel, Schnelllader, Hohlspitz). Black Market: die Box nur mit 370 CR oder mehr (sonst kostete das Glücksspiel im Test Siege), nie Flüche, nie Verkauf. ERSTE geht nicht hin. Auftrag Nutzer 2026-12-23, umgesetzt. |

Speichern: Version **2**, 80 Byte. Neu ab Byte 64: Stufen (6), Kapazitäts-Bonus, Mods, Flüche,
Box benutzt; 74–79 bleiben 0. Geprüft wird alles (Stufen nur für besessene Implantate, Bonus 0 oder 4,
nur bekannte Bits, eingebaute Kapazität mit Bonus). Version 1 wird abgelehnt.
