# CHROME//OVERDRIVE – Zeit-Spezifikation „Inversion“

**Version 0.5** · 2026-12-27 · Status: **Entwurf**, Z0–Z2 gebaut, Kern-Richtung K1–K6 gutgeheißen. Das Grundmodell (T7–T11, T13, T14) hat der Nutzer
am 2026-12-24 im Gespräch festgelegt. Alle anderen Punkte sind Vorschläge und warten auf Freigabe.

Diese Spezifikation beschreibt die Zeitumkehr als Kernmechanik für das ganze Spiel, auf lange Sicht.
Die Idee ist inspiriert von Filmen über umgekehrte Zeit, wird aber vollständig eigen umgesetzt:
keine fremden Namen, Figuren, Begriffe oder Handlungen. Alles spielt in der Welt von
CHROME//OVERDRIVE (Neon Row, Machine Division, HALCYON, Chrome Jackals).

## Versionsverlauf

| Version | Datum | Änderung |
|---|---|---|
| 0.1 | 2026-12-24 | Erste Fassung: Grundmodell vom Nutzer (T7–T11, T13, T14), technischer Plan, Vorschläge T1–T6, T12, T15–T35 |
| 0.2 | 2026-12-24 | Z0 gebaut (Auftrag Nutzer „Z0 starten“): Determinismus-Gate T28, Abschnitt 4.2 ergänzt |
| 0.3 | 2026-12-24 | Z1 gebaut (Auftrag Nutzer „Z1 starten“): Rekorder, PSP-Selbsttest T36; Vorschläge T37–T39 |
| 0.4 | 2026-12-24 | Z2 gebaut (Auftrag Nutzer „Z2 starten“): Zeitraum, Abschnitt 5.1; Vorschläge T40–T42 |
| 0.5 | 2026-12-27 | Kern-Richtung K1–K6 (Abschnitt 8), vom Nutzer gutgeheißen („ja das ist gut“); K1-Prototyp „Zukunftsraum“ (8.2) |

## 1. Das Grundmodell (vom Nutzer festgelegt)

- **T10 Eine wahre Zeitlinie.** Es gibt genau eine Geschichte, und sie ist immer wahr. Vorwärts und
  rückwärts sind nur zwei Blickrichtungen auf dieselbe Welt. Für eine vorwärts laufende Figur geht
  die Uhr vorwärts, für eine invertierte Figur geht dieselbe Uhr rückwärts. Beide stehen in derselben
  Welt und sehen einander „falsch herum“. Nichts wird überschrieben, es gibt keine Paradoxien.
  Jede gespielte Ebene wird Teil der festen Geschichte, und Aufzeichnungen laufen exakt so ab, wie sie
  gespielt wurden.
- **T7 Bis zu 4 Ebenen gleichzeitig.** Eine Ebene ist ein Durchgang einer Figur durch einen
  Zeitabschnitt, vorwärts oder invertiert. Bis zu 4 Ebenen überlappen sich in derselben Welt, gemischt
  in beiden Richtungen. Man sieht die anderen Ebenen, ihre Kugeln und ihre Spuren.
- **T8 Tod = Wechsel.** Stirbt die gespielte Figur, endet ihre Ebene und wird zur Aufzeichnung. Der
  Spieler übernimmt eine Figur, die **schon immer da war**: ein früheres Ich oder einen Verbündeten
  einer anderen Ebene. Ab diesem Moment steuert er sie live, und ihre Aufzeichnung endet dort.
- **T9 NPCs kehren um.** Scheitert ein NPC an seinem Ziel (Geisel tot, Code nicht geholt, Fluchtweg
  blockiert), kann er invertieren. Seine rückwärts laufende Spur gab es dann **schon vorher** in der
  Welt des Spielers. Er taucht plötzlich rückwärts auf, auf dem Weg zu dem Moment, in dem er umkehrt.
- **T11 Fixpunkte statt Paradox.** Was eine Ebene in einer anderen bewirkt (eine Tür öffnet sich von
  selbst, ein Gegner fällt plötzlich, Einschusslöcher schließen sich), wird als **Fixpunkt**
  gespeichert. Die Ebene, die ihn verursacht, **muss** ihn später erfüllen: Das sind ihre Ziele.
  Gelingt es nicht, hat diese Version nie existiert, und die Ebene setzt zum letzten erfüllten
  Fixpunkt zurück. Die Geschichte bleibt wahr, der Spieler versucht es nur erneut.
- **T13 Woher die Fixpunkte kommen.**
  - **A) Story-Missionen:** Das Leveldesign setzt die „Spuren aus der Zukunft“ von Anfang an. Später
    erfüllt der Spieler genau diese.
  - **B) Zufällige Runs:** Der erste Durchgang zeigt keine fremden Spuren. Spielt man denselben
    Abschnitt danach invertiert, rechnet das Spiel den ersten Durchgang mit den neuen Spuren neu und
    zeigt ihn als Rückblende.
- **T14 Kein Server.** Alles läuft und speichert lokal auf der PSP und dem Memory Stick (Begründung in
  Abschnitt 4.4).

## 2. Begriffe

| Begriff | Bedeutung |
|---|---|
| Zeitachse | Die Spielzeit eines Abschnitts in Frames, `t = 0 … T`. Für alle Ebenen dieselbe. |
| Ebene | Eine Figur und ihre Richtung (`+1` vorwärts, `−1` invertiert) über einen Teil der Zeitachse. |
| Aufzeichnung | Der Zustand einer Figur pro Frame (Abschnitt 4.1). Eine abgeschlossene Ebene ist nur noch Aufzeichnung. |
| Live-Ebene | Die Ebene, die der Spieler gerade steuert. Immer genau eine. |
| Fixpunkt | Ein Ereignis zu einem Zeitpunkt, das eine bestimmte Ebene verursachen muss (T11). |
| Umkehrpunkt | Der Moment, in dem eine Figur ihre Richtung wechselt. |
| Schleife | Die Menge der Fixpunkte zwischen zwei Ebenen. Geschlossen, wenn alle erfüllt sind. |

## 3. Regeln der Welt

### 3.1 Wie invertierte Dinge aussehen und wirken (Vorschläge)

- **T15 Darstellung:** Invertierte Figuren und Projektile bekommen einen kalten Farbton (Cyan-Rand),
  dazu Rückwärts-Partikel (Funken fliegen in die Waffe zurück). Sie sind sofort lesbar.
- **T16 Kugeln:** Eine invertierte Kugel fliegt aus dem Ziel in die Waffe. Für die vorwärts laufende
  Welt heißt das: Erst erscheint die Wunde, dann zieht die Kugel zum Schützen. Der Treffer steht damit
  fest, bevor der Schuss fällt (T10). Ausweichen kann man ihm nicht; man kann ihn nur lesen und sich
  darauf einstellen.
- **T17 Telegraphen rückwärts:** Bei invertierten Gegnern kommt die Wirkung vor der Ursache. Die
  bestehenden Signalfarben (weiß/rot, COMBAT_SPEC §9) zeigen deshalb das **Ende** eines Angriffs zuerst
  und laufen zurück zum Anlauf. Wer die Spur liest, weiß, wo der Gegner gleich stehen wird.
- **T18 Begegnung zweier Richtungen:** Berühren sich eine vorwärts und eine invertiert laufende Figur,
  kostet das beide Overdrive und stößt sie weg. Ein Kampf zwischen beiden Richtungen ist möglich, aber
  nur über Fernkampf und Hacks.
- **T19 Objekte:** Türen, Terminals, Kisten und Kameras haben einen Zustand pro Zeitpunkt. Eine Tür,
  die eine invertierte Figur „schließt“, war vorher offen. Daraus entstehen Rätsel: Was muss in der
  Zukunft passieren, damit es jetzt so ist?

### 3.2 Ebenen und Wechsel

- **T20 Höchstens 4 Ebenen** pro Abschnitt (T7). Eine fünfte wird nicht angelegt; der Abschnitt
  meldet „Zeitlinie voll“.
- **T21 Wechsel beim Tod (T8):** Der Spieler wählt aus den Figuren, die im Todesmoment existieren,
  welche er übernimmt. Gibt es keine, ist der Abschnitt verloren (Run-Ende wie bisher).
- **T22 Umkehren aus eigenem Willen:** Nur an **Umkehr-Stationen** (Maschinen der Machine Division) und
  mit Overdrive-Kosten. Die alte Ebene läuft bis zum Umkehrpunkt als Aufzeichnung weiter, die neue
  beginnt dort in der anderen Richtung.

### 3.3 Umkehrende NPCs (T9)

- **T23 Auslöser:** Ein NPC mit einem Ziel (Geisel, Informant, Unit 7 …) invertiert, wenn das Ziel
  scheitert und an einem Ort eine Umkehr-Station erreichbar ist.
- **T24 Rückwirkende Spur:** Im Moment der Umkehr rechnet das Spiel den Weg des NPC rückwärts von dort
  bis zum Beginn des Abschnitts (nur diese eine Figur, nicht die ganze Welt). Die Spur wird als
  Fixpunkt-Kette eingesetzt. Hat der Spieler die Spur vorher schon gesehen, muss sie passen (T10).
  Darum kündigen Story-Missionen solche NPCs an (T13 A); in zufälligen Runs zeigt die Rückblende sie
  (T13 B).

## 4. Technik

### 4.1 Aufzeichnung

- **T25 Zustand statt Bild:** Pro Figur und Frame werden gespeichert: Position (2× s16), Blickrichtung
  (u8), Animation und Frame (u16), Leben (u16), Ereignis-Bits (Schuss, Treffer, Hack, Tür: u16).
  Das sind 12–16 Byte, mit Delta-Kompression 4–6 Byte.
- **T26 Projektile und Effekte** werden als Ereignisse gespeichert (Abschuss mit Richtung und Ziel),
  nicht pro Frame. Ihre Bahn wird beim Abspielen berechnet.
- **T27 Wiedergabe:** Eine Aufzeichnung wird Frame für Frame gezeigt, vorwärts oder rückwärts. Es wird
  nichts neu simuliert, das kostet fast nichts.

- **Stand Z1 (gebaut, Build 25):** `src/time/recorder.c`, Tests in `tests/test_recorder.c`. Eine Figur
  kostet **2,2–2,5 Byte pro Frame** (gemessen über 10 Minuten Run, Infiltration und Stadt), roh 18 Byte:
  Position, Blick, Aktion, Aktions-Frame und -Länge, Leben, Waffen, Hack, Flags, Parade. Alle 64 Frames
  ein Schlüsselbild, dazwischen nur Abweichungen von der Vorhersage. Vorwärts, rückwärts und springend
  exakt; eine nachgebaute Figur zeigt dieselbe Animation wie die echte. Eine Stunde Spiel mit 4 Figuren
  sind damit rund 2,2 MB.
  Abweichung von T25: Die Ereignis-Bits (Schuss, Treffer, Hack, Tür) und T26 (Projektile als Ereignisse)
  sind noch nicht drin, sie kommen mit Z2, wenn der Testraum Schüsse braucht.
  Kosten (T31): 3 Figuren an 3 Stellen rückwärts lesen kostet 0,5 µs pro Frame auf dem Mac, 52 µs in
  PPSSPP (keine Hardware-Zahl). Die echte Zahl schreibt der Selbsttest ins Log.
- **T37 (Vorschlag):** Eigene Mathematik für `sinf`/`cosf`/`atan2f` (Tabellen oder feste Formeln). Dann
  rechnen Mac und PSP Bit für Bit gleich, und der Mac könnte Aufzeichnungen der PSP nachprüfen. Für das
  Spiel selbst nicht nötig: dort rechnet nur die PSP.
- **T38 (Vorschlag):** Jede Figur bekommt ihren eigenen Lese-Cache (Abspielkopf). Drei Figuren an
  verschiedenen Stellen entpacken sich heute gegenseitig den Block weg; mit eigenem Cache wäre Lesen
  etwa 40-mal billiger. Erst nötig, falls die PSP-Messung über ~100 µs liegt. **Gemessen: 86–88 µs** –
  knapp darunter; für 4 Ebenen plus Hintergrund-Rechnen (T30) in Z2 mit einbauen.
- **T39 (Vorschlag):** Der Selbsttest läuft auch in der Release-Version einmal still beim ersten Start
  einer Inversions-Mission und schreibt nur ins Log. So sieht man in fremden Logs, ob eine Konsole
  abweicht.

### 4.2 Determinismus

- Die Simulation ist schon deterministisch (feste 60-Hz-Schritte, Seeds, Golden-Hashes in den Tests,
  ROADMAP „Kampflogik in festen Schritten“). Für T13 B (Rückblende neu rechnen) und T24 muss das
  **lückenlos** gelten: kein Zufall aus der Uhr, keine Abhängigkeit vom Frame-Takt, keine
  Reihenfolge aus Speicheradressen.
- **Stand Z0 (gebaut, Build 24):** `src/time/determinism.c`, Tests in `tests/test_determinism.c`.
  Run (Nahkampf- und Schusswaffen-Bot), Infiltration und Stadt (ein „Wanderer“ mit zufälligem Stick und
  Tasten, ohne START und △) laufen je 10 Minuten. Der Vergleich nimmt das ganze `Game` (30 KB) jede
  Sekunde und ist auf Anhieb Bit für Bit gleich. Ein Fehler nennt Frame, Byte und Feld. Eingaben kosten
  4 Byte pro Frame (`DetInput`), die Grundlage für den Rekorder in Z1.
- **T36 (gebaut in Z1):** Selbsttest auf der PSP: Debug-Menü „TIME SELFTEST (X)“ (nicht im Release).
  Eine Minute Run wird zweimal gerechnet, jede Sekunde ein Hash; OK heißt, die PSP wiederholt sich
  selbst, und das ist alles, was die Inversion braucht. Zusätzlich vergleicht er einen zeigerfreien
  Digest mit dem Mac-Wert `TIME_GOLDEN`. Befund: Der Mac rechnete mit FMA (Multiplizieren und Addieren
  in einem Schritt), die PSP nicht (0 `madd.s` im ELF); die Tests bauen jetzt ohne FMA. Bleibende
  Abweichung: die libm (`sinf`, `atan2f`) von Mac und PSP runden im letzten Bit anders, in PPSSPP ist
  der Digest daher anders als auf dem Mac (T37).
  **Hardware (PSP-3000, ARK, Build 25, 2026-12-24): Selbsttest zweimal OK** – die PSP wiederholt sich Bit
  für Bit. Digest `333363d0`, **genau derselbe wie in PPSSPP**, anders als der Mac (libm). Folge: PPSSPP
  ist eine gültige Referenz für PSP-Rechenergebnisse; T37 wird damit unwichtig.
  Rekorder auf Hardware: 9260 Byte für 3600 Frames (wie Mac und PPSSPP), **3 Figuren rückwärts 86–88 µs
  pro Frame** (T31: höchstens 300 µs, also 29 % des Budgets). Ein Selbsttest dauert 1,4 s (nur Debug).
- **T28 Determinismus-Gate:** Ein Test spielt einen Abschnitt mit Bot-Eingaben, zeichnet auf, setzt
  zurück, spielt die Aufzeichnung neu ein und vergleicht den Zustand Bit für Bit, alle 60 Frames. Er
  läuft für Kampf, Infiltration und Stadt. Ohne grünes Gate wird nichts aus Abschnitt 5 gebaut.

### 4.3 Schnappschüsse und Rücksprung

- **T29 Gestaffelte Schnappschüsse** des ganzen Weltzustands (Kampfzustand etwa 20–40 KB): die letzten
  10 s alle 15 Frames, die letzte Minute jede Sekunde, alles davor alle 30 s. Das bleibt bei wenigen
  MB, egal wie lang gespielt wird.
- **T30 Neu rechnen im Hintergrund:** Für einen Rücksprung weit zurück rechnet das Spiel vom nächsten
  älteren Schnappschuss vorwärts, mit 3–5 ms pro Bild. Ein Update kostet auf der PSP-3000 gemessen
  0,1–1,0 ms (Build-23-Log), also 5–15 Spiel-Frames pro Bild.

### 4.4 Speicher und Datenmengen

| Was | Größe |
|---|---|
| 1 Figur, 1 Minute | 60 × 60 × 5 Byte ≈ 18 KB |
| 4 Ebenen, Mission 10 min | ≈ 0,7 MB |
| 4 Ebenen, 1 Stunde | ≈ 4 MB |
| Schnappschüsse (T29) | ≈ 2–4 MB |
| Frei im Heap (Build 23, PSP-3000) | ≈ 20 MB |

- Abgeschlossene Missionen gehen auf den Memory Stick, eine Datei pro Mission, geschrieben vom
  Speicher-Thread aus Build 24 (`core/save_queue`), also ohne Ruckler.
- **T14 Kein Server:** Die Mengen passen lokal. Ein Server bringt nur Nachteile: Die PSP kann kein
  aktuelles HTTPS, viele heutige Router (nur WPA3) nimmt sie nicht an, das Spiel bräuchte immer
  Internet, und jemand müsste den Server dauerhaft betreiben.

### 4.5 Kosten pro Bild (Ziel, auf der PSP zu messen)

- **T31** Wiedergabe von 3 Aufzeichnungs-Ebenen höchstens 0,3 ms, Hintergrund-Rechnen höchstens 5 ms,
  Zeichnen wie bisher unter 8 ms. Insgesamt bleibt das Spiel bei 60 FPS.

## 5. Bauplan (Vorschlag, je Stufe ein Gate)

| Stufe | Inhalt | Gate |
|---|---|---|
| Z0 | Determinismus-Gate (T28) für Kampf, Infiltration, Stadt | Bit-gleich über 10 Minuten Bot-Spiel |
| Z1 | Rekorder und Wiedergabe für 1 Figur, vorwärts und rückwärts (T25–T27) | Aufzeichnung rückwärts gezeigt = Vorwärts-Spiel gespiegelt; Kosten T31 |
| Z2 | Testraum: eine Ebene aufnehmen, dann invertiert mit ihr spielen (T15–T17) | Spieler sieht sich selbst rückwärts; Treffer stimmen in beiden Richtungen |
| Z3 | 4 Ebenen, Wechsel beim Tod (T20, T21) | Bot schafft einen Raum mit 2 Toden und 2 Wechseln |
| Z4 | Fixpunkte und Schleifen (T11, T19) | Jede gescheiterte Schleife setzt korrekt zurück; nie ein Widerspruch im Log |
| Z5 | Umkehrende NPCs (T23, T24) | Die Spur eines NPC vor und nach der Umkehr passt Frame für Frame |
| Z6 | Erste Story-Mission mit gesetzten Fixpunkten (T13 A) | Durchspielbar vom Bot und vom Nutzer auf der PSP |
| Z7 | Rückblende in zufälligen Runs (T13 B), Schnappschüsse (T29, T30) | Rückblende ruckelfrei auf der PSP |

### 5.1 Stand Z2: der Zeitraum (Build 26)

- **Einstieg:** Debug-Menü „TIME ROOM (X)“ (nicht im Release). Ein Arena-Kampf (Wellen) wird
  **20 Sekunden** aufgezeichnet (`REC` rot oben in der Mitte). Dann dreht sich die Uhr (`INVERTED`,
  Ton fällt): Der Spieler spielt live weiter, invertiert, an der Stelle, an der er steht (Umkehrpunkt).
  Der ganze aufgezeichnete Kampf läuft 20 Sekunden rückwärts um ihn herum (`INV` cyan, Uhr zählt
  herunter). Bei 0 ist die Schleife geschlossen (`LOOP CLOSED`), danach ein normaler Kampf. Stirbt der
  Spieler beim Aufnehmen, endet der Raum mit `LAYER LOST`.
- **Was aufgezeichnet wird:** alle 16 Kampf-Plätze (Figur, Zeichensatz, Animation), alle Kampf-Ereignisse
  und alle Kugeln, zusammen etwa 30–60 KB für 20 Sekunden. Jede Figur hat ihre eigene Aufzeichnung und
  damit ihren eigenen Lese-Cache: **T38 ist damit erledigt.**
- **T15 umgesetzt:** Aufgezeichnete Figuren sind kalt getönt mit cyanfarbener Silhouette, das frühere
  Ich am hellsten; das Bild bekommt einen kalten Schleier mit Linien, die nach oben laufen.
  Tote Gegner liegen rückwärts erst als Leiche da und stehen dann auf.
- **T16 umgesetzt:** Die Kugeln der Aufzeichnung fliegen aus der Wunde zurück in die Waffe. Ein Treffer
  blitzt **vor** dem Schlag auf, genau im Frame, in dem er vorwärts passierte (mit Trefferton).
- **T17 teilweise:** Die Angriffs-Animationen laufen rückwärts, also kommt das Ende zuerst. Die farbigen
  Signal-Ringe (weiß/rot) werden für aufgezeichnete Gegner noch nicht gezeichnet.
- **Gate:** `tests/test_time_room.c`. Das frühere Ich steht in allen 1200 Frames dort, wo der Spieler
  beim Aufnehmen stand (±¼ E). Jede HP-Änderung jeder Figur ist ein aufgezeichneter Treffer im selben
  Frame (auch Block-Schaden durch die Deckung), und rückwärts blitzt die Figur genau dort. Kugeln
  stimmen in Zahl und Ort. Der Raum ist deterministisch.
- **Noch nicht drin:** Die invertierte Live-Ebene wird noch nicht selbst aufgezeichnet (Z3), und die
  beiden Richtungen können einander nicht treffen oder berühren (T18, Z4).
- **T40 (Vorschlag):** Länge des Abschnitts im Zeitraum wählbar (10 / 20 / 40 s) im Debug-Menü.
- **T41 (Vorschlag):** Ein kurzer „Rückspul“-Übergang (0,5 s), in dem die Welt sichtbar schnell
  zurückläuft, bevor die Inversion beginnt; heute schaltet sie hart um.
- **T42 (Vorschlag):** Gegner-Signale rückwärts (Rest von T17): die Ringe aus `draw_action` auch für
  aufgezeichnete Gegner, in umgekehrter Reihenfolge.

## 6. Einbau ins Spiel (Vorschläge vom 2026-12-24, noch offen)

- **T1 Umkehr-Tor (Story):** Ein Prototyp der Machine Division dreht Dinge um. Er hängt an HALCYON und
  Unit 7 und wird über einen Auftrag in Neon Row freigeschaltet.
- **T2 Invertierte Gegner** mit rückwärts laufenden Telegraphen (T17).
- **T3 Zangen-Mission:** derselbe Einsatz einmal vorwärts, dann invertiert vom Ende her.
- **T4 Invertierte Objekte** (T19).
- **T5** (ersetzt durch T18).
- **T6 Aufbau über die Spieldauer:** erst kurzes Zurückspulen am Overdrive, dann invertierte Gegner,
  dann invertierte Abschnitte, am Ende die volle Zangen-Mission. Die Inversion trägt das ganze Spiel.
- **T12 Die Stadt:** Neon Row kann in einem späten Kapitel invertiert laufen (Uhr, Passanten, Autos).

## 7. Offene Fragen

- **T32** Wie viele Story-Missionen mit Zeitebenen, und wo im Fahrplan? Vorschlag: eigene Phase nach
  Phase 3, Z0–Z2 schon vorher als Technik-Vorlauf.
- **T33** Soll die Ebene eines toten Spielers sichtbar „stehen bleiben“ (Leiche) oder verschwinden?
- **T34** Kann der Spieler sehen, welche Fixpunkte noch offen sind (Liste im Journal)?
- **T35** Darf ein Run mehr als einen Abschnitt mit Zeitebenen haben?

## 8. Kern-Richtung: was das Spiel eingängig macht (K1–K6)

**Status:** Die Richtung hat der Nutzer am 2026-12-27 gutgeheißen („ja das ist gut“) auf die Frage, ob
K1–K6 in die Spec kommen und K1 als erster Prototyp gebaut wird. Die Einzelheiten bleiben Vorschläge,
bis sie gespielt und freigegeben sind.

### 8.1 Die Vorschläge

- **K1 Ein Satz als Kern:** „Jeden Raum spielst du zweimal: Erst siehst du dein zukünftiges Ich kämpfen,
  dann musst du es werden.“ Wer einen Raum betritt, sieht eine cyanfarbene Figur, die dort schon
  rückwärts kämpft; Gegner fallen scheinbar von selbst. Danach muss man genau das erfüllen (Fixpunkte,
  T11). Jeder Kampf wird ein kleines Rätsel, ohne langsamer zu werden.
- **K2 Früh statt spät:** Die Zeitumkehr kommt in die Runs, schon im ersten Raum des ersten Runs, nicht
  erst in Story-Missionen. Das Erste, was man sieht, ist der Haken.
- **K3 Signatur-Moment:** Vorwärts- und Rückwärts-Ich treffen denselben Gegner im selben Frame von zwei
  Seiten: ein eigener Finisher mit Bild und Ton, auf den man hinspielt. (Eigener Name, keiner aus dem
  Film.)
- **K4 Ziel für Könner:** Wertung „SYNC“: wie genau man sein zukünftiges Ich erfüllt hat. Die besten
  Geister-Läufe als Datei tauschen, ohne Server (T14).
- **K5 Kurze Einheiten:** Räume 20–40 Sekunden, Runs 10–15 Minuten, passend zum PSP-Spielen.
- **K6 Die Stadt erzählt die Zeit:** Die Stadt wird die Bühne für Zeit-Andeutungen (ein Passant läuft
  kurz rückwärts, eine Tür schließt sich, bevor jemand sie berührt) statt ein zweites großes Spiel.

### 8.2 K1-Prototyp: der Zukunftsraum

- **Einstieg:** Debug-Menü „FUTURE ROOM (X)“ (nicht im Release).
- **Woher die Zukunft kommt:** Das Spiel rechnet den Raum vorher unsichtbar einmal mit dem Bot durch,
  vom selben Startzustand aus (Determinismus, Z0). Das ist „dein zukünftiges Ich“. Jeder Gegner, der
  dabei stirbt, wird ein **Fixpunkt**: Er muss spätestens 2 Sekunden nach seinem Zeitpunkt tot sein.
- **Teil 1, Vorschau (invertiert, 20 → 0 s):** Der Spieler steht invertiert im Raum. Der berechnete
  Kampf läuft rückwärts um ihn herum: Gegner stehen auf, das zukünftige Ich kämpft rückwärts. Man kann
  sich frei bewegen und sich alles ansehen, aber nichts ändern.
- **Teil 2, Werden (vorwärts, 0 → 20 s):** Bei 0 dreht sich die Uhr. Der Raum steht wieder am Anfang,
  der Spieler am Start, und kämpft wirklich. Die eigene Vorschau-Runde läuft als Geist rückwärts mit
  (T10: sie war ja da). Oben: offene Fixpunkte und die Zeit bis zum nächsten.
- **Paradox:** Verpasst der Spieler einen Fixpunkt oder stirbt er, hat diese Version nie existiert
  (T11): `PARADOX`, Teil 2 beginnt von vorn.
- **Erfolg:** Alle Fixpunkte erfüllt bis 20 s: `LOOP CLOSED` mit **SYNC** in Prozent (100 % = jeder
  Gegner fällt im selben Frame wie in der Zukunft; je 0,1 s Abweichung ein Punkt weniger, K4).
- **Vereinfachungen des Prototyps:** Der Spieler wird bei 0 an den Start versetzt (kein Weg zur
  Umkehr-Station); Fixpunkte nur für Gegner, die zu Beginn im Raum stehen; nach einem Paradox geht es
  vom Anfang von Teil 2 weiter, nicht vom letzten Fixpunkt.

### 8.3 Stand K1 (Build 27)

- Gebaut wie in 8.2. Die berechnete Zukunft im Testraum hat 3 Fixpunkte (bei 2,1 s, 7,0 s und 8,8 s).
- Offene Fixpunkt-Gegner tragen im echten Kampf einen cyanfarbenen Ring, der enger wird, je näher die
  Frist kommt, und in der letzten 2 Sekunden rot blinkt. HUD oben: `FIX 1/3  4.2` (erfüllt / alle,
  Sekunden bis zur nächsten Frist).
- **Gate:** `tests/test_future_room.c`. Wer genau die Eingaben des zukünftigen Ichs spielt, erfüllt jeden
  Fixpunkt im selben Frame und schließt die Schleife mit SYNC 100 %. Wer nichts tut, löst genau bei der
  ersten Frist ein PARADOX aus, und der Raum steht wieder am Anfang. Der Raum ist deterministisch.
- **Offen, zum Spielen:** Ob 2 Sekunden Spielraum (`TR_FIX_SLACK`) fair sind, ob die Bot-Zukunft zu schnell
  ist, und ob man sein zukünftiges Ich in Teil 1 gut genug lesen kann.

