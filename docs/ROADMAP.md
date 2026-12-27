# CHROME//OVERDRIVE – Entwicklungsroadmap

**Version 0.2** · 2026-12-22 · gehört zu GDD v0.2 (PSP, pspdev, C11, allein + Claude)

Jede Phase endet mit einem **Gate**: einer prüfbaren Bedingung. Die nächste Phase beginnt erst, wenn das
Gate erfüllt ist. Zeitangaben sind grobe Schätzungen für eine Person in Teilzeit und werden nach O4
(Team und Zeitrahmen) angepasst.

## Phase 0 – Vorproduktion (2–3 Wochen)

- [x] Blockierende Entscheidungen O1–O4: PSP mit pspdev, 3D-Welt + Pixel-Sprites, PSP-Tasten, allein + Claude.
- [x] Projektgerüst aus ECHO übernommen: Makefile, `make test`, CI, RAM-Log, Arena, Budget (B1).
- [x] Kampf-Kern als reines C mit 25 Unit-Tests (Spec-Szenarien 1–10, 12–14, 16, 17) (B1).
- [ ] Messung auf der PSP-3000: Kampf-Benchmark (16 Figuren) aus B1.
- [ ] Noch offen im Kampf-Kern: Schießen/Waffen weben (11), Quickhacks (15), KI-Tokens (18), Lock-on.
- [x] Combat-Spezifikation (`COMBAT_SPEC.md`) 1.1 freigegeben am 2026-12-22.
- [ ] **Technik-Spike 1: Render-Pipeline auf der PSP.** Ein 3D-Graubox-Modul als statische
      Display-List, isometrische Kamera über die GE, 8 Figuren als Sprite-Billboards, Regen, Neonlicht,
      Bodenspiegelung. Fragen: Sieht es nach den Konzeptbildern aus? Wie viele ms kosten CPU und GE auf
      der PSP-3000? Bleibt das Pixelraster beim Kamerafahren ruhig?
- [ ] **Technik-Spike 2: Zeit pro Figur.** Zwei Figuren, eine mit Faktor 0,2, eine mit 1,0;
      Projektile, Animationen, Timer, Physik richten sich danach. Frage: Funktioniert Overdrive gegen
      Overdrive ohne Sonderfälle?
- **Gate:** Beide Spikes laufen; Combat-Spezifikation v1 ist von dir freigegeben.

## Phase 1a – Prototyp "Kampfgefühl" (3–4 Wochen)

Nur Grauboxen und im Code erzeugte Platzhalter-Sprites, keine finale Grafik. Ziel ist ausschließlich, ob sich der Nahkampf gut anfühlt.

- [x] Bewegung (analog), isometrische Kamera, Dash mit Unverwundbarkeit (B2)
- [x] Katana: leichte 3er-Combo, schwerer Angriff, Abbruchfenster in Dash und Guard (B1)
- [x] Guard: Blocken und Parieren, Haltung und Stagger, Finisher (B1, sichtbar in B2)
- [x] Trefferfeedback: Hitstop, Kamerashake, Treffer-Blitz, Rückstoß (B2); Sound-Platzhalter aus dem Synthesizer nach Spec 12 (B4)
- [x] Street Punk mit KI (Reaktionszeit, 2 Angriffs-Tokens), derselbe Kampf-Kern wie der Spieler (B2)
- [x] HP für beide, Tod und Neustart (automatisch nach 150 Frames), Wellen (B2)
- [x] Lock-on, Treffer-Magnetismus, Overdrive auf L+R (B2)
- [x] Kampfszenarien als Unit-Tests auf dem Mac (B1, B2)
- [x] Debug-Werkzeuge auf der PSP (B3): Select-Menü mit Hitboxen, Aktion und Frame über jeder Figur,
      Zeitlupe 1/2–1/8, Einzelschritt (R), 10 Kampfwerte live änderbar, Reset auf die Spec-Werte
- [x] Messung auf der PSP-3000 (B2): unter 1,5 ms von 16,7 ms pro Frame mit 3–5 Gegnern
- [x] B4 auf der PSP-3000: Ton in Ordnung (Platzhalter, Samples später), 59,9 fps ohne verpasste VBlanks mit Audio-Thread und Debug-Werkzeugen
- [x] Testspiel vorbereitet (B5): Spielstatistik pro Tester im Log, Anleitung und Beobachtungsbogen in `docs/PLAYTEST_1A.md`; P1 freigegeben
- **Gate:** Testspiel auf der PSP mit 3 Personen. 2 von 3 wollen weiterspielen, ohne dass man sie
  fragt. Parieren ist nach 5 Minuten lernbar (P1: erste Parade vor 3:00 und in Minute 5 mindestens 33 % pariert, bei 2 von 3). 60 fps mit 3 Gegnern auf der PSP-3000.
- **Entscheidung 2026-12-22:** Phase 1a ist nach deinem eigenen Testlauf für dich abgeschlossen ("passt
  so"), Phase 1b beginnt. Nachzuholen: das Testspiel mit 3 neuen Personen (P1), sobald möglich.

### Hinweise aus dem Testspiel 1a (Vorschläge, nicht entschieden)

- H1: Gegnerangriffe sollen an der Animation lesbar sein (Ausholbewegung), nicht nur am Aufblitzen.
  Passt zu Phase 3 (Pixel-Sprites mit Animationen); in der Graubox höchstens eine Ausholbewegung.
- H2: Gegner sollen koordinierter angreifen (abwechselnd, Rollen), statt gleichzeitig. Heute
  begrenzen 2 Angriffs-Tokens das; eine Reihenfolge der Angriffe wäre der nächste Schritt.

## Phase 1b – Prototyp "Werkzeugkasten" (4–5 Wochen)

- [x] Pistole, Schießen auch mitten in einer Combo (B6; V8–V11 in COMBAT_SPEC 16 freigegeben)
- [x] Overdrive mit Energie, Nachbilder, gegnerisches Overdrive mit Ankündigung (B10: alle Energieregeln aus 8.2 getestet, Nachbild jeden 4. Frame, Aktivierungs-Glitch; Ankündigung über Razor in B9)
- [x] Ein Quickhack (Waffe blockieren) mit RAM und Upload-Zeit (B11; alle drei Hacks aus COMBAT_SPEC 6 und gegnerisches Hacken aus 7 gebaut; V24–V33 freigegeben)
- [x] Fernkampfgegner Gunslinger (B7; V12–V15 in COMBAT_SPEC 17 freigegeben)
- [x] einfacher Roboter: Wachdrohne (B8; V16–V19 in COMBAT_SPEC 18 freigegeben)
- [x] Elitegegner mit Overdrive: Razor (B9; V20–V23 in COMBAT_SPEC 19 freigegeben); Debug-Menü kann jeden Gegner spawnen
- [x] Einfaches HUD: HP, RAM, Overdrive, Waffe, Munition, Gegner-Lebensbalken (B11; V24–V33 freigegeben)
- **Gate:** Die Beispiel-Combo aus dem Master-Prompt (Hack → Overdrive → Dash → Katana → Wechsel →
  Schuss → Finisher) ist in einem Zug spielbar und fühlt sich wie **ein** System an.

## Phase 2 – Prototyp "Run" (6–8 Wochen)

- [x] Waffenwechsel, 2. Nahkampf- und 2. Fernkampfwaffe (andere Spielweise, nicht nur andere Werte) (B12; V34–V45 freigegeben)
- [x] Gemeinsames Fähigkeitssystem vollständig datengetrieben (Waffe, Fähigkeit, Statuseffekt als Daten) (B12; V34–V45 freigegeben)
- [x] Erfahrungspunkte, Levelaufstieg mit 3 zufälligen Upgrades (8–12 Upgrades im Pool) (B13: Modul und Regeln; im Spiel ab B15; R1–R20 und R41–R55 freigegeben)
- [x] Loot, Credits, ein einfacher Händler (B13: Modul und Regeln; im Spiel ab B15; R1–R20 und R41–R55 freigegeben)
- [x] Cyberware: 3 Slots, Kapazität, 6 Implantate (B13: Modul und Regeln; im Spiel ab B15; R1–R20 und R41–R55 freigegeben)
- [x] 4–6 verbundene Bereiche, zufällig verbunden (B14; R21–R40 freigegeben)
- [x] Tod → Rückkehr zum Start, eine permanente Freischaltung (B14; R21–R40 freigegeben)
- **Gate:** Ein Run von 15–20 Minuten mit zwei deutlich verschiedenen Builds ist spielbar.
  (B15: Ersatz-Test `tests/test_run_gate.c` läuft ohne Stillstand; ein Bot-Run dauert heute erst etwa 0,7 Minuten.)
  (B17: Bot-Test mit zwei Builds, je 32 Runs: Nahkampf 18 gewonnen, Fernkampf 12 gewonnen, kein Stillstand.
  Gewonnene Runs dauern 9,2 bzw. 9,3 Minuten Bot-Zeit, geschätzt 16,9 bzw. 17,2 Minuten für einen Menschen
  (R56), mit 8,8 bzw. 9,2 Aufstiegen und 4–5 Käufen; die Builds enden deutlich verschieden. Vorschläge
  R56–R70 freigegeben. **Offen:** das echte Gate, ein Mensch spielt 15–20 Minuten auf der PSP –
  ein Hardware-Testspiel.)

## Meilenstein Alpha v0.1 (entschieden 2026-12-22, vor Phase 5 eingeschoben)

Öffentlicher Homebrew-Build mitten in Phase 3, damit Spieler früh Rückmeldung geben. Ändert die
Phasen nicht: Gates und Phase 5 (Polish, Veröffentlichung) bleiben.
- [x] Release-Build `make RELEASE=1`: ohne Debug-Menü, Testerwechsel und Zeitzeile; Titelbildschirm
- [x] Lizenzen: Code MIT (`LICENSE`), Grafik, Ton, Name und Logo CC BY-NC 4.0 (`LICENSE-ASSETS`)
- [x] Paket `scripts/make_release.sh`: ZIP mit PSP/GAME/CHROME, README, Lizenzen, Screenshots
- [x] Unterstützt: PSP-2000/3000/Go mit Custom Firmware; PSP-1000 nicht (64-MB-Modus nötig)
- [ ] Release-ZIP auf der eigenen PSP-3000 getestet
- [ ] Veröffentlicht (GitHub-Release, Foren) – durch dich

## Phase 3 – Vertical Slice "Undercity" (3–4 Monate)

- [ ] Ein vollständiges Stadtviertel (8–10 Module) mit eigener Pixel-Art, Licht, Regen
- [ ] Fraktion Chrome Jackals: 4 Gegnertypen + ein Elite-Build-Generator
- [ ] Pixel-Art-Pipeline: PNG-Sprites (Aseprite o. ä.) → Konverter auf dem Mac → T4/T8-Atlas
  (Asset-Liste, Größen, Palette und Prompt-Vorlagen für ChatGPT: `docs/ASSETS.md`, A1–A14 freigegeben.)
  (Entscheidung 2026-12-22: kein vorgezogener Grafik-Test nach Phase 1b; Design und Assets beginnen erst hier.)
- [x] Chromeklinik (Cyberdoc), Waffenhändler, Black Market (B21: R76–R95, 1–2 Händler-Räume pro Run als Umweg; auf der PSP noch nicht getestet)
- [ ] Miniboss und Boss (Gang-Anführer, 2–3 Phasen)
  - [x] Boss „JACKAL KING“ mit 3 Phasen im Ausgang (Build 21, COMBAT_SPEC 24 V69–V77, RUN_SPEC 14 R76–R80)
  - [x] Miniboss „ENFORCER“ bewacht den Elite-Raum ab Stufe 2, Beute und XP für Boss und Enforcer (Build 24, COMBAT_SPEC 25 V78–V84, RUN_SPEC 17 R101–R105; R104 ersetzt R80)
  - [ ] Test von Boss und Enforcer auf der PSP, Musik im Bosskampf (anderer Agent)
- [ ] Musik und Soundeffekte, HUD-Gestaltung nach den Konzeptbildern
- [x] Minimal-Hub, Speichern, permanente Progression (Build 21: Versteck mit Missions-Terminal, Fixer und Rekord-Wand, DATA, 12 Upgrades, Speicherformat 2 mit Sicherung; `docs/HUB_SPEC.md` H1–H24; auf der PSP noch nicht getestet)
- **Gate:** Externe Testspieler spielen den Slice dreimal hintereinander freiwillig.

## Phase „Inversion“ – Zeit als Kernmechanik (langfristig, Entwurf 2026-12-24)

Ziel: Zeitumkehr trägt das ganze Spiel. Eine wahre Zeitlinie, bis zu 4 Ebenen vorwärts und invertiert,
Wechsel der Figur beim Tod, umkehrende NPCs, Fixpunkte statt Paradox. Alles lokal, kein Server.
Spezifikation: `docs/TIME_SPEC.md` (Grundmodell vom Nutzer festgelegt, Rest Vorschläge).

- [x] Z0 Determinismus-Gate für Kampf, Infiltration und Stadt (Build 24, `tests/test_determinism.c`: 10 Minuten je Modus Bit für Bit gleich)
- [x] Z1 Rekorder und Wiedergabe, vorwärts und rückwärts (Build 25: 2,2–2,5 Byte pro Figur und Frame; PSP-Selbsttest im Debug-Menü, Hardware-Zahl steht aus)
- [x] Z2 Testraum: mit der eigenen invertierten Ebene spielen (Build 26: Debug-Menü TIME ROOM; T17-Signalringe offen)
- [x] K1-Prototyp „Zukunftsraum“: erst das zukünftige Ich sehen, dann es werden (TIME_SPEC 8.2; Richtung K1–K6 vom Nutzer gutgeheißen 2026-12-27; Build 27, Debug-Menü FUTURE ROOM; Spielgefühl noch offen)
- [ ] Z3 4 Ebenen, Wechsel beim Tod
- [ ] Z4 Fixpunkte und Schleifen
- [ ] Z5 Umkehrende NPCs
- [ ] Z6 Erste Story-Mission mit Zeitebenen
- [ ] Z7 Rückblende in zufälligen Runs

## Phase 4 – Produktion

Ebenen 2–5, restliche Fraktionen, Bosse (u. a. AEGIS UNIT-03), Hub-Ausbau, Skill-Richtungen, Balancing.
Reihenfolge und Umfang werden nach dem Vertical Slice neu geplant.

## Phase 5 – Polish und Veröffentlichung

Leistungsoptimierung, Barrierefreiheit (Farbenblind-Modus für die Signalfarben, Zeitlupen-Option),
Lokalisierung, Steam-Seite, Demo.

---

## Technische Leitplanken (Vorschlag, gilt ab Phase 0)

### Architektur: ein Kampfsystem, zwei Steuerungen

```
           Eingabe (Spieler)          KI (Gegner)
                  \                     /
                   ->   Intent-Puffer  <-        "will leicht angreifen / dashen / hacken"
                            |
                     Actor (gemeinsam)
     ┌──────────────┬──────────────┬───────────────┬──────────────┐
     │ Bewegung     │ Fähigkeiten  │ Ressourcen    │ Status-      │
     │ (Dash, Lauf) │ (Waffen,     │ (HP, Haltung, │ effekte      │
     │              │  Hacks,      │  RAM, OD,     │ (Stagger,    │
     │              │  Cyberware)  │  Munition)    │  Blind, ...) │
     └──────────────┴──────────────┴───────────────┴──────────────┘
                            |
                 Treffer-System (Hitbox/Hurtbox, Schaden, Haltung, Parieren)
                            |
               Feedback (Hitstop, VFX, Sound, Kamera) – nur Darstellung
```

- Spieler und Gegner sind derselbe `Actor`. Der einzige Unterschied ist, wer den Intent-Puffer füllt.
- **Fähigkeiten sind Daten**: Frame-Daten (Anlauf, aktiv, Erholung, Abbruchfenster), Hitbox, Schaden,
  Haltungsschaden, Kosten. Neue Waffen und Gegner entstehen im Editor, nicht im Code.
- **Zeit pro Actor**: Jeder Actor hat `time_scale`; alle Timer, Animationen und Bewegungen benutzen
  `delta * time_scale`. Die Welt (Projektile, Partikel) hat ihren eigenen Faktor.
- **Kampflogik in festen Schritten** (60 Hz), reines C ohne PSP-Aufrufe (wie `src/sim/` in ECHO),
  damit sie auf dem Mac getestet werden kann. Darstellung getrennt. Macht Frame-Daten exakt und
  erlaubt automatische Tests.
- **Feedback trennt sich von Logik**: Treffer erzeugen Ereignisse; VFX, Sound und Kamera hören zu.

### Tests (ab Phase 1a)

- Unit-Tests für Schadensberechnung, Haltung, Parier-Fenster, Ressourcen, Upgrade-Auswahl.
- Szenario-Tests: Zwei Actors mit vorgegebenen Eingaben, prüfen, wer nach N Frames welche HP hat
  (z. B. "Parieren im Frame 3 des Fensters wirft den Gegner in Stagger").
- Red/Green wie im vorigen Projekt: jeder Test wird einmal gegen den absichtlich kaputten Code rot gesehen.
