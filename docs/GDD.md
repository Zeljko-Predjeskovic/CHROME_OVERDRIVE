# CHROME//OVERDRIVE – Game Design Document

**Version 0.3** · 2026-12-22 · Status: Plattform und Technik entschieden (PSP, pspdev), Combat-Spezifikation offen

Markierungen in diesem Dokument:

- **[B]** bestätigt (steht so im Master-Prompt, wird nicht eigenmächtig geändert)
- **[V]** Vorschlag (von Claude, muss von dir bestätigt oder verworfen werden)
- **[O]** offene Entscheidung (blockiert Arbeit, siehe Abschnitt 3)

## Versionsverlauf

| Version | Datum | Änderung |
|---|---|---|
| 0.1 | 2026-12-22 | Erste Fassung: Analyse, Risiken, offene Entscheidungen, Vorschläge zum Combat |
| 0.2 | 2026-12-22 | Entscheidungen O1–O4: PSP mit pspdev (C11), 3D-Welt + Pixel-Sprites, PSP-Tasten, allein + Claude. Neuer Abschnitt 6 (PSP-Rahmen), Steuerung 5.7 neu |
| 0.3 | 2026-12-22 | Verweis auf COMBAT_SPEC.md 1.0 (Entwurf); die Spezifikation gilt bei abweichenden Kampfwerten |

---

## 1. Kurzfassung [B]

Isometrisches 2.5D Cyberpunk-Action-Roguelike, Singleplayer. Drei Säulen: **COMBAT** (schnell, präzise,
Nahkampf + Fernkampf + Hacking + Cyberware + Overdrive), **CHROME** (Implantat-Builds mit begrenzter
Kapazität), **CITY** (fünf vertikale Stadtebenen, modulare handgebaute Bereiche, pro Run anders verbunden).
Kern-Alleinstellungsmerkmal: Gegner nutzen dieselben Kampfsysteme wie der Spieler, inklusive Overdrive.

## 2. Analyse

### 2.1 Was stark ist

- **Klare Säulen** und ein klarer Kern (Combat zuerst). Das ist die richtige Priorität.
- **Ein gemeinsames Kampfsystem für Spieler und Gegner.** Spart langfristig Arbeit, macht Gegner lesbar
  ("der kann parieren, weil ich es auch kann") und ermöglicht Overdrive-Duelle. Das ist das stärkste
  Alleinstellungsmerkmal und sollte von Anfang an die Architektur bestimmen.
- **Overdrive als zentrale Ressource**, die durch gutes Spielen (Parieren, perfektes Ausweichen, Kills)
  zurückkommt: belohnt Können statt Grinden.
- **MVP-Denken** ist schon eingebaut.

### 2.2 Risiken (ehrlich bewertet)

| # | Risiko | Warum | Vorschlag |
|---|---|---|---|
| R1 | **Umfang** | 5 Ebenen, 5 Fraktionen, ~20 Waffentypen, 7 Implantat-Slots, Skilltree, Shops, Hub, Bosse mit 3 Phasen. Für ein kleines Team sind das mehrere Jahre. | Vertical Slice hart begrenzen (Abschnitt 6). Inhalte erst nach bewiesenem Kampfgefühl. |
| R2 | **Animationsaufwand der Pixel-Art** | Isometrisch heißt mehrere Blickrichtungen. 8 Richtungen × jede Waffe × leicht/schwer/Combo × jeder Gegner explodiert. | [V] 3D-Modelle zu Pixel-Art rendern (wie Dead Cells) **oder** modulare Sprites (Körper + Waffe getrennt) mit 5 gezeichneten Richtungen und Spiegelung. Siehe [O2]. |
| R3 | **Zu viele Ressourcen** | HP, RAM, Overdrive, Munition, Cooldowns, Nachladen, Cyberware-Kapazität, dazu optional Hitze/Überlastung. Im schnellen Kampf kann der Spieler höchstens 2–3 Leisten lesen. | [V] Im Kampf sichtbar: HP, RAM, Overdrive. Munition nur am Waffensymbol. Überlastung erst nach dem Vertical Slice entscheiden. |
| R4 | **Zu viele Verteidigungsaktionen** | Blocken, Parieren, perfektes Parieren, Dash, Dodge, perfektes Ausweichen: sechs Begriffe, mindestens drei Tasten. | [V] Eine Taste "Guard": halten = blocken, im richtigen Moment drücken = parieren. Eine Taste "Dash": Dash und Ausweichen sind dasselbe, im richtigen Moment = perfektes Ausweichen. Zwei Tasten, vier Ergebnisse. |
| R5 | **Overdrive gegen Overdrive** | Wenn Zeit global verlangsamt wird (`time_scale`), können zwei Figuren nicht unterschiedlich schnell sein. | [V] **Zeit pro Figur** von Tag 1: jede Figur hat ihren eigenen Zeitfaktor, die Welt einen eigenen. Muss im allerersten Prototyp stehen, nachträglich ist es sehr teuer. |
| R6 | **Lesbarkeit im isometrischen Raum** | Dächer, Gebäude und Ebenen verdecken Figuren; Regen, Neon und Nachbilder konkurrieren mit Angriffssignalen. | [V] Feste Warnfarben (Abschnitt 5.6), Ausblenden von Wänden vor dem Spieler, Effektbudget pro Bildschirm. |
| R7 | **Begriffe aus Cyberpunk 2077 / Cyberpunk RED** | "Sandevistan", "Mantis Blades", "Monowire", "Netrunner", "Ripperdoc", "Berserk" sind dort feste Namen. Das widerspricht der eigenen Identität und kann rechtlich heikel werden. | [V] Eigene Namen (Abschnitt 5.8). Die Mechanik darf inspiriert sein, die Namen nicht. |
| R8 | **Steuerung** | Leicht, schwer, schießen, Dash, Guard, Overdrive, Quickhack, 2–3 Fähigkeiten, Waffenwechsel, Interagieren, Zielen: ~12 Eingaben. | [V] Belegung erst festlegen, wenn [O3] entschieden ist; Belegung pro Gamepad und Maus/Tastatur siehe 5.7. |
| R9 | **Echte 3D-Umgebung mit Pixel-Art** | Der Stil der Konzeptbilder (Licht, Regenreflexe, Tiefe) entsteht am leichtesten mit einer 3D-Szene, die in niedriger Auflösung gerendert wird. Das ist eine Grundsatzentscheidung für Pipeline und Engine. | Siehe [O2] und [O1]. |

### 2.3 Widersprüche und Lücken

- **Konzernname:** Die Konzeptbilder zeigen "KAZE CORP." und "KAZEYA INDUSTRIES", der Text nennt nur
  AEGIS SECURITY. [O] Welcher Konzern steht an der Spitze, und ist Aegis dessen Sicherheitsfirma?
- **Waffentasten:** Bild 1 zeigt Q/E/F, Bild 2 zeigt 1/2/3/Q. [O] Siehe [O3].
- **Bild 1 zeigt "HP 240", Bild 2 "HP 200"**: unwichtig, aber Zahlenbereiche (HP, Schaden) sollten früh
  festgelegt werden, damit Balancing-Tabellen konsistent sind.
- **Doppelsprung** in einem isometrischen Spiel: Sprünge sind in isometrischer Sicht schwer lesbar
  (Höhe und Tiefe sehen gleich aus). [V] Keine freien Sprünge; Höhenwechsel über Leitern, Aufzüge,
  Dash über Lücken an markierten Stellen.
- **Story:** Wer ist die Spielfigur, warum steigt sie auf, warum kehrt sie nach dem Tod zurück?
  Für ein Roguelike braucht der Tod eine Erklärung in der Welt. [O] (nicht blockierend für den Prototyp)

## 3. Offene Entscheidungen

Entschieden am 2026-12-22 (v0.2):

| ID | Frage | Entscheidung |
|---|---|---|
| O1 | Engine | **[B] Keine Engine: eigener C11-Code mit pspdev/PSPSDK.** Godot und Unity laufen nicht auf der PSP (es gibt keinen PSP-Export; beide brauchen ein Vielfaches von 32–64 MB RAM und moderne Grafik-APIs). |
| O2 | Grafik-Pipeline | **[B] 3D-Welt + Pixel-Sprites**: Umgebung als 3D-Geometrie über die GE der PSP, Pixel-Texturen ohne Filter, Figuren als Sprite-Billboards. |
| O3 | Plattform und Eingabe | **[B] PSP** (Testgerät PSP-3000 mit ARK CFW). Steuerung siehe 5.7. |
| O4 | Team | **[B] Allein + Claude.** Grafik zuerst als Platzhalter (im Code erzeugt), echte Pixel-Art schrittweise. Umfang des Vertical Slice entsprechend kleiner (siehe Roadmap). |

Nicht blockierend (bis zum Vertical Slice):

| ID | Frage |
|---|---|
| O5 | Spielfigur und Story-Rahmen (warum Tod = Rückkehr) |
| O6 | Konzernname (Kaze Corp / Kazeya Industries / Aegis) |
| O7 | Überlastungssystem ja oder nein |
| O8 | Ein Charakter oder mehrere spielbare Figuren |
| O9 | Länge eines Runs (Ziel: 30–45 min für einen vollständigen Run?) |
| O10 | Eigene Begriffe für Overdrive-Implantate, Hacker, Ärzte (Vorschläge in 5.8) |

### 3.1 Engine-Vergleich (für O1, durch die PSP-Entscheidung überholt, nur zur Nachvollziehbarkeit)

| | Godot 4 | Unity 6 |
|---|---|---|
| Kosten / Lizenz | frei, MIT | frei bis zu einer Umsatzgrenze, danach Abo |
| 3D-Welt + Pixel-Sprites | gut: SubViewport in niedriger Auflösung, Sprite3D, eigene Shader einfach | sehr gut: URP, Render Textures, große Asset-Auswahl |
| Daten-getriebene Inhalte | `Resource`-Dateien (.tres), im Editor bearbeitbar | ScriptableObjects, sehr ausgereift |
| Sprache | GDScript (schnell zum Prototypen), C# möglich | C# |
| Leistung bei vielen Gegnern/Projektilen | ausreichend für dieses Genre; heiße Pfade notfalls in C# | stärker, Burst/Jobs falls nötig |
| Editor-Geschwindigkeit, Iteration | sehr schnell, kleiner Editor | langsamer, schwerer |
| Konsolen-Ports | über Drittanbieter | direkt |

Beide fallen für die PSP weg (siehe O1).

## 4. Spielwelt, Fraktionen, Progression [B]

Unverändert aus dem Master-Prompt übernommen (Ebenen 1–5, fünf Fraktionen, drei Progressionsebenen,
Händler, Hub). Ausarbeitung folgt nach dem Kampf-Prototyp. Vorschläge dazu:

- [V] **Fraktion pro Ebene als Schwerpunkt**, nicht exklusiv: Undercity = Chrome Jackals, Industrial =
  Machine Division, Neon = Null Collective + The Broken, Military = Aegis, Apex = alle als Elite.
  Jede Ebene lehrt so eine Gegnerfamilie, bevor sie gemischt werden.
- [V] **Stadtviertel als Graph aus Modulen**: Jedes Modul ist ein handgebauter Raum mit markierten
  Anschlüssen (Straße, Gasse, Dach, Aufzug, Tunnel). Ein Run wählt pro Ebene 8–12 Module und verbindet
  sie zu einem Graphen mit 2–3 Wegen zum Boss. Shops und Cyberdoc sind feste Knoten mit Zufallsposition.

## 5. Combat – Vorschläge für die Ausarbeitung

Alles in diesem Abschnitt ist **[V]**, außer wo [B] steht. Die genaue Ausarbeitung mit Frame-Daten steht in
`COMBAT_SPEC.md`; bei abweichenden Zahlen gilt die Spezifikation.

### 5.1 Prinzipien

1. **Lesbarkeit vor Spektakel** [B]. Jeder gegnerische Angriff hat eine Ankündigung, die man lernen kann.
2. **Jede Aktion ist abbrechbar zur richtigen Zeit.** Feste Abbruchfenster (Cancel Windows) machen
   den Kampf flüssig, ohne beliebig zu werden.
3. **Dieselben Regeln für alle.** Spieler und Gegner benutzen dieselben Fähigkeiten, Treffer,
   Parier-Fenster und Ressourcen. Nur Werte und Steuerung (Eingabe oder KI) unterscheiden sich.
4. **Können vor Werten.** Perfekte Aktionen (Parieren, Ausweichen) geben Ressourcen zurück.

### 5.2 Grundaktionen (Verben)

| Aktion | Eingabe | Kurzbeschreibung |
|---|---|---|
| Leichter Angriff | Taste A | 3-teilige Combo, schnell, wenig Haltungsschaden |
| Schwerer Angriff | Taste B (halten = aufladen) | langsam, hoher Haltungsschaden, bricht Deckung |
| Schießen | Schultertaste | Fernkampfwaffe in Zielrichtung; auch mitten in einer Combo |
| Dash | Taste | kurze Unverwundbarkeit, im richtigen Moment = perfektes Ausweichen |
| Guard | Taste | halten = blocken (kostet Haltung), Timing = Parieren |
| Overdrive | Taste | Zeit für die Welt verlangsamen, solange Energie da ist |
| Quickhack | Taste + Auswahl | auf das anvisierte Ziel, kostet RAM, hat Upload-Zeit |
| Cyberware-Fähigkeit | 1–2 Tasten | aktive Implantate (z. B. Armklinge, Schild) |
| Finisher | Taste A bei gebrochener Haltung | Exekution, gibt Ressourcen zurück |

### 5.3 Schadensmodell

- **HP** und **Haltung (Poise)** pro Figur. Haltung sinkt durch Treffer, besonders schwere Angriffe und
  Parieren. Haltung 0 = **Stagger** (kurz wehrlos) → Finisher möglich.
- Gegner mit Schild/Panzerung haben zusätzlich **Guard**: frontale Treffer gehen an den Guard, bis er
  bricht (Guard Break).
- **Kritische Treffer** über Chance und über Schwachstellen (Optik-Implantate machen Schwachstellen sichtbar).

### 5.4 Overdrive

- Welt läuft mit Faktor 0,2 (Startwert, Implantate ändern ihn), der Spieler mit 1,0.
- Projektile sind im Overdrive sichtbar und können pariert oder ausgewichen werden.
- **Zwei Figuren im Overdrive:** Beide laufen relativ zueinander mit 1,0 (oder ihrem Implantatfaktor),
  der Rest der Welt mit dem kleineren Faktor. Technisch: jede Figur hat einen eigenen Zeitfaktor
  (siehe TECH-Abschnitt in der Roadmap).
- Gegnerisches Overdrive wird **eine halbe Sekunde vorher angekündigt** (Ton + Farbe), damit der Spieler
  reagieren kann (eigenes Overdrive, Quickhack "Overdrive unterbrechen", Ausweichen).

### 5.5 Quickhacks

- Ziel = aktuell anvisierter Gegner (Lock-on oder Zielrichtung).
- **Upload-Zeit** (z. B. 0,4–1,2 s) mit Fortschrittsring über dem Ziel: Gegner können sie unterbrechen,
  der Spieler kann sie durch Overdrive "beschleunigen" (Upload läuft in Spielerzeit).
- Erste drei Hacks für den Prototyp: **Waffe blockieren**, **Kurzschluss** (Schaden + Haltung),
  **Overdrive unterbrechen**.

### 5.6 Signalsprache für Gegnerangriffe

| Farbe / Signal | Bedeutung | Antwort |
|---|---|---|
| Weißes Aufblitzen | normaler Angriff, parierbar | Parieren oder Ausweichen |
| Rotes Aufblitzen + Ton | nicht parierbar | nur Ausweichen |
| Rote Bodenfläche | Flächenangriff | Bereich verlassen |
| Cyan-Glitch um den Gegner | Gegner startet Overdrive | Overdrive, Hack, Abstand |
| Violetter Ring über dem Spieler | Spieler wird gehackt | Sichtlinie brechen oder Hacker treffen |

### 5.7 Steuerung auf der PSP (Entwurf)

Die PSP hat einen Analogstick, vier Symboltasten, zwei Schultertasten und ein Steuerkreuz. Es gibt
keinen zweiten Stick zum Zielen, deshalb: **Zielen = Lock-on oder Blickrichtung** (wie bei ECHO,
R = Lock-on). Das ist eine Folge der Plattform und ändert das Gefühl gegenüber Twin-Stick-Spielen:
Fernkampf wird eher "anvisieren und feuern" als freies Zielen.

| Aktion | PSP |
|---|---|
| Bewegen | Analogstick |
| Leichter Angriff | □ |
| Schwerer Angriff | △ (halten = aufladen) |
| Dash / Ausweichen | × |
| Schießen | ○ (auch mitten in einer Combo) |
| Guard: blocken / parieren | L (halten / im Moment drücken) |
| Lock-on, Ziel wechseln | R drücken / R + Stick antippen |
| Overdrive | L + R gleichzeitig |
| Quickhack | Steuerkreuz ↑ (Hack auf das Lock-on-Ziel; halten = Auswahl) |
| Cyberware 1 / 2 | Steuerkreuz ← / → |
| Waffenwechsel | Steuerkreuz ↓ |
| Karte / Pause | Select / Start |

Zu testen im Prototyp: ob L+R für Overdrive mit Guard (L) kollidiert. Alternative: Overdrive auf ↓,
Waffenwechsel auf Select.

### 5.8 Eigene Begriffe (Vorschläge für O10)

| Statt | Vorschlag |
|---|---|
| Sandevistan | **Overdrive-Kern** (Modelle: Reflex, Phantom, Reaper, Singularity, Black Chrome [B]) |
| Mantis Blades | **Scythe-Arme** |
| Monowire | **Filament-Peitsche** |
| Netrunner (Gegnertyp und Build) | **Ghostwire** (Gegner) / **Wirehead** (Build) |
| Ripperdoc / Cyberdoc | **Chromeklinik**, Händlerin z. B. "Doc Sable" |
| Berserk | **Rage Loop** |

## 6. PSP-Rahmen [B für die Plattform, V für die Zahlen]

Zielgerät PSP-3000 (64 MB, ARK CFW). Die Zahlen sind Startbudgets und werden in Phase 0 auf dem
Gerät gemessen; vieles kennen wir schon aus ECHO.

| Bereich | Budget / Ansatz |
|---|---|
| Auflösung | 480×272, 16-Bit-Framebuffer (wie ECHO) |
| Bildrate | Ziel 60 fps, Kampflogik immer 60 Hz. Fallback: 30 fps Darstellung bei 60 Hz Logik |
| Welt | 3D-Module als statische Display-Lists (einmal gebaut, pro Bild nur `sceGuCallList`); Kamera fest isometrisch geneigt, kein freies Drehen |
| Licht | Pro Vertex vorberechnete Grundbeleuchtung + Licht-Gitter für Neon/Mündungsfeuer (wie ECHO); GE-Hardwarelicht höchstens 4 Lampen pro Zeichenaufruf |
| Schatten | Blob-Schatten unter Figuren; feste Schatten in die Texturen gebacken |
| Regen und Nässe | Regen als Linien (wie ECHO), Spiegelungen als gespiegelte, abgedunkelte Neonflächen auf dem Boden |
| Figuren | Pixel-Sprites ca. 40–48 Pixel hoch (größer als in den Konzeptbildern, damit Angriffe auf 480×272 lesbar sind); 5 gezeichnete Richtungen + Spiegelung; Körper und Waffe getrennt |
| Texturen | 8-Bit-Palette (T8) oder 4-Bit (T4), geswizzelt; häufige im VRAM, seltene im RAM |
| Gleichzeitige Gegner | Startbudget 8 sichtbare Gegner, 64 Projektile, 400 Partikel |
| Speicher | Feste Arenen pro Run und pro Stadtmodul (wie ECHO), kein `malloc` im Spielablauf |
| Laden | Ein Archiv pro Stadtebene, Module beim Betreten des Nachbarmoduls nachladen |
| Ton | Synthesizer im Code wie bei ECHO, später Samples (ATRAC3 oder ADPCM) |

**Was von ECHO übernommen wird:** Build- und Test-Gerüst (`make test`, Red/Green, CI), RAM-Log,
Arena, Speicher-Budget beim Start, Speichern vor dem Standby, Eingabe-Abbildung, Doppelpuffer-Listen,
Replay-Tests (Eingaben abspielen, Zustands-Hash prüfen). Das spart Phase 0 viel Zeit.

**Was bewusst kleiner wird als im Master-Prompt** (wegen PSP und einer Person; Vorschlag):

- Waffen im Vertical Slice: 2 Nahkampf, 2 Fernkampf statt einer großen Auswahl
- Gegnerarten im Slice: 4 + 1 Elite + 1 Miniboss + 1 Boss
- Dächer und Innenräume als eigene Module (Ebenenwechsel über Leiter/Aufzug), nicht als überlagerte
  Stockwerke im selben Raum (Verdeckung bleibt beherrschbar)

## 7. Vertical Slice – Umfang (Vorschlag)

Unverändert die drei Stufen aus dem Master-Prompt [B], aber die erste Stufe in zwei kleinere geteilt,
damit das Kampfgefühl so früh wie möglich spielbar ist. Details in `ROADMAP.md`.
