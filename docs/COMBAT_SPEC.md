# CHROME//OVERDRIVE – Combat-Spezifikation

**Version 1.15** · 2026-12-24 · gehört zu GDD v0.3 · Status: **freigegeben** (F1–F6, V1–V60; V61–V67 Auftrag Nutzer 2026-12-23, umgesetzt; V78–V84 Auftrag Nutzer 2026-12-24, umgesetzt)

Diese Spezifikation beschreibt den Kampf von Prototyp 1a und 1b so genau, dass er ohne Rückfragen
umgesetzt und getestet werden kann. Alle Zahlen sind **Startwerte** zum Ausprobieren auf der PSP; sie
werden im Prototyp über das Debug-Menü verändert und hier nachgetragen.

Markierungen wie im GDD: **[B]** bestätigt, **[V]** Vorschlag, **[F]** frühere Frage, entschieden in Abschnitt 14.

## Versionsverlauf

| Version | Datum | Änderung |
|---|---|---|
| 1.0 | 2026-12-22 | Erster vollständiger Entwurf für Prototyp 1a/1b |
| 1.1 | 2026-12-22 | Freigegeben. F1–F6 wie vorgeschlagen entschieden; Laufgeschwindigkeit ergänzt (1.8 E pro Frame) |
| 1.2 | 2026-12-22 | Abschnitt 15 neu: Lücken, die der Graubox-Prototyp (B2) zeigte, mit den Vorschlägen, nach denen B2 gebaut ist. Freigegebene Regeln unverändert |
| 1.3 | 2026-12-22 | V1–V7 freigegeben; V6 entschieden: der Guard folgt dem Stick, ohne Stick dem Lock-Ziel |
| 1.4 | 2026-12-22 | Abschnitt 16 neu: Lücken bei der Pistole (Build 6), Vorschläge V8–V11. Freigegebene Regeln unverändert |
| 1.5 | 2026-12-22 | V8–V11 freigegeben, ohne Änderung |
| 1.6 | 2026-12-22 | Abschnitt 17 neu: Lücken beim Gunslinger (Build 7), Vorschläge V12–V15. Freigegebene Regeln unverändert |
| 1.7 | 2026-12-22 | V12–V15 freigegeben, ohne Änderung |
| 1.8 | 2026-12-22 | Abschnitt 18 neu: Lücken bei der Wachdrohne (Build 8), Vorschläge V16–V19. Freigegebene Regeln unverändert |
| 1.9 | 2026-12-22 | V16–V19 freigegeben, ohne Änderung |
| 1.10 | 2026-12-22 | Abschnitt 19 neu: Lücken bei Razor (Build 9), Vorschläge V20–V23. Freigegebene Regeln unverändert |
| 1.11 | 2026-12-22 | V20–V23 freigegeben, ohne Änderung |
| 1.12 | 2026-12-22 | Abschnitte 20–22 neu: Quickhacks und HUD (V24–V33), Waffen und Statuseffekte (V34–V45), Regeln für Upgrades und Cyberware (V46–V60). Freigegebene Regeln unverändert |
| 1.13 | 2026-12-22 | V24–V60 freigegeben, ohne Änderung; dazu Abschnitt 6 korrigiert: Upload im eigenen Overdrive viermal statt fünfmal schneller (V32) |
| 1.14 | 2026-12-23 | Abschnitt 23 neu: Spieltest des Nutzers. Fairere Wachdrohne (V61–V63), Dauerfeuer durch Halten (V64), Drohnenschwarm (V65–V67). Auftrag Nutzer 2026-12-23, umgesetzt in Build 20 |
| 1.15 | 2026-12-24 | Abschnitt 25 neu: Miniboss „Enforcer“ (V78–V84). Auftrag Nutzer 2026-12-24 (Roadmap), umgesetzt in Build 24 |

---

## 1. Grundregeln und Einheiten

| Begriff | Festlegung |
|---|---|
| Frame | 1/60 s. Die Kampflogik läuft immer mit 60 Schritten pro Sekunde, unabhängig von der Bildrate. |
| Einheit (E) | Weltmaß am Boden. 1 E = 1 Bildschirmpixel bei Standard-Zoom. Eine Bodenkachel = 32 E. |
| Figurengröße | Kollisionsradius 9 E, Sprite 40–48 px hoch. |
| Laufen | 1.8 E pro Frame (108 E/s), beim Blocken 40 %. |
| Richtung | 360° intern (Stick analog), Sprites in 5 gezeichneten Richtungen + Spiegelung. |
| Zufall | Ein eigener, mit dem Run-Seed gestarteter Zufallsgenerator für die Kampflogik; Effekte haben einen eigenen. Gleiche Eingaben = gleicher Kampf (Replays, Tests). |
| Code | Kampflogik als reines C ohne PSP-Aufrufe (`src/combat/`), auf dem Mac unit-getestet. |

**Ein System für alle [B].** Jede Figur ist ein `Actor` mit denselben Feldern (HP, Haltung, RAM,
Overdrive, Fähigkeiten, Statuseffekte). Spieler-Eingabe und KI schreiben beide nur in den
**Intent-Puffer** des Actors; was danach passiert, entscheidet dieselbe Logik.

## 2. Ablauf eines Kampf-Frames

Feste Reihenfolge, damit gleichzeitige Ereignisse immer gleich ausgehen:

1. Intents lesen (Eingabe bzw. KI), in den Eingabepuffer legen.
2. Zeit pro Actor vorrücken (Abschnitt 8): Hitstop, Overdrive-Faktor.
3. Aktionen fortsetzen oder neue starten (Abbruchregeln, Abschnitt 3.3).
4. Bewegung und Kollision.
5. Treffer sammeln: alle aktiven Hitboxen gegen alle Hurtboxen, **noch nichts anwenden**.
6. Treffer auflösen (Abschnitt 5.6): Parieren vor Blocken vor Ausweichen vor Schaden.
   Zwei Actors, die sich im selben Frame treffen, bekommen beide den Treffer (Trade).
7. Projektile bewegen und treffen (gleiche Auflösung).
8. Statuseffekte und Ressourcen ticken, Tode, Ereignisse für Sound/VFX/Kamera ausgeben.

## 3. Eingabe

### 3.1 Belegung auf der PSP [V, GDD 5.7]

| Aktion | Taste |
|---|---|
| Bewegen | Analogstick (Totzone 0,30) |
| Leichter Angriff | □ |
| Schwerer Angriff | △ (halten = aufladen) |
| Dash | × |
| Schießen | ○ |
| Guard (blocken/parieren) | L |
| Lock-on / Ziel wechseln | R / R + Stick antippen |
| Overdrive | L + R innerhalb von 4 Frames [B, F6] |
| Quickhack | Steuerkreuz ↑ (Hack 1), ↑ halten 12 Frames = Auswahl 1–3 |
| Cyberware 1 / 2 | ← / → |
| Waffenwechsel | ↓ |

### 3.2 Eingabepuffer

- Jeder Tastendruck bleibt **8 Frames** im Puffer und wird ausgeführt, sobald die laufende Aktion ihn
  zulässt. Danach verfällt er (kein "Geister-Angriff" eine Sekunde später).
- Kommen mehrere Eingaben im selben Frame, gilt diese Priorität:
  **Guard > Dash > Overdrive > Finisher > Schwer > Leicht > Schießen > Hack > Cyberware**.
  Verteidigung gewinnt immer, damit sich das Spiel nie "verschluckt", wenn man in Panik drückt.
- L und R im selben 4-Frame-Fenster = Overdrive, nicht Guard. Guard startet deshalb erst nach 4 Frames
  ohne R, **außer** der Parier-Druck wäre damit zu spät: Parieren wird rückwirkend ab dem ersten Frame
  gewertet (das Fenster beginnt beim Druck, nicht nach der Wartezeit).

### 3.3 Abbruchregeln (Cancel)

Jede Aktion hat drei Phasen: **Anlauf** (startup) → **Aktiv** (Hitbox an) → **Erholung** (recovery).
Ob eine neue Aktion eine laufende abbrechen darf, steht in der Frame-Tabelle in der Spalte "Abbruch".
Allgemein:

- Dash und Guard brechen jede eigene Angriffs-**Erholung** ab, nie den Anlauf
  (ein angefangener Angriff ist eine Verpflichtung).
- Schießen bricht die Erholung von Nahkampfangriffen ab, ohne die Combo-Zählung zu verlieren
  (Abschnitt 4.4, "Waffen weben").
- Während **Stagger** und **Finisher** ist nichts abbrechbar.

## 4. Spieler-Aktionen und Frame-Daten

Spalten: Anlauf / Aktiv / Erholung in Frames, Schaden in HP, Haltungsschaden (Abschnitt 5.2),
Bewegung = Vorwärtsschritt während der Aktion.

### 4.1 Katana (Startwaffe Nahkampf)

| Aktion | Anl. | Akt. | Erh. | Abbruch in | Schaden | Haltung | Bewegung | Reichweite / Bogen |
|---|---|---|---|---|---|---|---|---|
| Leicht 1 | 5 | 3 | 14 | Leicht 2 ab Erh. 4; Dash/Guard/Schuss ab Erh. 1 | 10 | 8 | 6 E | 34 E / 120° |
| Leicht 2 | 5 | 3 | 14 | Leicht 3 ab Erh. 4; wie oben | 10 | 8 | 6 E | 34 E / 120° |
| Leicht 3 | 8 | 4 | 22 | Dash/Guard ab Erh. 8 | 16 | 15 | 10 E | 38 E / 160° |
| Schwer | 16 + bis 40 Laden | 5 | 24 | Dash ab Erh. 10 | 24–38 | 30–48 | 14 E | 40 E / 140° |
| Schwer nach Leicht 1/2 | 10 | 5 | 24 | Dash ab Erh. 10 | 28 | 40 | 16 E | 40 E / 140° |
| Dash-Angriff | 3 | 4 | 16 | Dash/Guard ab Erh. 6 | 12 | 10 | 20 E | 30 E / 90° |
| Finisher | 6 | – | 34 | nichts | Abschnitt 5.5 | – | an das Ziel | 32 E |

- Combo-Fenster: Wird Leicht 2 nicht bis zum Ende von Leicht 1 gedrückt, beginnt die Combo von vorn.
- Laden des schweren Angriffs: Schaden und Haltung steigen linear über 40 Frames; bei voller Ladung
  kurzes Aufblitzen am Spieler. Laden kann mit Dash abgebrochen werden.
- **Treffer-Magnetismus:** Zielt die Figur ohne Lock-on, dreht sie sich beim Anlauf um bis zu 30° zum
  nächsten Gegner im Bogen. Mit Lock-on immer zum Ziel.

### 4.2 Dash und perfektes Ausweichen

| Wert | Startwert |
|---|---|
| Dauer | 14 Frames, Strecke 64 E (Geschwindigkeit fällt zum Ende ab) |
| Unverwundbar | Frames 2–10 |
| Erholung | 6 Frames, abbrechbar in Angriff ab Frame 10 (Dash-Angriff) |
| Ladungen | 2, eine Ladung lädt in 45 Frames nach [B, F4] |
| Perfektes Ausweichen | Ein Treffer hätte in Frames 2–6 getroffen → Overdrive +15, Nachbild, die Welt läuft 20 Frames mit Faktor 0,5 (nur Darstellung von "Zeit dehnt sich", Regeln in Abschnitt 8) |
| Nicht ausweichbar | Flächenangriffe am Boden, die beim Dash-Ende noch aktiv sind; Griffe (Bosse) |

### 4.3 Guard: Blocken und Parieren

L drücken öffnet das **Parier-Fenster**; L weiter halten geht danach in **Blocken** über.

| Phase | Frames ab Druck | Ergebnis bei Treffer von vorn (180°-Bogen) |
|---|---|---|
| Perfektes Parieren | 1–4 | kein Schaden; Angreifer: 50 Haltung + 24 Frames Rückstoß-Erstarrung; Overdrive +20; Hitstop 12 |
| Parieren | 5–10 | kein Schaden; Angreifer: 25 Haltung; Overdrive +10; Hitstop 8 |
| Blocken | ab 11, solange L gehalten | 20 % Schaden (Chip) [B, F3]; Haltungsschaden 100 % beim Blockenden |
| Fehlgeschlagen | L innerhalb der Frames 1–10 losgelassen, kein Treffer | 16 Frames Erholung, verwundbar ("Parieren raten" wird bestraft) |

- Wird die Haltung beim Blocken auf 0 gebracht: **Guard Break** = Stagger 75 Frames.
- Rote (nicht parierbare) Angriffe lassen sich weder parieren noch blocken.
- **Projektile parieren:** Parieren und perfektes Parieren zerstören das Projektil. Zurückwerfen nur mit
  dem Upgrade *Bullet Reflection* [B].
- Bewegung beim Blocken: 40 % Laufgeschwindigkeit.

### 4.4 Fernkampf: Pistole (Startwaffe)

| Wert | Startwert |
|---|---|
| Schuss | Anlauf 3, Erholung 10 (frühester nächster Schuss nach 13 Frames) |
| Schaden / Haltung | 6 / 4; kritisch ×1,5 (Chance 10 %) |
| Projektil | 7 E pro Frame, Reichweite 260 E, Radius 3 E |
| Magazin | 12, Nachladen 45 Frames, automatisch bei leerem Magazin oder nach 90 Frames ohne Schuss [B, F5] |
| Zielen | Lock-on-Ziel; ohne Lock-on Blickrichtung mit 15° Zielhilfe |
| Waffen weben | Schießen aus der Erholung eines Nahkampfangriffs hält die Combo 24 Frames offen: Leicht 1 → Schuss → Leicht 2 ist eine Combo |

### 4.5 Lock-on

- R wählt den nächsten Gegner im 120°-Bogen vor der Figur, maximal 220 E; ohne Treffer im Bogen den
  nächsten im Kreis.
- R + Stick antippen (über 0,8 Auslenkung, innerhalb 10 Frames zurück) wechselt zum nächsten Ziel in
  diese Richtung.
- Lock endet bei Tod, über 300 E Abstand oder 60 Frames ohne Sichtlinie. Erneutes R löst den Lock.

### 4.6 Waffenwechsel

↓ wechselt zwischen zwei ausgerüsteten Nahkampfwaffen (ab Prototyp 2). Die Pistole ist immer auf ○.
Wechsel dauert 8 Frames und ist aus jeder Erholung möglich.

## 5. Schadensmodell

### 5.1 Werte jeder Figur

| Wert | Spieler (Start) | Bedeutung |
|---|---|---|
| HP | 100 | 0 = tot |
| Haltung (Poise) | 60 | 0 = Stagger |
| Panzerung | 0 | verringert Schaden, siehe 5.3 |
| RAM | 10 | für Quickhacks |
| Overdrive | 100 | Energie, siehe Abschnitt 8 |

### 5.2 Haltung und Stagger

- Jeder Treffer zieht Haltungsschaden ab.
- Nach 90 Frames ohne Haltungsschaden lädt die Haltung mit 30 pro Sekunde nach.
- Haltung 0 → **Stagger**: Gegner 60 Frames, Spieler 30 Frames. Danach Haltung wieder voll.
- Während Stagger nimmt das Ziel 25 % mehr Schaden und ist **finisherbar**.
- **Superrüstung:** Bestimmte Gegnerangriffe (gelb umrandet) halbieren den Haltungsschaden, den der
  Gegner währenddessen nimmt; er wird von leichten Treffern nicht unterbrochen.
- **Unterbrechen [B]:** Ein Treffer mit Haltungsschaden ≥ 10 während des gegnerischen Anlaufs bricht
  dessen Angriff ab (außer Superrüstung).

### 5.3 Schadensformel

```
effektive_panzerung = max(0, panzerung - durchdringung)
schaden = basis × ladefaktor × (krit ? 1,5 : 1) × (stagger ? 1,25 : 1) × 100 / (100 + effektive_panzerung)
```

Gerundet auf ganze HP, mindestens 1. Kritisch: Chance der Waffe + Implantate; Treffer auf eine sichtbare
Schwachstelle sind immer kritisch.

### 5.4 Trefferreaktion

| Treffer | Rückstoß | Eigener Hitstop (Angreifer und Ziel) |
|---|---|---|
| Leicht | 4 E | 3 Frames |
| Leicht 3 / Dash-Angriff | 10 E | 5 Frames |
| Schwer | 18 E | 7 Frames (voll geladen 9) |
| Schuss | 2 E | 1 Frame (nur Ziel) |
| Parieren / perfekt | Angreifer 12 / 20 E | 8 / 12 Frames |
| Finisher | – | 15 Frames |

Hitstop friert nur die beiden Beteiligten ein, nicht die Welt.

### 5.5 Finisher

- Möglich gegen ein gestaggertes Ziel innerhalb 32 E: Leicht-Taste (Hinweis "□ FINISH" über dem Ziel).
- Der Spieler ist während des Finishers unverwundbar.
- Normale Gegner sterben, wenn ihre HP ≤ 40 % sind, sonst verlieren sie 40 % ihrer Max-HP.
  Elite: 20 % der Max-HP, kein Sofort-Tod. Bosse: eigener Finisher pro Phase.
- Belohnung: Overdrive +25, RAM +2.

## 6. Quickhacks

- Ziel ist das Lock-on-Ziel (ohne Lock-on: kein Hack, kurzer Hinweis).
- **Upload:** Fortschrittsring über dem Ziel. Die Upload-Zeit läuft in der Zeit des Hackers, im eigenen
  Overdrive also viermal schneller relativ zur Welt (korrigiert mit V32).
- Upload bricht ab, wenn der Hacker einen Treffer mit Haltungsschaden nimmt oder das Ziel 30 Frames
  ohne Sichtlinie ist. Bereits bezahltes RAM geht zur Hälfte verloren.
- Der Spieler kann sich während des Uploads bewegen und kämpfen (Hacks sind kein Stillstand).
- RAM lädt 1 pro 120 Frames nach; Finisher +2.

| Hack | RAM | Upload | Wirkung |
|---|---|---|---|
| Waffe blockieren | 3 | 30 | Ziel kann 240 Frames nicht schießen; Drohnen/Türme: Waffe aus |
| Kurzschluss | 4 | 45 | 20 Schaden, 40 Haltung; gegen Maschinen doppelt |
| Overdrive unterbrechen | 5 | 15 | beendet das Overdrive des Ziels, halbiert seine Energie, Ziel 30 Frames erstarrt; auch ohne aktives Overdrive: blockiert es 300 Frames |

Prototyp 1b baut nur "Waffe blockieren"; die anderen beiden folgen in Prototyp 2.

## 7. Gegnerisches Hacken des Spielers

- Ankündigung: violetter Ring über dem Spieler + Ton, Upload mindestens **60 Frames**.
- Gegenmittel: Sichtlinie brechen (hinter Deckung), den Hacker treffen (Haltungsschaden bricht ab),
  eigener Hack "Overdrive unterbrechen" auf den Hacker. Ausweichen hilft nicht.
- Wirkung im Prototyp: "Optik stören" = Lock-on und Zielhilfe 180 Frames aus.

## 8. Overdrive und Zeit pro Figur

### 8.1 Zeitregeln

Jeder Actor hat einen Zeitfaktor `zeit`. Alle seine Zähler (Frames einer Aktion, Cooldowns,
Bewegung, Upload) rücken pro Kampf-Frame um `zeit` vor (Festkomma, 1/256 Frame genau). Projektile,
Partikel und Umgebung benutzen den **Weltfaktor**.

```
weltfaktor = 0,25, wenn irgendein Actor im Overdrive ist, sonst 1,0
zeit(actor) = overdrive_faktor(actor), wenn er im Overdrive ist
            = weltfaktor × resistenz(actor), sonst        (resistenz 1,0; Bosse Phase 3: 2,0)
```

- Zwei Actors im Overdrive laufen beide mit ihrem Overdrive-Faktor (Start 1,0) und kämpfen normal
  gegeneinander, während der Rest der Welt mit 0,25 läuft [B].
- Hitstop setzt `zeit` des betroffenen Actors für die Hitstop-Dauer auf 0.
- **Asymmetrie zugunsten des Spielers [B, F1]:** Ist nur ein Gegner im Overdrive, läuft der Spieler mit
  0,5 statt 0,25. Gegner-Overdrive soll Druck machen, aber den Spieler nicht hilflos machen.

### 8.2 Energie

| Wert | Startwert |
|---|---|
| Maximum | 100 |
| Aktivieren | mindestens 30 Energie nötig; Aktivierung 6 Frames (Glitch-Effekt), währenddessen unverwundbar |
| Verbrauch | 40 pro Sekunde in Spielerzeit (volle Leiste = 2,5 s, gefühlt 10 s Welt) |
| Beenden | L + R erneut, Energie 0, oder Stagger |
| Nachladen | perfektes Parieren +20, Parieren +10, perfektes Ausweichen +15, Kill +10, Finisher +25, sonst +2 pro Sekunde |
| Cooldown | 60 Frames nach dem Ende, bevor es wieder aktiviert werden kann |

### 8.3 Im Overdrive anders

- Nachbilder des Spielers (jedes 4. Frame ein Abbild, 12 Frames sichtbar).
- Projektile sind deutlich sichtbar (verlängerte Leuchtspur) und können pariert werden.
- Implantate (Reflex, Phantom, Reaper, Singularity, Black Chrome [B]) verändern genau diese Werte:
  Faktor, Verbrauch, Dash im Overdrive, Verlängerung durch Kills. Siehe Master-Prompt Abschnitt 9.

## 9. Gegner-Signale (Pflicht für jeden Angriff)

Die Ankündigung muss mindestens so lange sichtbar sein, bevor der Angriff aktiv wird
(in Zeit des Angreifers; im Spieler-Overdrive also länger):

| Signal | Bedeutung | Mindestdauer | Antwort |
|---|---|---|---|
| Weißes Aufblitzen der Waffe | normaler Nahkampfangriff, parierbar | 14 Frames | Parieren, Ausweichen, Unterbrechen |
| Rotes Aufblitzen + Ton | nicht parierbar, nicht blockbar | 24 Frames | Ausweichen |
| Rote Bodenfläche | Flächenangriff | 40 Frames | Fläche verlassen |
| Laserlinie zum Spieler | gezielter Schuss | 30 Frames | Ausweichen, Deckung, Parieren (Timing beim Schuss) |
| Gelber Rand um den Gegner | Superrüstung aktiv | während des Angriffs | nicht wegschlagen, ausweichen |
| Cyan-Glitch um den Gegner | Gegner startet Overdrive | 30 Frames | eigenes Overdrive, Hack, Abstand |
| Violetter Ring über dem Spieler | Spieler wird gehackt | 60 Frames | Sichtlinie brechen, Hacker treffen |

## 10. KI-Grundregeln

- KI entscheidet alle 10 Frames neu und schreibt Intents, wie ein Spieler Tasten drückt. Sie darf nur
  Aktionen benutzen, die ihr Actor besitzt, mit denselben Frame-Daten und Kosten.
- **Reaktionszeit:** Die KI sieht Spieleraktionen erst nach 12–20 Frames (je nach Gegner). Damit
  pariert ein Gegner nie "perfekt aus dem Nichts".
- **Angriffs-Tokens:** Höchstens 2 Gegner greifen den Spieler gleichzeitig im Nahkampf an, höchstens
  2 schießen gleichzeitig. Die übrigen umkreisen, flankieren oder laden nach. Das hält Gruppen fair.
- **Abstand halten:** Fernkämpfer halten 120–180 E Abstand und suchen Sichtlinie.

## 11. Gegner für Prototyp 1a/1b

| Gegner | Fraktion | HP | Haltung | Fähigkeiten | Besonderheit |
|---|---|---|---|---|---|
| Street Punk | Chrome Jackals | 40 | 30 | Messer: 2er-Combo (Anl. 16, Signal weiß), Dash nach hinten | kommt in Gruppen, Reaktionszeit 20 |
| Gunslinger | Chrome Jackals | 35 | 25 | Pistole: 3er-Salve (Laserlinie 30 Frames), Dash zur Seite | hält Abstand, flieht vor Nahkampf |
| Wachdrohne | Machine Division | 30 | – | Einzelschuss alle 90 Frames, schwebt | keine Haltung; Stagger nur durch Kurzschluss oder 2 Paraden; Nahkampf trifft nur, wenn sie tief fliegt (nach dem Schuss) |
| Razor (Elite) | Chrome Jackals | 120 | 80 | Katana mit denselben Frame-Daten wie der Spieler, pariert 30 % der leichten Angriffe nach dem zweiten Treffer (Signal: Klinge leuchtet), Overdrive 90 Frames einmal pro 20 s | Testfall für "Gegner benutzt dasselbe System" und Overdrive-Duelle |

## 12. Feedback (nur Darstellung, keine Regeln)

| Ereignis | Bild | Kamera | Ton |
|---|---|---|---|
| Treffer leicht | Ziel 2 Frames weiß, Funken | – | kurzer Schnitt |
| Treffer schwer | Ziel 3 Frames weiß, Funkenkegel | Shake 3 px, 8 Frames | tiefer Schlag |
| Parieren / perfekt | Funkenstern / + Ring, Klinge blitzt | Shake 2 / 4 px | Metallklang / heller |
| Stagger | Ziel taumelt, Sterne-Glitch | – | Brechgeräusch |
| Finisher | Bild 15 Frames eingefroren, Zoom 10 % | Shake 5 px | eigener Klang |
| Overdrive an | Farbverschiebung, Rauschen, Nachbilder | – | Ton fällt eine Oktave |
| Spieler getroffen | Rand rot, Spieler blinkt 30 Frames | Shake 3 px | Schmerzton |

Kein Effekt darf ein Gegner-Signal aus Abschnitt 9 verdecken (Signale zuletzt zeichnen).

## 13. Testbare Szenarien (werden zu Unit-Tests)

Jedes Szenario läuft auf dem Mac in der reinen C-Kampflogik, mit festen Eingaben pro Frame, und wird
Red/Green geprüft.

1. Leicht 1 trifft einen stehenden Street Punk: 10 HP Schaden, 8 Haltung, Hitstop 3 bei beiden.
2. Leicht 1 → Leicht 2 innerhalb des Fensters ist eine Combo; zu spät gedrückt beginnt wieder Leicht 1.
3. Eingabe 8 Frames vor Ende der Erholung wird ausgeführt; 9 Frames vorher verfällt sie.
4. Guard-Druck und Leicht-Druck im selben Frame: Guard gewinnt.
5. Parieren in Frame 3 nach Druck: perfekt (kein Schaden, Angreifer −50 Haltung, Overdrive +20).
6. Parieren in Frame 8: normal (−25 Haltung, +10). In Frame 11: Blocken (20 % Schaden).
7. Rot markierter Angriff wird weder pariert noch geblockt.
8. Dash: Treffer in Frame 4 verfehlt und zählt als perfektes Ausweichen; Treffer in Frame 12 trifft.
9. Haltung auf 0 → Stagger 60 Frames, danach volle Haltung; Finisher nur während Stagger möglich.
10. Treffer mit ≥ 10 Haltung im gegnerischen Anlauf bricht den Angriff ab; mit Superrüstung nicht.
11. Schießen aus der Erholung von Leicht 1, danach Leicht → wird Leicht 2 (Waffen weben).
12. Overdrive: Spieler 1,0, Gegner 0,25; ein Gegnerangriff mit 16 Frames Anlauf braucht 64 Kampf-Frames.
13. Beide im Overdrive: beide 1,0, ein dritter Gegner 0,25.
14. Nur der Gegner im Overdrive: Spieler 0,5 [B, F1].
15. Hack-Upload bricht bei Haltungstreffer ab und erstattet die Hälfte des RAMs.
16. Zwei Actors treffen sich im selben Frame: beide nehmen Schaden (Trade), Reihenfolge egal.
17. Gleiche Eingaben, gleicher Seed: identischer Zustands-Hash nach 3600 Frames.
18. KI-Tokens: Bei 4 Street Punks greifen nie mehr als 2 gleichzeitig an.

## 14. Entscheidungen (früher offene Fragen)

Am 2026-12-22 freigegeben, alle wie vorgeschlagen [B]:

| ID | Frage | Entscheidung |
|---|---|---|
| F1 | Wie stark soll gegnerisches Overdrive den Spieler verlangsamen? | 0,5 (Spieler im Vorteil), die Welt 0,25 |
| F2 | Werden parierte Projektile ohne Upgrade zurückgeworfen? | Nein, nur mit *Bullet Reflection* [B] |
| F3 | Nimmt man beim Blocken etwas Schaden (Chip)? | 20 % |
| F4 | Wie viele Dash-Ladungen? | 2, je 45 Frames Nachladen |
| F5 | Nachladen automatisch oder per Taste? | automatisch (es gibt keine freie Taste) |
| F6 | Overdrive auf L+R oder auf eine eigene Taste (↓, Waffenwechsel dann auf Select)? | L+R, im Prototyp testen |

## 15. Entscheidungen aus Prototyp 1a (Build 2)

Diese Punkte standen nicht in der Spec, der Prototyp brauchte aber eine Antwort. Am 2026-12-22
freigegeben [B]; alle haben Unit-Tests. Zahlen sind Startwerte für das Testspiel auf der PSP.

| ID | Frage | Entscheidung |
|---|---|---|
| V1 | Dürfen sich Figuren durchdringen? | Nein. Körper sind Kreise mit 8 E Radius und halten 16 E Abstand; ein Dash geht hindurch |
| V2 | Darf ein Gegner einen gestaggerten Spieler mit einem Finisher treffen? | Nein, der Finisher ist nur eine Spieleraktion. Gegner treffen den gestaggerten Spieler normal (×1,25). Razor (Elite) und Bosse: später eigene Entscheidung |
| V3 | L+R kurz nach L: Der Guard hat schon begonnen | Overdrive in den ersten 5 Frames eines Guards beendet ihn ohne Fehlschlag-Erholung; später bleibt der Guard stehen |
| V4 | R allein oder R als Teil von L+R? | R wartet 4 Frames auf ein L, dann Lock-on (oder beim schnellen Loslassen). L wirkt sofort |
| V5 | Treffer-Magnetismus: Wer zählt als "im Bogen"? | Gegner im Angriffsbogen bis 1,5 × Reichweite; Drehung höchstens 30° |
| V6 | Mit Lock-on: Wohin zeigt der Guard? | Zur Stick-Richtung; ohne Stick-Eingabe zum Lock-Ziel. So pariert man auch Angriffe von der Seite |
| V7 | Street Punk ohne Angriffs-Token | Hält 55–85 E Abstand und umkreist den Spieler; nach der Combo 50 % Dash nach hinten, dann 60–120 Frames Pause |

## 16. Festlegungen aus Build 6 (Pistole), freigegeben 2026-12-22

Abschnitt 4.4 legt die Pistole fest; diese Punkte waren offen. Build 6 ist nach den Vorschlägen
gebaut, alle haben Unit-Tests in `tests/test_pistol.c`. Freigegeben am 2026-12-22 wie vorgeschlagen.

| ID | Frage | Entscheidung |
|---|---|---|
| V8 | Was passiert beim Parieren eines Projektils mit dem Schützen? | Nichts: Das Projektil wird zerstört (4.3), der Parierende bekommt Overdrive wie beim Nahkampf (+10 / +20). Kein Haltungsschaden und kein Hitstop für den entfernten Schützen. Blocken: 20 % Chip, voller Haltungsschaden beim Blockenden |
| V9 | Wann geht nach dem Schuss die Combo weiter ("Waffen weben")? | Leicht bricht die Erholung des Schusses nicht ab. Die Kette bleibt bis 24 Frames nach dem Ende des Schusses offen; das nächste Leicht ist dann Leicht 2 (bzw. 3) |
| V10 | In welchem Frame verlässt der Schuss die Waffe? Was bricht den Schuss ab? | Frame 4 (nach 3 Frames Anlauf), Länge 13 Frames. Dash und Guard brechen die Erholung des Schusses ab, wie bei Nahkampfangriffen (3.3) |
| V11 | Kann ein Schuss im Anlauf unterbrochen werden? | Ja, wie ein Nahkampfangriff: Treffer mit mindestens 10 Haltung im Anlauf bricht ihn ab (5.3) |

Weitere Festlegungen ohne Regelcharakter: Ein Projektil prüft seinen Weg in Schritten von höchstens
4 E (nichts wird übersprungen); es startet 10 E vor der Figur; durch Unverwundbarkeit und Dash fliegt
es hindurch und kann dahinter noch treffen.

## 17. Festlegungen aus Build 7 (Gunslinger), freigegeben 2026-12-22

Abschnitt 11 legt den Gunslinger nur grob fest (35 HP, 25 Haltung, 3er-Salve mit 30 Frames
Laserlinie, Dash zur Seite, hält Abstand, flieht vor Nahkampf). Build 7 ist nach diesen Vorschlägen
gebaut; alle haben Unit-Tests in `tests/test_gunslinger.c`. Freigegeben am 2026-12-22 wie vorgeschlagen.

| ID | Frage | Entscheidung |
|---|---|---|
| V12 | Wie verhält sich die Laserlinie? | Sie folgt dem Ziel 20 Frames lang und friert in den letzten 10 Frames ein (dicker, blinkend). Alle drei Schüsse fliegen entlang der eingefrorenen Linie: Ein später Schritt oder Dash zur Seite weicht der ganzen Salve aus. Die Laserphase zählt als Anlauf: Ein Treffer mit mindestens 10 Haltung bricht sie ab (wie V11). Dash und Guard brechen erst nach dem letzten Schuss ab |
| V13 | Werte der Gunslinger-Pistole? | Schaden 5, Haltung 4, kein Krit, Kugel 5 E pro Frame (langsamer als die des Spielers, damit Parieren lesbar bleibt), Reichweite 300, Schüsse 8 Frames auseinander, Erholung 24; die ganze Salve dauert 73 Frames. Magazin 3, danach 60 Frames Nachladen |
| V14 | Wie entscheidet die KI? | Reaktionszeit 16. Schießt aus 100–260 E, nur mit einer der 2 Schuss-Marken (Abschnitt 10), danach 60–120 Frames Pause. Unter 120 E weicht sie zurück, unter 70 E rennt sie, unter 48 E dasht sie zur Seite (höchstens alle 120 Frames). An der Arenawand weicht sie seitlich aus statt in die Wand. Sie benutzt nie das Messer |
| V15 | Wann kommen Gunslinger? | Welle 1 keiner, Welle 2 einer, ab Welle 3 zwei. Die Gesamtzahl der Gegner pro Welle bleibt wie bisher |

Darstellung (keine Regel): rötlicher, schmaler, größer als der Punk, mit Hut und Pistole; Laser rot
und als Signal zuletzt gezeichnet (Abschnitt 12); kurzer hoher Ton, wenn der Laser beginnt.

## 18. Festlegungen aus Build 8 (Wachdrohne), freigegeben 2026-12-22

Abschnitt 11 legt fest: 30 HP, keine Haltung, Einzelschuss alle 90 Frames, schwebt; Stagger nur
durch Kurzschluss oder 2 Paraden; Nahkampf trifft nur, wenn sie nach dem Schuss tief fliegt. Der
Kurzschluss kommt mit den Quickhacks. Build 8 ist nach diesen Vorschlägen gebaut; alle haben
Unit-Tests in `tests/test_drone.c`. Freigegeben am 2026-12-22 wie vorgeschlagen.

| ID | Frage | Entscheidung |
|---|---|---|
| V16 | Wie schießt die Drohne? | Wie der Gunslinger mit Laserlinie (30 Frames, 20 folgen, 10 eingefroren; Abschnitt 9 verlangt ein Signal), aber nur ein Schuss: Schaden 6, Kugel 5 E pro Frame, Reichweite 300, Erholung 20, ein Schuss dauert 53 Frames. Von Schuss zu Schuss genau 90 Frames. Sie teilt sich die 2 Schuss-Marken mit den Gunslingern |
| V17 | Wann fliegt sie tief? | 45 Frames ab ihrem Schuss und während eines Staggers. Sonst schwebt sie hoch, und Klingen gehen unter ihr durch (kein Treffer, kein Ereignis). Kugeln treffen sie immer |
| V18 | Was heißt "keine Haltung" und "2 Paraden"? | Treffer machen keinen Haltungsschaden, staggern und unterbrechen sie nie, auch nicht in der Laserphase. Jede parierte Kugel (normal oder perfekt) zählt; bei 2 staggert sie 60 Frames, dann zählt es von vorn. Ein Finisher geht wie bei jedem gestaggerten Gegner. Anzeige: 2 Punkte unter der HP-Leiste |
| V19 | Bewegung und Wellen? | Bewegt sich wie der Gunslinger (120–180 E Abstand, weicht an der Wand seitlich aus), aber ohne Dash; Reaktionszeit 12. Welle 4 bringt eine Drohne, ab Welle 5 zwei; sie ersetzen Punks, die Gesamtzahl bleibt |

## 19. Festlegungen aus Build 9 (Razor), freigegeben 2026-12-22

Abschnitt 11 legt fest: 120 HP, 80 Haltung, Katana mit den Frame-Daten des Spielers, pariert 30 % der
leichten Angriffe nach dem zweiten Treffer (Signal: Klinge leuchtet), Overdrive 90 Frames einmal pro
20 s. Razor benutzt Katana, Guard, Parieren und Overdrive des Kampf-Kerns unverändert; nur die
Entscheidungen sind eigene. Build 9 ist nach diesen Vorschlägen gebaut; Tests in `tests/test_razor.c`. Freigegeben am 2026-12-22 wie vorgeschlagen.

| ID | Frage | Entscheidung |
|---|---|---|
| V20 | Wie greift Razor an? | Mit einer der 2 Nahkampf-Marken, wie die Punks. 70 %: Leicht-Kette aus 2 oder 3 Schlägen, 30 %: ein ungeladener schwerer Angriff. Danach 40–80 Frames Pause, in 30 % der Fälle Dash zurück. Ohne Marke umkreist er den Spieler in 45–70 E. Reaktionszeit 12 |
| V21 | Was heißt "nach dem zweiten Treffer"? | Zwei Treffer des Spielers ohne 60 Frames Pause dazwischen. Dann leuchtet die Klinge, bis 60 Frames lang kein Treffer kommt oder Razor pariert hat. Solange sie leuchtet, beginnt Razor bei jedem neuen leichten Angriff des Spielers in 50 E mit 30 % Wahrscheinlichkeit den Guard (gehalten 14 Frames, zum Spieler gedreht). Dafür sieht er den Angriffsbeginn ohne Reaktionszeit: eine bewusste Ausnahme von Abschnitt 10, angekündigt durch die leuchtende Klinge. Die Parade läuft nach Abschnitt 4.3 (meist normale Parade, selten perfekt) |
| V22 | Wann geht Razor in Overdrive? | Frühestens 10 s nach seinem Erscheinen, danach höchstens alle 20 s, nur wenn der Spieler näher als 150 E ist. Erst 30 Frames Cyan-Glitch (Abschnitt 9), dann 90 eigene Frames Overdrive, dann beendet er es selbst. Er startet mit voller Energie; es gelten die Energieregeln aus 8.2. Ein Stagger bricht die Warnung ab (neuer Versuch nach 2 s) und beendet Overdrive (8.2) |
| V23 | Wann kommt Razor? | Ab Welle 6 in jeder dritten Welle (6, 9, 12 …), statt eines Street Punks. Die Gesamtzahl bleibt |

Debug-Menü (keine Regel): Eintrag SPAWN ENEMY, links/rechts wählt Punk, Gunslinger, Drohne oder
Razor, ✕ setzt ihn 100 E vor den Spieler (an der Wand hinter ihn). Ein Spawn in der Wellenpause wird
erst bekämpft, bevor die nächste Welle kommt.


## 20. Festlegungen aus Build 11 (Quickhacks, HUD), freigegeben 2026-12-22

Abschnitt 6 und 7 legen die Quickhacks fest; diese Punkte waren offen. Build 11 ist nach den
Vorschlägen gebaut; alle haben Unit-Tests in `tests/test_hack.c`. Die Hacks gehören zum Kampf-Kern
(`src/combat/hack.c`): Spieler und Gegner hacken mit denselben Regeln, denselben Feldern im Actor.

| ID | Frage | Entscheidung |
|---|---|---|
| V24 | Wie wählt man den Hack (3.1: "↑ Hack 1, ↑ halten 12 Frames = Auswahl 1–3")? | ↑ **antippen** lädt den gewählten Hack hoch (am Anfang Hack 1, "Waffe blockieren"). Der Hack geht beim **Loslassen** los, weil erst dann klar ist, ob man tippt oder hält. ↑ **12 Frames halten** öffnet die Auswahl (Liste unter der Leiste oben links, das Spiel läuft weiter); ← / → wählt Hack 1–3 (läuft im Kreis), Loslassen lädt den gewählten hoch. Die Wahl bleibt für das nächste Antippen. ← / → wirken nur, solange die Auswahl offen ist (später Cyberware) |
| V25 | Wann wird RAM bezahlt, und was geht nicht? | Beim Start des Uploads, ganz. Kein Start und ein kurzer Hinweis (Banner + Ton) bei: kein Lock-on-Ziel ("NO TARGET"), zu wenig RAM ("NO RAM"), schon ein Upload unterwegs ("UPLOAD RUNNING"; immer nur ein Upload pro Figur). Im Stagger und während der Erstarrung startet kein Hack (der Druck wartet die üblichen 8 Frames). Der Upload behält sein Ziel, auch wenn der Lock wechselt oder endet. Der Druck-Frame ist Upload-Frame 1. Im Hitstop (Zeit 0) steht der Upload still |
| V26 | Wie viel RAM kommt bei Abbruch zurück? | Die Hälfte, **aufgerundet** (zugunsten des Spielers): 3 → 2 zurück, 4 → 2, 5 → 3. Abbruch auch, wenn das Ziel stirbt (gleiche Erstattung) oder der Hacker stirbt (nichts zurück). "Treffer mit Haltungsschaden" heißt: Die Haltung des Hackers sinkt in diesem Frame, egal wodurch (Treffer, Kugel, Block, Parade gegen ihn). Ein Treffer ohne Haltungsschaden bricht nicht ab. Ein Stagger oder die Erstarrung durch "Overdrive unterbrechen" bricht immer ab |
| V27 | Was heißt "30 Frames ohne Sichtlinie", solange es keine Deckung gibt? | Das Ziel zählt als "nicht sichtbar", wenn es mehr als **300 E** entfernt ist (wie das Lock-Ende in 4.5). Nach 30 eigenen Frames am Stück ohne Sicht bricht der Upload ab; kommt das Ziel vorher zurück, zählt es von vorn. Mit Deckung (Phase 2/3) kommt "Wand zwischen beiden" dazu |
| V28 | Wie wirkt "Kurzschluss" genau? | 20 Schaden und 40 Haltung, gegen Maschinen (Actor-Feld `machine`: Wachdrohne, später Türme) 40 und 80. Schaden nach 5.3 (Stagger ×1,25, Panzerung), kein Krit. Kein Blocken, Parieren oder Ausweichen, kein Hitstop, kein Rückstoß. Er unterbricht einen Anlauf wie ein Treffer (5.2, Superrüstung halbiert). Die Drohne hat keine Haltung: Kurzschluss staggert sie direkt (Abschnitt 11). Tötet er, bekommt der Hacker das Kill-Overdrive |
| V29 | "Waffe blockieren" und "Overdrive unterbrechen" genau? | **Waffe blockieren**: 240 Frames in der Zeit des Ziels kein Schuss; ein Schuss, der gerade zielt (Laser) oder läuft, endet sofort ohne Kugel; Nachladen läuft weiter. Bei der Drohne gleich ("Waffe aus"). Die KI versucht mit blockierter Waffe nicht zu schießen. **Overdrive unterbrechen**: Läuft das Overdrive, endet es (60 Frames Cooldown wie in 8.2), die Energie wird halbiert, das Ziel ist 30 eigene Frames erstarrt (wie Rückstoß, nichts startet). **In beiden Fällen** ist Overdrive danach 300 eigene Frames gesperrt. Außerdem bricht es einen laufenden Upload des Ziels ab (Gegenmittel aus 7) |
| V30 | Welcher Hack hackt den Spieler, mit welchen Werten? | Neuer Hack **"Optik stören"** im selben System: 4 RAM, 60 Frames Upload (das ist die Warnzeit aus 7 und 9), Wirkung 180 Frames in der Zeit des Spielers: Lock-on fällt weg, R findet kein Ziel, keine 15°-Zielhilfe beim Schuss und kein Treffer-Magnetismus beim Nahkampf (beides ist "Zielhilfe"). Damit kann der Spieler in der Zeit auch nicht hacken (kein Lock). Gegenmittel wie in 7: den Hacker treffen (jeder Haltungsschaden), "Overdrive unterbrechen" auf den Hacker, Abstand über 300 E. Ausweichen hilft nicht |
| V31 | Wer hackt den Spieler, und wie oft? | Nur der **Gunslinger** (Hacker der Chrome Jackals, steht weit weg und ist damit schwer zu treffen; Abschnitt 11 ändert sich sonst nicht). Er hat 4 RAM (1 pro 120 Frames nach). Er hackt frühestens 5 s nach dem Erscheinen, danach höchstens alle 10 s, nur aus 100–260 E (seine Schussweite), nie, wenn die Optik des Spielers schon gestört ist, und nie, wenn ein anderer Gegner schon hackt (immer nur **ein** gegnerischer Hack auf den Spieler). Er läuft und schießt dabei normal weiter. Die Wachdrohne, Punks und Razor hacken nicht |
| V32 | In welcher Zeit laufen Wirkungen und RAM? | Alles in der Zeit der betroffenen Figur (8.1): Upload und RAM-Nachladen in der Zeit des Hackers, Wirkungsdauern (240, 300, 180, 30 Frames) in der Zeit des Ziels. Hinweis zu Abschnitt 6: Mit den Faktoren aus 8.1 (eigenes Overdrive 1,0, Welt 0,25) ist der Upload relativ zur Welt **viermal** schneller, nicht fünfmal; der Text in 6 sollte "viermal" sagen. Der Finisher-Bonus (+2) und das Nachladen gehen nie über das Maximum (Spieler 10) |
| V33 | Was zeigt das HUD (Phase 1b, Graubox, im Code gezeichnet)? | Oben links: HP, RAM als Punkte (die Punkte, die der gewählte Hack kostet, weiß umrandet; der nächste Punkt füllt sich unten), Overdrive, Dash-Ladungen, Zeile "^ Hackname Kosten" (blass ohne Lock oder ohne RAM; während des Uploads ein Fortschrittsbalken). Unten links: Waffenfeld mit zwei Nahkampf-Plätzen (Katana, zweiter leer "v ---" für Prototyp 2) und der Pistole mit Munition oder Nachladen ("BLOCKED", wenn die eigene Waffe gesperrt ist). Über dem Ziel ein blauer Upload-Ring. Über Gegnern: HP- und Haltungsbalken, kleines Symbol "Waffe gesperrt" (Pistole, rot durchgestrichen) und "Overdrive gesperrt". Wird der Spieler gehackt: violetter Ring mit Fortschritt über dem Spieler (als Signal zuletzt gezeichnet), ein violetter Punkt über dem Hacker, Banner "ENEMY HACK" und Warnton; danach "OPTICS JAMMED" mit Restzeit oben in der Mitte |

Töne (keine Regel, Platzhalter aus dem Synthesizer): Upload startet (kurzer steigender Ton), Upload
fertig (heller Ton), Abbruch oder kein Hack (fallender Ton), gegnerischer Hack auf den Spieler
(Warnton). Ereignisse `EV_HACK_START`, `EV_HACK_DONE`, `EV_HACK_ABORT`, `EV_HACK_FAIL`.
## 21. Festlegungen aus Build 12 (Waffen, Fähigkeitssystem), freigegeben 2026-12-22

Abschnitt 4.6 legt fest: ↓ wechselt zwischen zwei Nahkampfwaffen, die Pistole bleibt auf ○, der
Wechsel dauert 8 Frames und geht aus jeder Erholung. Build 12 baut das, dazu eine zweite Nahkampf-
und eine zweite Fernkampfwaffe mit eigener Spielweise und ein Fähigkeitssystem als Daten:
Statuseffekte (Tabelle `g_status` in `src/combat/status.c`) und Werte-Modifikatoren (`ActorMods` in
`src/combat/combat.h`) für Upgrades und Cyberware. Ohne Modifikatoren und Statuseffekte läuft jeder
Kampf genau wie vorher (Test mit festen Prüfsummen). Tests in `tests/test_weapons.c`,
`tests/test_status.c` und `tests/test_weapons_golden.c`.

| ID | Frage | Entscheidung |
|---|---|---|
| V34 | Wie läuft der Waffenwechsel genau? | Die andere Waffe ist sofort in der Hand; die 8 eigenen Frames sind der Preis, in ihnen startet keine andere Aktion (Drücke bleiben 8 Frames im Puffer). Gehen geht dabei mit voller Geschwindigkeit. Möglich aus Leerlauf, aus jeder Erholung eines Nahkampfangriffs (ab Erholungs-Frame 1), aus der Erholung eines Schusses (nach der letzten Kugel) und aus der Erholung des Dash (Frame 15–20). Nicht aus Anlauf, Aktiv, Guard, Fehlparade, Rückstoß, Stagger, Finisher. Priorität: nach Schießen (Guard > Dash > Finisher > Schwer > Leicht > Schießen > Wechsel). Die Combo und das Waffen-Weben enden beim Wechsel. Ohne zweite Waffe tut ↓ nichts |
| V35 | Was ist die zweite Nahkampfwaffe? | **Mono-Hammer**: langsam und verpflichtend, dafür unbeirrbar. Leicht 1: 10/4/20, 18 Schaden, 18 Haltung, 38 E / 150°; Leicht 2: 12/4/26, 22 / 24, 40 E / 180° (Kette aus 2 Schlägen, Leicht 2 ab Erholung 8); Schwer: 22/6/30, 30 / 45, 44 E / 140°, Rückstoß 20; Schwer aus der Kette: 16/6/30, 34 / 50; Dash-Angriff: 6/5/22, 16 / 20. Dash, Guard und Finisher wie beim Katana |
| V36 | Wie lädt der Hammer? | In **3 Stufen** statt stufenlos: Stufe 1 nach 20, 2 nach 40, 3 nach 60 Frames Halten. Schaden 30 / 40 / 50 / 60, Haltung 45 / 60 / 75 / 90. Mit jeder Stufe wächst die Reichweite von 44 auf 64 E und der Bogen von 140° auf 360°: Stufe 3 ist ein **Rundum-Schlag**, der jeden Gegner in 64 E trifft. Über dem Spieler steht „LV 1–3“. Das Katana lädt weiter wie in 4.1 (stufenlos, 40 Frames, 38 / 48) |
| V37 | Was schützt den langsamen Hammer? | Beide schweren Angriffe haben **Superrüstung** (Abschnitt 5.2) vom ersten Anlauf-Frame bis zum Ende der aktiven Frames, auch während des Ladens: Haltungsschaden halbiert, kein Unterbrechen. Ein ladendes Katana wird vom selben Treffer unterbrochen |
| V38 | Was ist die zweite Fernkampfwaffe? | **Schrotflinte**: 6 Schrotkugeln, gleichmäßig über 30° gefächert. Je Kugel 4 Schaden, 7 Haltung, Rückstoß 1 E, keine Krits. Anlauf 5, Erholung 24, 8 E pro Frame, Reichweite 110 E, Radius 2 E, Magazin 4, Nachladen 75 Frames, automatisch nach 120 Frames ohne Schuss, 20° Zielhilfe, Weben 24 Frames wie die Pistole. Aus nächster Nähe treffen alle 6 (24 Schaden, 42 Haltung: ein Street Punk wird gestaggert), auf 55 E noch 4, auf 100 E noch 2, ab 110 E keine |
| V39 | Wie verhalten sich Schrotkugeln? | Jede Kugel ist ein eigenes Projektil nach 4.3/4.4: einzeln parierbar, blockbar, ausweichbar; eine Parade zerstört nur die Kugel, die sie trifft. Jede treffende Kugel gibt dem Ziel 1 Frame Hitstop. Ein Schuss verbraucht eine Patrone. Bis zu 48 Projektile gleichzeitig (vorher 32) |
| V40 | Welche Statuseffekte gibt es, mit welchen Werten? | **Brennen**: 180 Frames, 2 Schaden je 30 Frames (erster Schaden nach 30 Frames, also 12 je Stapel), stapelt bis 3, keine Haltungsregeneration. **Verlangsamt**: 120 Frames, Gehen und Dash-Weg −40 %. **Waffe blockiert**: 240 Frames (Abschnitt 6), kein Schuss. **Optik gestört**: 180 Frames (Abschnitt 7), kein Lock-on, keine Zielhilfe. **Betäubt**: 30 Frames, siehe V43. Schaden über Zeit ignoriert Panzerung und Guard, macht keinen Haltungsschaden und keinen Hitstop; ein Kill durch Brennen zählt für den Verursacher (Overdrive +10) |
| V41 | Was genau sperren „Waffe blockiert“ und „Optik gestört“? | Waffe blockiert: kein neuer Schuss, und eine laufende Salve feuert keine weitere Kugel. Optik gestört: ein laufender Lock-on fällt sofort weg, R lockt nicht, Schüsse bekommen keine Zielhilfe. Die 30°-Hilfe der Nahkampfangriffe (4.1) bleibt |
| V42 | Was passiert, wenn ein Effekt erneut kommt oder alle Plätze voll sind? | Jeder Effekt hat eine Regel in der Tabelle: **Erneuern** (Dauer beginnt neu: Verlangsamt, Waffe blockiert, Optik gestört), **Stapeln** (ein Stapel mehr bis zum Maximum, Dauer neu, Wirkung × Stapel: Brennen), **Verlängern** (Dauer addiert, höchstens Maximum × Dauer; noch unbenutzt), **Ignorieren** (läuft er schon, passiert nichts: Betäubt, damit es kein Dauer-Betäuben gibt). Eine Figur trägt höchstens 4 Effekte; ein fünfter ersetzt den, der am frühesten enden würde. Prozent-Werte mehrerer Effekte werden addiert. Alle Dauern laufen in der eigenen Zeit der Figur (8.1): in fremdem Overdrive viermal so lange in Weltzeit, im Hitstop gar nicht |
| V43 | Was macht „Betäubt“? | 30 eigene Frames: bricht die laufende Aktion ab (nicht Stagger oder Finisher), keine neue Aktion, kein Gehen, kein Overdrive. Gedrückte Tasten bleiben 8 Frames im Puffer. Das Ziel nimmt 25 % mehr Schaden (wie im Stagger), ist aber nicht finisherbar |
| V44 | Wie wirken Upgrades und Cyberware auf die Werte? | Über einen Satz Modifikatoren pro Figur, alle 0 = keine Änderung: Schaden +%, Haltungsschaden +%, Bewegung +% (addiert sich mit Effekten, nie unter 0), Max-HP +, Max-RAM + (liest das RAM-System), Overdrive-Gewinn +% (Parade, Ausweichen, Kill, Finisher; nicht die 2 pro Sekunde), Krit-Chance + Prozentpunkte. Schaden-Reihenfolge nach 5.3: Basis × Ladung × Krit × Modifikator × Stagger, dann Panzerung, dann „nimmt mehr Schaden“ von Effekten; jeweils auf ganze HP gerundet (ab ,5 auf). Nahkampftreffer können nur mit Krit-Bonus kritisch sein; ohne Bonus wird nicht gewürfelt |
| V45 | Wie kommen Waffen zum Spieler? | Über eine Waffenliste (Nummer → Waffe, Name, ob der Spieler sie finden kann) und zwei Aufrufe für Händler und Beute: Nahkampfwaffe in Platz 1 oder 2, Fernkampfwaffe auf ○ (immer volles Magazin). Wird die Waffe in der Hand ersetzt, ist die neue sofort da; ein laufender Angriff der alten bricht ab. Der Spieler startet mit Katana und Pistole, Platz 2 ist leer. Bis Händler und Beute kommen, setzt das Debug-Menü die zweite Waffe; die Wahl gilt auch für den nächsten Lauf |

Debug-Menü (keine Regel): 2ND MELEE (NONE / MONO HAMMER), GUN (PISTOL / SHOTGUN), STATUS ON LOCK
wählt einen Effekt, ✕ gibt ihn dem Lock-on-Ziel (ohne Lock-on dem Spieler). HUD: unter der Leiste die
Waffe in der Hand (blinkt beim Wechsel), daneben grau die zweite, darunter die Fernkampfwaffe; laufende
Effekte des Spielers stehen unter dem Panel, der erste Effekt eines Gegners über seinen Balken.

## 22. Festlegungen aus Build 16 (Regeln für Upgrades und Cyberware), freigegeben 2026-12-22

Das Fortschritts-Modul (`docs/PROGRESSION_SPEC.md`, Abschnitt 7) liefert alle Upgrades und Implantate
als eine Struktur `PlayerMods`. Build 16 lässt jedes Feld und jedes Flag im Kampf-Kern wirken: Die
Brücke `src/progress/apply.c` überträgt alles auf die Modifikatoren des Actors (`ActorMods`, V44), die
neuen Regeln stehen in `src/combat/rules.c`. Alle Modifikatoren auf 0 = alles wie vorher (die festen
Prüfsummen in `tests/test_weapons_golden.c` sind unverändert). Tests in `tests/test_rules.c`.
Außerdem laufen die Wirkungen der Quickhacks jetzt über die Statuseffekte aus Abschnitt 21: Es gibt
nur noch **einen** Mechanismus für "Waffe blockiert", "Optik gestört" und "Overdrive gesperrt".

| ID | Frage | Entscheidung |
|---|---|---|
| V46 | Wie wirken Overdrive-Verbrauch und Blutrausch? | Der Verbrauch aus 8.2 (40 pro Sekunde) ändert sich um den Prozentwert und wird auf ganze Punkte pro Sekunde gerundet: Kühlkreislauf −20 % = 32, zweimal = 24, Phantom +25 % = 50, beides zusammen −15 % = 34. Untergrenze ×0,4 (R19). **Blutrausch**: Ein Kill, während der Killer selbst im Overdrive ist, gibt zusätzlich zu den +10 noch +10 pro Stufe. Wie alle Gewinne zählt auch dieser für den Overdrive-Gewinn-Modifikator (V44) |
| V47 | Was gilt mit Phantom (Welt 0,15) und zwei Overdrives? | Jede Figur im Overdrive bringt ihren eigenen Weltfaktor mit (normal 0,25, Phantom 0,15). Sind mehrere im Overdrive, gilt der **langsamste** Weltfaktor für den Rest der Welt und für die Projektile. Wer im Overdrive ist, läuft wie bisher mit 1,0 (8.1). Die Asymmetrie F1 bleibt unverändert: Ist der Spieler nicht im Overdrive, aber ein Gegner, läuft der Spieler mit 0,5, egal welchen Weltfaktor der Gegner mitbringt |
| V48 | Wie wirkt das Trommelmagazin? | Die Pistole bekommt +4 Schuss pro Stufe (12 → 16 → 20 → 24). Andere Fernkampfwaffen auf ○ bekommen den Bonus **anteilig** zu ihrem Magazin (Bonus × Magazin / 12, abgerundet): Schrotflinte +1 pro Stufe. Ein volles Magazin wächst sofort mit; Nachladen, Neu-Ausrüsten und das Nachladen nach 90 Frames ohne Schuss rechnen mit dem großen Magazin. Fällt der Bonus weg, wird die Munition auf das kleinere Magazin gekürzt |
| V49 | Was machen Zweiter Puls, Daten-Optik und Subdermal-Panzerung genau? | **Dash-Ladungen** gibt es schon (F4: 2, je 45 Frames): Zweiter Puls gibt +1 (3), die neue Ladung ist sofort voll, nachgeladen wird bis zum neuen Maximum. **Max-RAM** wächst wie Max-HP: die neuen Punkte sind sofort voll; fällt der Bonus weg, wird das RAM gekürzt. **RAM-Nachladen** +50 % heißt 1 RAM pro 80 statt 120 eigene Frames. **Panzerung** wird zur Panzerung in 5.3 addiert, für jeden Treffer (Nahkampf, Kugeln, Kurzschluss, Schockspur, Schockwelle), nicht für Schaden über Zeit (V40) |
| V50 | Wie funktioniert die Funkenspur (Schockspur)? | Mit dem Upgrade hinterlässt jeder Dash eine gerade Spur vom Start bis zum Ende seines Wegs. Sie brennt **40 eigene Frames** ab dem Dash-Start. Ein Gegner, dessen Körper die Spur berührt (bis 12 E Abstand), nimmt **einmal pro Dash** 8 Schaden pro Stufe (16 bei Stufe 2). Kein Haltungsschaden, kein Hitstop, kein Rückstoß, kein Krit, keine Modifikatoren; Stagger ×1,25 und Panzerung gelten. Die Spur liegt am Boden: Blocken und Parieren helfen nicht, die Unverwundbarkeit eines Dash schon, die schwebende Drohne wird nicht getroffen, das eigene Team nie. Ein neuer Dash beginnt eine neue Spur |
| V51 | Wie fliegt eine zurückgeworfene Kugel (Bullet Reflection, F2)? | Parieren und perfektes Parieren werfen die Kugel zurück, statt sie zu zerstören (V8 gilt weiter ohne das Upgrade). Sie fliegt mit ihrer Geschwindigkeit **zum Schützen** (zu seiner aktuellen Position, sonst genau zurück) und hat wieder ihre volle Reichweite. Sie gehört jetzt dem, der pariert hat: Schaden der Waffe mit seinen Modifikatoren und seiner Krit-Chance, Treffer zählen für ihn (Kill-Overdrive). Overdrive für die Parade, die Heilung (V54) und die Zählung der Drohne (V18) gelten wie bei jeder Parade. Eine zurückgeworfene Kugel kann wieder pariert und, mit dem Upgrade, wieder zurückgeworfen werden. Darstellung: pink statt gelb/rot |
| V52 | Wie wirkt die Schockwelle (Bodenbrecher)? | Ein **voll geladener** schwerer Angriff (Katana: 40 Frames geladen; Hammer: Stufe 3) sendet im ersten aktiven Frame eine Welle rundum: jeder Gegner bis **72 E**, den die Klinge in diesem Frame nicht schon trifft, nimmt **12 Schaden und 25 Haltung** und wird 16 E weggestoßen. Wer von der Welle getroffen wurde, wird von dieser Klinge nicht mehr getroffen (nie doppelt). Bodeneffekt wie V50: nicht blockbar, Dash-Unverwundbarkeit hilft, schwebende Drohne nicht; Unterbrechen und Superrüstung nach 5.2; kein Hitstop, kein Krit, keine Modifikatoren. Nur der schwere Angriff aus dem Stand (der aus der Combo lädt nicht) |
| V53 | Was ist eine Schwachstelle in der Graubox (GDD 5.3, Schwachstellen-Optik)? | Zwei Stellen: der **Rücken** (der Treffer kommt von außerhalb des 180°-Bogens vor dem Ziel; bei Kugeln zählt die Flugrichtung) und jede Figur **im Anlauf** eines Angriffs oder Schusses (inklusive Laserphase) – das Zeitfenster, das man ohnehin bestrafen soll. Nahkampftreffer und Kugeln einer Figur mit der Optik sind dort **immer kritisch (×1,5)**; im Nahkampf wird dafür nicht gewürfelt. Schockspur, Schockwelle, Kurzschluss und Schaden über Zeit kritten nie. Anzeige nur mit der Optik: ein gelber Punkt am Rücken jedes Gegners, groß und hell, solange er im Anlauf ist |
| V54 | Parier-Fenster (Reflex-Tuner) und Blutspiegel genau? | Der Bonus verschiebt **beide Enden**: perfekt 1–(4+n), Parieren bis (10+n), Blocken ab (11+n); auch die Fehlparade beim Loslassen kommt erst in Frame 10+n. Gilt für Nahkampf und Kugeln. Höchstens +2 (R19). **Blutspiegel**: Jede perfekte Parade (Nahkampf oder Kugel) heilt 5 HP pro Stufe, höchstens bis Max-HP; eine normale Parade heilt nicht. Ereignis `EV_HEAL` für Ton und Anzeige |
| V55 | Wie funktioniert die Scythe-Armklinge (Cyberware 1)? | **Steuerkreuz ←** ist laut 3.1 Cyberware 1 und frei: Die Hack-Auswahl (V24) benutzt ← nur, solange ↑ gehalten wird; dann wählt ← den Hack und löst keine Armklinge aus. → bleibt für Cyberware 2 reserviert. Armklinge: Ausfallschritt mit **Anlauf 6, Aktiv 4, Erholung 18**, 14 Schaden, 20 Haltung, 40 E nach vorn, Reichweite 36 E / 90°, Hitstop 4, Rückstoß 8, Dash/Guard ab Erholung 8. **Abklingzeit 90 eigene Frames** ab Beginn, kein RAM. Startet, wo auch ein Schuss starten darf (Stand, Erholung eines Nahkampfangriffs ab seinem Abbruch-Frame), mit der niedrigsten Priorität aus 3.2 (Cyberware). Treffer-Magnetismus wie bei Angriffen, parierbar, keine Superrüstung. Ohne das Implantat tut ← nichts |
| V56 | "Optik gestört": Bleibt der Treffer-Magnetismus (V41) oder nicht (V30)? | Er fällt weg, wie in V30 und Abschnitt 7 ("Lock-on **und Zielhilfe** aus"): Der Statuseffekt schaltet Lock-on, die Zielhilfe der Schüsse **und** den 30°-Magnetismus der Nahkampfangriffe ab, egal ob er von einem Hack oder einer anderen Quelle kommt. Der Satz in V41 "Die 30°-Hilfe der Nahkampfangriffe bleibt" entfällt |
| V57 | Wie laufen die Hack-Wirkungen über die Statuseffekte? | "Waffe blockieren" gibt **Waffe blockiert** (240), "Optik stören" gibt **Optik gestört** (180), "Overdrive unterbrechen" gibt den neuen Statuseffekt **Overdrive gesperrt** ("NO OD", 300 eigene Frames, Erneuern, kein Overdrive einschaltbar). Die eigenen Zähler im Actor entfallen. Die Dauer zählt ab dem Schritt nach dem Upload-Ende, genau wie bisher (Waffe in Frame 241 wieder frei, Optik nach 180, Overdrive nach 300). Die Effekte erscheinen dadurch in der Effekt-Anzeige und folgen V42 (höchstens 4 Effekte; ein fünfter kann einen Hack-Effekt verdrängen) |
| V58 | Wie wirkt die Datenernte? | Der Finisher gibt 2 + 2 pro Stufe RAM, höchstens bis zum RAM-Maximum. Weil der Finisher eine Spieleraktion bleibt (V2), wirkt das Upgrade nur beim Spieler |
| V59 | Was passiert mit unsinnigen oder fehlenden Werten? | Die Brücke setzt die Grenzen aus R19 noch einmal durch (Schaden und Haltung höchstens ×2, Laufen ×0,8–1,3, Verbrauch mindestens ×0,4, Krit höchstens +50, Max-HP höchstens +100, Parier-Fenster höchstens +2); negative Zuschläge werden 0. Ein Faktor 0 heißt "nicht gesetzt" (×1,0), Weltfaktor 0 heißt 0,25. Ist ein Flag gesetzt, aber sein Wert 0, gilt der Wert einer Stufe (Heilung 5, Spur 8) |
| V60 | Gelten die Regeln auch für Gegner? | Ja, ohne Ausnahme außer dem Finisher (V2): Jede Regel liest nur die Modifikatoren der Figur. Ein Gegner mit Panzerung, Schwachstellen-Optik, Bullet Reflection, Funkenspur, Phantom oder Armklinge (wenn seine KI ← drückt) spielt nach denselben Zahlen. Im Prototyp tragen Gegner noch keine Modifikatoren; das ist ein Werkzeug für Eliten und Bosse in Phase 3 |

Debug-Menü (keine Regel): **UPGRADE RULES** schaltet die Regeln beim Spieler ein: OFF, PARRY HEAL,
SHOCK TRAIL, BULLET REFLECT, HEAVY WAVE, WEAK SPOTS, ARM BLADE oder ALL. Andere Modifikatoren bleiben;
die Wahl gilt auch für den nächsten Lauf. Darstellung (Graubox): Schockspur als hellblaue, flackernde
Linie am Boden, Schockwelle als gelber Ring, der auf 72 E wächst, zurückgeworfene Kugeln pink,
Armklinge als zwei pinke Klingen aus den Unterarmen, Schwachstellen als gelber Punkt am Rücken.

## 23. Festlegungen aus Build 20 (Spieltest des Nutzers), Auftrag Nutzer 2026-12-23, umgesetzt

Der Nutzer hat gespielt und sagt: Die Drohnen sind zu stark (zu kleine Trefferfläche, zu schnell),
Dauerfeuern durch Hämmern auf ○ tut am Finger weh, es kommen zu viele Drohnen, ein Schwarm wäre gut,
aber mit gemeinsamer Trefferfläche. Code: `src/combat/combat.c` (`combat_make_drone`,
`combat_make_swarm`, `combat_swarm_drones`, Dauerfeuer in `decide`), `src/combat/ai.c` (Schwarm-KI),
`src/game/game.c` (Erscheinen, Debug-Menü). Tests in `tests/test_feedback.c`.

| ID | Frage | Entscheidung |
|---|---|---|
| V61 | Wie groß ist die Trefferfläche der Drohne? | Neues Actor-Feld `hurt`: so viele E kommen zu **jeder** Reichweite gegen diese Figur dazu. Drohne: **10 E**. Die Katana-Leichte (34 E) trifft sie damit bis 44 E, Kugeln bis 8 + 3 + 10 = 21 E neben ihrer Mitte (vorher 11 E). Gilt auch für Funkenspur (V50) und Schockwelle (V52). Andere Figuren haben 0: alles wie vorher. Auftrag Nutzer 2026-12-23, umgesetzt. |
| V62 | Wie schnell ist die Drohne? | **−40 %** Laufen (über `move_pct`, V44): 1,08 statt 1,8 E pro Frame, beim seitlichen Ausweichen entsprechend langsamer. Der Schuss-Takt (90 Frames, V16) bleibt. So kann man sie einholen und lesen. Auftrag Nutzer 2026-12-23, umgesetzt. |
| V63 | Wann trifft die Klinge die Drohne? | Sie fliegt jetzt **während des ganzen Schusses tief** (auch in der Laserphase, also 53 Frames) und wie bisher 45 Frames nach dem Schuss: von 90 Frames im Takt ist sie 79 tief (vorher 45). Die rote Laserlinie ist das Zeichen "jetzt zuschlagen". Dazu reicht ein **schwerer Angriff** (schwer und schwer aus der Combo) immer nach oben und trifft sie auch hoch. Leichte Angriffe, Funkenspur und Schockwelle gehen unter einer hohen Drohne weiter durch. Kugeln treffen immer. Auftrag Nutzer 2026-12-23, umgesetzt. |
| V64 | Wie funktioniert Dauerfeuer? | ○ **halten** schießt von selbst weiter, im eigenen Takt der Waffe: Pistole alle **13 Frames** (4,6 Schuss pro Sekunde), Schrotflinte alle **29 Frames** (Pumpe). Das ist genau der schnellste Takt beim Tippen. Regel: Ein ○-Druck setzt den "Abzug"; solange ○ gehalten bleibt, startet im Stand der nächste Schuss von selbst. Loslassen beendet es. Tippen bleibt genau wie vorher (ein kurzer Druck = ein Schuss). Leeres Magazin: es lädt **einmal** nach (wie immer automatisch beim letzten Schuss), danach schießt der gehaltene Abzug weiter. Ein Druck während des Nachladens, gehalten, schießt, sobald die Waffe bereit ist. Weben aus einem leichten Angriff (V9) braucht weiter einen Druck. Gilt für alle Figuren; die KI drückt nur einen Frame lang, für sie ändert sich nichts. Auftrag Nutzer 2026-12-23, umgesetzt. |
| V65 | Was ist der Drohnenschwarm? | Ein neuer Gegner `AI_SWARM` (in `AiKind` nach `AI_RAZOR`). Er ist **ein** Kampf-Actor mit **einer großen gemeinsamen Trefferfläche** (`hurt` **20 E**: die Katana-Leichte trifft bis 54 E, Kugeln bis 31 E neben der Mitte). Gezeichnet werden bis zu 5 kleine Drohnen, die 16 E um die Mitte kreisen. **70 HP** (Drohne 30), keine Haltung, Maschine (Kurzschluss doppelt, V28). Er schwebt **nicht** hoch: jede Klinge erreicht ihn. Laufen −50 % (0,9 E pro Frame). Auftrag Nutzer 2026-12-23, umgesetzt. |
| V66 | Wie kämpft der Schwarm? | Wie die Drohne (Laser 30 Frames, ein Schuss, Schaden 6, Kugel 5 E pro Frame, 120–180 E Abstand, kein Dash, Reaktion 12), aber **langsamer: ein Schuss alle 150 Frames** (Drohne 90). Er teilt sich die 2 Schuss-Marken. **3** parierte Kugeln staggern ihn (Drohne 2). Auftrag Nutzer 2026-12-23, umgesetzt. |
| V67 | Woran sieht man seinen Schaden? | Die Zahl der gezeichneten Drohnen folgt den HP, aufgerundet: 5 bei 81–100 %, 4 bei 61–80 %, 3 bei 41–60 %, 2 bei 21–40 %, 1 bei 1–20 %. Grafik: Sprite-Satz `drone_mini_*` (oder `enemy_drone_mini_*`) mit den Animationsnamen der Drohne, sonst die normale Drohne in halber Größe; Graubox: kleine stahlfarbene Kästchen mit rotem Auge. Mit HITBOXES im Debug-Menü zeigt ein zweiter Ring die Trefferfläche von Drohne und Schwarm. Auftrag Nutzer 2026-12-23, umgesetzt. |
| V68 | Wie groß ist der Schwarm, wie bewegt er sich? | Spieltest Nutzer 2026-12-23: „zu klein, gleich groß wie normale Drohnen, können sich auch gerne bewegen“. Die Drohnen sind jetzt **normal groß** (Sprite-Satz der Drohne, `drone_mini_*` wird nicht mehr benutzt). Jede Drohne bewegt sich **eigen**: der Ring dreht sich langsam und atmet (22 ± 4 E), jede Drohne schwankt dazu in Winkel und Lage, Höhe 2–8 E; jeder Schwarm hat seinen eigenen Takt. Höchstens **32 E** von der Mitte (`CB_SWARM_SPREAD`). Damit ein Treffer auf eine sichtbare Drohne immer zählt, wächst die gemeinsame Trefferfläche von 20 auf **30 E**. Der Schwarm läuft wie eine Drohne (−40 %, 1,08 E pro Frame; vorher −50 %). Ersetzt die Größen aus V65 und V67. Auftrag Nutzer 2026-12-23, umgesetzt (Build 20b). |

Debug-Menü (keine Regel): **SPAWN ENEMY** hat als fünften Eintrag **SWARM**.

## 24. Festlegungen aus Build 21 (Boss: Anführer der Chrome Jackals), Auftrag Nutzer 2026-12-23, umgesetzt

Der Nutzer will den Boss aus ROADMAP Phase 3: den Gang-Anführer mit 2–3 Phasen. Der Boss ist ein
neuer Gegner `AI_BOSS` (in `AiKind` nach `AI_SWARM`) und benutzt dasselbe System wie alle: ein
Actor, Movesets mit Frame-Daten, Intents. Code: `src/combat/movesets.c` (`g_boss_p1`, `g_boss_p2`,
`g_boss_p3`, `g_boss_cannon`), `src/combat/combat.c` (`AF_LUNGE`, `hp_floor`, `finisher_pct`),
`src/combat/hack.c` (`hack_resist`), `src/combat/ai.c` (`step_boss`), `src/game/boss.c` (Phasen,
Brüllen, Bande), Zeichnen in `anim.c`, `draw_sprites.c`, `draw.c`, `hud_art.c`. Tests in
`tests/test_boss.c` und `tests/test_run_gate.c`. Der Ablauf im Run steht in RUN_SPEC 14.

| ID | Frage | Entscheidung |
|---|---|---|
| V69 | Wer ist der Boss, welche Werte hat er? | **JACKAL KING**, Anführer der Chrome Jackals (Grafik `boss_p1/p2/p3_*`, ASSETS 5.3). **1500 HP** (am Ausgang ×3,0 nach R77, also 4500), Haltung **180**, Stagger **60** Frames, Trefferfläche +8 E (großer Körper, Regel V61). Drei Phasen nach HP: Phase 1 bis **66 %**, Phase 2 bis **33 %**, Phase 3 bis 0. Er weicht nie aus (kein Dash) und hat kein Overdrive. Auftrag Nutzer 2026-12-23, umgesetzt. |
| V70 | Wie funktioniert ein Ansturm? | Neue Angriffs-Eigenschaft **`AF_LUNGE`**: Die Figur steht während der ganzen Ausholzeit still und legt ihre Schrittweite erst in den aktiven Frames zurück (sonst gleitet sie schon beim Ausholen). Der Ansturm des Bosses: 150 E in 14 (Phase 3: 12) aktiven Frames. Ausweichen zur Seite oder durch die Unverwundbarkeit des Dash. Auftrag Nutzer 2026-12-23, umgesetzt. |
| V71 | Kann man eine Phase überspringen? Was macht der Finisher? | Nein. Neues Actor-Feld **`hp_floor`**: Kein Schaden bringt die HP unter die Grenze der laufenden Phase; überschüssiger Schaden verfällt. In der letzten Phase gibt es keine Grenze. Der Finisher geht wie immer nur gegen eine gestaggerte Figur. Neues Feld **`finisher_pct`**: Am Boss nimmt er **3 %** der HP (Regel 5.5 sonst: 40 %, Elite 20 %); er tötet nie sofort. Mit 20 % war der Kampf ein reiner Parieren-Stagger-Finisher-Kreis (Bot: 58 % des Schadens aus Finishern). Auftrag Nutzer 2026-12-23, umgesetzt. |
| V72 | Was tut er in jeder Phase? | KI `step_boss` mit einer Tabelle je Phase, Reaktion **14** Frames, entscheidet alle 10 Frames. Er hält immer eine der 2 Nahkampf-Marken (seine Leute teilen sich die andere). **Phase 1 (Mantel):** Hackmesser-Kette aus 2–3 Schlägen (weiß), aus 70–170 E Abstand mit 40 % ein **Schulter-Ansturm** (rot, V70), höchstens alle 200 Frames. **Phase 2 (Mantel ab):** Kette aus 1–2 Schlägen, nah mit 35 % ein **Sprung-Schlag mit Schockring** (rot, 360°, 72 E), aus 90–260 E mit 50 % eine **Salve der Armkanone** (V73), höchstens alle 300 Frames. **Phase 3 (Overdrive):** 30 % schneller zu Fuß, kürzere Erholung, Kette aus 2–3 Schlägen, die mit 40 % in einen **Dreh-Schlag** (rot, 360°, 64 E) aus der Kette endet, dazu Ansturm und Salve. In Phase 2 und 3 **bleibt er hinter seiner Bande** (120–180 E), solange einer seiner Leute lebt, und schießt; kommt man ihm nah, schlägt er zu. Nach jedem Angriff wartet er (Phase 1: 50–90, Phase 2: 40–70, Phase 3: 24–44 Frames). Auftrag Nutzer 2026-12-23, umgesetzt. |
| V73 | Wie schießt die Armkanone? | Laserlinie **36 Frames** (Signal ≥ 30), dann **3 Schüsse** im Abstand von 10 Frames, jeder ein **Fächer aus 3 Kugeln** über 20°; Schaden 7, Haltung 6, 5 E pro Frame. Parieren geht wie bei jeder Kugel (V8); ein Schritt zur Seite lässt den Fächer vorbeifliegen. Auftrag Nutzer 2026-12-23, umgesetzt. |
| V74 | Was passiert beim Phasenwechsel? | Erreicht er die Grenze seiner Phase: Moveset, Waffe und Tempo der neuen Phase, volle Haltung, dann **Brüllen**: **60 Frames** (in seiner eigenen Zeit) steht er still und ist **unverwundbar** (Klinge und Kugeln gehen durch). Banner **„PHASE 2“** bzw. **„PHASE 3: OVERDRIVE“**, Ton `SFX_BOSS_ROAR` am Anfang, `SFX_BOSS_PHASE` am Ende; dann kommen seine Leute (V76). Gezeichnet: die Animation `phase` der neuen Phase und ein pinker Puls. Beim Erscheinen zeigt das Banner seinen Namen. Auftrag Nutzer 2026-12-23, umgesetzt. |
| V75 | Kann man ihn hacken? | Ja, aber jeder Quickhack wirkt **halb** (neues Actor-Feld `hack_resist`, Boss 50 %): Kurzschluss 10 statt 20 Schaden und halbe Haltung, „Waffe blockieren“, „Optik stören“ und „Overdrive unterbrechen“ laufen halb so lange. Waffe blockieren in Phase 2 und 3 stoppt also auch seine Salve für 2 Sekunden. Auftrag Nutzer 2026-12-23, umgesetzt. |
| V76 | Wann kommen seine Leute? | Phase 1: er kämpft allein. Zu Beginn von Phase 2 und Phase 3 (nach dem Brüllen) ruft er **3 Street Punks** von den Seiten des Raums. Sind weniger als 3 übrig, ruft er nach **150 Frames 2** neue, bis es in dieser Phase **14** waren; danach kämpft er wieder allein. Höchstens 4 seiner Leute leben gleichzeitig. Sie haben normale HP (keine Stufen-HP): Futter, das Overdrive und Heilung bringt. **Fällt der Boss, fliehen alle seine Leute** (sie verschwinden, ohne Beute). Auftrag Nutzer 2026-12-23, umgesetzt. |
| V77 | Wie sieht man ihn? | Die Grafik wird je Phase gewählt: `boss_p1_*`, `boss_p2_*`, `boss_p3_*`; fehlt ein Name in der Phase, nimmt sie den aus Phase 1 (`AnimCtx.phase`). Das Brüllen spielt `phase` (8 Bilder über 60 Frames, `AK_PHASE`). Ohne Grafik: Graubox, großer Körper mit Irokese, Kanonenarm links, Hackmesser rechts; Phase 1 schwarzer Mantel mit orangem Rand, Phase 2 Chrom, Phase 3 pinke Nähte und pinkes Leuchten. **Rote Bodenfläche** (Signal 9) für alle roten 360°-Angriffe: die ganze Fläche glüht, der Rand füllt sich bis zum Treffer. **Boss-Leiste** oben in der Mitte im HUD-Stil (Rahmen, Rinne, `font_main`): Name, HP, weiße Striche bei 66 % und 33 %, drei Phasen-Punkte; beim Brüllen blinkt sie weiß, in Phase 3 ist sie pink. Ohne Font: eine einfache Leiste mit Name. Auftrag Nutzer 2026-12-23, umgesetzt. |

Frame-Daten (alle Signale nach Abschnitt 9: weiß ≥ 14, rot ≥ 24, rote Fläche ≥ 40, Laser ≥ 30):

| Phase | Angriff | Anlauf | aktiv | Erholung | Schaden | Haltung | Reichweite | Winkel | Signal |
|---|---|---|---|---|---|---|---|---|---|
| 1 | Hackmesser 1 / 2 / 3 | 18 / 16 / 22 | 4 / 4 / 5 | 22 / 24 / 32 | 12 / 12 / 18 | 18 / 18 / 30 | 42 / 42 / 46 | 120 / 120 / 150 | weiß |
| 1 | Schulter-Ansturm (schwer) | 30 | 14 | 40 | 22 | 40 | 30, Schritt 150 | 100 | rot, Superrüstung |
| 2 | Hackmesser 1 / 2 | 16 / 14 | 4 / 4 | 22 / 24 | 13 / 13 | 20 / 20 | 42 | 120 | weiß |
| 2 | Sprung-Schlag mit Schockring (schwer) | 40 | 6 | 44 | 24 | 40 | 72 | 360 | rote Fläche, Superrüstung |
| 3 | Hackmesser 1 / 2 / 3 | 14 / 14 / 16 | 4 / 4 / 5 | 16 / 16 / 24 | 14 / 14 / 20 | 20 / 20 / 32 | 44 / 44 / 48 | 130 / 130 / 160 | weiß |
| 3 | Ansturm (schwer) | 24 | 12 | 30 | 22 | 40 | 30, Schritt 150 | 100 | rot, Superrüstung |
| 3 | Dreh-Schlag (schwer aus der Kette) | 40 | 8 | 36 | 26 | 45 | 64 | 360 | rote Fläche, Superrüstung |
| 2, 3 | Armkanone | Laser 36 + 3 | 3 × 3 Kugeln, Abstand 10 | 30 | 7 je Kugel | 6 | 320 | Fächer 20° | Laser |

Debug-Menü (keine Regel): **SPAWN ENEMY** hat als sechsten Eintrag **BOSS**.

## 25. Festlegungen aus Build 24 (Miniboss „Enforcer“), Auftrag Nutzer 2026-12-24 (Roadmap), umgesetzt

Der Nutzer will den Miniboss aus ROADMAP Phase 3 („Enforcer“, Grafik `miniboss_*` aus ASSETS 5.3). Er
ist ein neuer Gegner `AI_ENFORCER` (in `AiKind` nach `AI_BOSS`) und benutzt dasselbe System wie alle.
Wo er im Run steht und was er bringt, steht in RUN_SPEC 17 (R101–R105). Code: `src/combat/movesets.c`
(`g_enforcer`), `src/combat/ai.c` (`step_boss` für beide), `src/game/boss.c` (`miniboss_setup`,
`miniboss_active`, Leiste), Zahlen in `data/enemies.json` (`enforcer`), Zeichnen in `anim.c`,
`draw_sprites.c`, `draw.c`, `hud_art.c`. Tests in `tests/test_enforcer.c` und `tests/test_run_gate.c`.

| ID | Frage | Entscheidung |
|---|---|---|
| V78 | Wer ist er, welche Werte hat er? | **ENFORCER**, ein massiger Schläger der Chrome Jackals mit Chrom-Arm (ASSETS 5.3). **400 HP** (im Elite-Raum mit den HP der Stufe, R102: ×2,0 oder ×2,5), Haltung **120**, Reaktion **16** Frames, Trefferfläche **+6 E** (großer Körper, Regel V61). **Eine Phase**: keine HP-Grenze, kein Brüllen, keine Bande, kein Overdrive, keine Waffe, kein Dash. Auftrag Nutzer 2026-12-24 (Roadmap), umgesetzt. |
| V79 | Welche Angriffe hat er? | Ein Moveset `g_enforcer`: **Kombo** aus 2 Schlägen (Überkopf-Faust, Rückhand), **weiß** und parierbar. **Schulter-Ansturm** (schwer): **rot**, Superrüstung, `AF_LUNGE` (V70): steht 30 Frames still, dann 140 E in 14 Frames. **Bodenschlag mit Schockring** (schwer aus der Kombo): **rote Fläche** 360°, 64 E, Superrüstung, 42 Frames Anlauf. Alle Signale halten Abschnitt 9 ein (weiß ≥ 14, rot ≥ 24, rote Fläche ≥ 40). Frame-Daten in der Tabelle unten. Auftrag Nutzer 2026-12-24 (Roadmap), umgesetzt. |
| V80 | Wie kämpft er? | Die KI des Bosses (`step_boss`, V72) mit **einer** Zeile `enforcer.phases[0]`: Er hält immer eine der 2 Nahkampf-Marken (seine Begleiter teilen sich die andere). Nah (38 E) eine Kette aus **1–2** Schlägen, die mit **50 %** im Bodenschlag endet; aus **80–180 E** mit **45 %** der Ansturm, höchstens alle **240** eigenen Frames, der erste nicht vor 60 Frames. Danach wartet er **40–80** Frames und hält dabei 50–85 E Abstand. Er läuft **15 %** langsamer als normal. Auftrag Nutzer 2026-12-24 (Roadmap), umgesetzt. |
| V81 | Haltung, Stagger und Finisher? | Bricht seine Haltung (120), steht er **60 Frames** gestaggert (wie der Boss, V69). Der Finisher geht wie immer nur gegen eine gestaggerte Figur und nimmt **10 %** seiner HP (`finisher_pct`, V71; Elite sonst 20 %, Boss 3 %); er tötet nie sofort (`elite`). Superrüstung bei Ansturm und Bodenschlag (gelber Rand, Abschnitt 5): Treffer im Anlauf brechen sie nicht ab, der Haltungsschaden ist dort halbiert. Auftrag Nutzer 2026-12-24 (Roadmap), umgesetzt. |
| V82 | Kann man ihn hacken? | Ja, jeder Quickhack wirkt **halb** (`hack_resist` 50, wie der Boss, V75): Kurzschluss 10 statt 20 Schaden und halbe Haltung, Statuseffekte laufen halb so lange. Auftrag Nutzer 2026-12-24 (Roadmap), umgesetzt. |
| V83 | Wie sieht und hört man ihn? | Grafik `miniboss_*` in 128 × 128 wie der Boss: `idle`, `walk`, die Kombo spielt **`attack_a`** (Überkopf-Schlag), der Ansturm **`attack_b`**, der Bodenschlag **`attack_c`** (dafür hat der schwere Angriff aus der Kombo einen eigenen Animations-Schlüssel `AK_HEAVY_COMBO`, der ohne eigene Grafik wie der schwere Angriff aussieht); `hit`, `stagger`, `death`. Ohne Grafik: Graubox, breiter Körper in braunem Leder, grauer Flat-Top, Chrom-Arm rechts, rotes Cyber-Auge. Die **rote Bodenfläche** (Signal 9) zeichnet sich wie beim Boss von selbst. Beim Erscheinen: Banner **„ENFORCER“** und `SFX_BOSS_ROAR`; beim Fall Banner **„ENFORCER DOWN“** und `SFX_BOSS_PHASE`. Solange er lebt, zeigt die **Boss-Leiste** oben in der Mitte seinen Namen und seine HP, ohne Phasen-Punkte und Striche; die Anzeige „WAVE x/y“ weicht ihr. Debug-Menü (keine Regel): **SPAWN ENEMY** hat als siebten Eintrag **ENFORCER**. Auftrag Nutzer 2026-12-24 (Roadmap), umgesetzt. |
| V84 | Wie lang ist der Kampf? | Ein Miniboss-Kampf, kein zweiter Bosskampf: im Gate-Test im Mittel **10–90 Bot-Sekunden** (gemessen 37 s Nahkampf, 41 s Fernkampf, mit den Begleitern seiner Welle), beim Menschen also etwa 1–1,5 Minuten. Auftrag Nutzer 2026-12-24 (Roadmap), umgesetzt. |

Frame-Daten (Signale nach Abschnitt 9):

| Angriff | Anlauf | aktiv | Erholung | Schaden | Haltung | Reichweite | Winkel | Signal |
|---|---|---|---|---|---|---|---|---|
| Kombo 1 / 2 | 18 / 16 | 4 / 4 | 24 / 30 | 12 / 14 | 18 / 22 | 40 | 120 / 140 | weiß |
| Schulter-Ansturm (schwer) | 30 | 14 | 44 | 20 | 40 | 30, Schritt 140 | 100 | rot, Superrüstung |
| Bodenschlag mit Schockring (schwer aus der Kombo) | 42 | 6 | 46 | 22 | 40 | 64 | 360 | rote Fläche, Superrüstung |
