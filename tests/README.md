# TŒRN am Gerät auf Dauerlast testen

## Ziel und Bedienung

Geplant ist ein lokaler Teststand im Ordner `tests/`. Gerät anschließen, lokalen Starter öffnen, im Browser TŒRN und die gewünschten Tests auswählen und starten. Der Starter öffnet die Seite auf localhost. Ein lokaler Prozess übernimmt USB-Audio, MIDI, serielle Diagnose und die Zeitmessung. Dadurch kann der Browser geschlossen und während eines laufenden Tests wieder geöffnet werden.

Ein ausgewähltes Profil läuft **90 Minuten** nach erfolgreichem Vorabcheck. Alle drei nacheinander dauern 4 Stunden 30 Minuten zuzüglich Einrichtung. Ein kurzer Probelauf prüft Verkabelung, Pegel und Geräteauswahl vorab und wird separat ausgewiesen.

## Vorhandene Bausteine

- [USB-Dauertest](../tools/soak.py) unterstützt bereits 5.400 Sekunden, liest Firmware, PLAY und MIDI-Overruns, schreibt JSONL und einen Bericht. Mit Debug-Firmware kommen unter anderem Loop-Stalls, I²C-Fehler, Clock-Fortschritt und verlorene PPQN-Flanken hinzu. Der vorhandene Test setzt laufendes Playback voraus.
- [Audioanalyse](../_debug/analysis/audio_quality.py) zeichnet echtes USB-Audio auf und vergleicht es mit einer Referenz. Für den Langlauf ist eine fortlaufende Auswertung in kurzen Blöcken vorgesehen.
- [Gerätesteuerung](../tools/toern-mcp/remote.py) und [frühere CH11-Messungen](../tools/toern-mcp/PERFORMANCE.md) bilden die Grundlage für Einrichtung und Lastprofil. Die vorhandenen [MIDI-Clock-](../_debug/tests/test_midi_clock_following.py) und [Analog-Clock-Tests](../_debug/tests/test_analog_clock_input.py) bleiben schnelle Firmwaretests.

## Laufprofile

| Auswahl im Browser | Aufbau und Messung |
|---|---|
| TŒRN als MIDI-Master | TŒRN gibt 125 BPM vor. Der Rechner empfängt die Clock und prüft Transport, Pulszahl, Pulsabstände und Drift gegenüber dem Audio. |
| TŒRN als MIDI-Slave | Der Testprozess sendet Start und eine MIDI-Clock mit 24 Pulsen pro Viertel. Er protokolliert eigene Sendeverspätungen und vergleicht den erwarteten Beat mit den Transienten im USB-Audio. |
| TŒRN als PPQN-Slave | Der kabelgebundene Kopfhörerausgang des Mac speist CLOCK IN (J26) über den linken Kanal. [Pulsgenerator öffnen](ppqn.html), orange EXT und PQ-I +4 wählen. Der 12-Sekunden-Vorabcheck sendet 100 Pulse. Der Eingang ist für 3–5 V spezifiziert. Ob der Ausgang genügend Pegel liefert, muss am konkreten Aufbau geprüft werden. Bei unzuverlässiger Erkennung einen Audio-zu-Trigger-Wandler einsetzen. Die USB-Audioaufnahme verwendet TŒRN als separaten Eingang. Für genaue Driftmessungen zwischen beiden Audiogeräten deren unabhängige Sample-Clocks berücksichtigen oder die ausgegebene Referenz mitaufzeichnen. |

**Gemeinsame Last:** Ein festes, wiederholbares Testpattern mit KIT 1, 125 BPM, dichten Sechzehnteln, gleichzeitigen Sample-Stimmen, dreistimmigen CH11-Akkorden, Reverb, Delay und Filtermodulation. Ein klarer Anschlag auf festgelegten Steps dient der Zeitmessung. Pattern, Belegung, Effektwerte und Kit-Kennung werden mit dem Lauf versioniert. Die Referenz muss musikalische Transienten und Effektausklänge berücksichtigen.

## Ablauf und Auswertung

1. **Vorbereiten.** Serienport, MIDI-Port und Stereo-USB-Audio explizit auswählen. Firmwarestand, Clock-Modus, Empfang, Audiopegel und verfügbare Diagnose abfragen. Vor dem Laden des Testpatterns Nutzerzustand sichern, temporären Testplatz verwenden und Wiederherstellung auch nach Abbruch ermöglichen.
2. **Laufen lassen.** Die Seite zeigt Restzeit, aktuellen Clock-Verlauf, Audiopegel und Fehlerliste. Der Prozess zählt Pulse sowie erwartete Audio-Anschläge, misst Jitter und Drift und schreibt Messwerte fortlaufend auf die Platte. CPU-Spitzen und interne Fehlerzähler werden erfasst, soweit die Firmware sie bereitstellt. Computer-Ruhezustand und Verlust von Messdaten werden als Unterbrechung protokolliert.
3. **Fehler anhören.** Für jeden neuen Vorfall Zeitpunkt, Messwert, Grenzwert und betroffene Quelle speichern. Ein Ringpuffer liefert fünf Sekunden Stereo-WAV vor und nach dem Ereignis. Nahe Ereignisse teilen einen Clip. Bei abgerissenem USB-Audio bleibt der bis dahin empfangene Ausschnitt erhalten. Aufnahmefehler des Rechners getrennt von beobachteten Gerätefehlern ausweisen.
4. **Bewerten.** Grün bedeutet volle 90 Minuten mit vollständigen Pflichtmessungen innerhalb der Grenzen. Rot gilt beispielsweise bei unerwartetem PLAY-Stopp, bestätigtem fehlendem Beat, MIDI-Overrun oder reproduzierbarem Audioaussetzer. Gelb bedeutet unvollständig oder prüfbedürftig, etwa bei Host-Aufnahmelücke oder fehlender Pflichtmessung. Jitter- und Audio-Grenzen zunächst je Aufbau kalibrieren, vor dem Langlauf festschreiben und im Bericht ausgeben. Zusätzliche Debug-Werte getrennt ausweisen, damit reguläre Firmware mit den externen Pflichtmessungen getestet werden kann.

## Umsetzung und Abnahme

Alle neuen Bestandteile liegen unter `tests/`: lokaler Starter, Weboberfläche, Testprofile, Pattern, Auswertung und `results/<lauf>/` mit Bericht, Messdaten und abspielbaren Fehlerclips. Vorhandene Geräteprotokolle wiederverwenden. Implementierungsreihenfolge: zuerst Master samt USB-Audio und Bericht, dann MIDI-Slave, danach PPQN mit externer Referenz. Abschließend jedes Profil einen vollen Lauf ausführen. In separaten kurzen Kontrollläufen Clock-Ausfall, fehlenden Audio-Anschlag und Abbruch der Host-Aufnahme gezielt auslösen und Ampel, Clips sowie Wiederherstellung prüfen.
