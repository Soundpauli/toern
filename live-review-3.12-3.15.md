# TŒRN 3.12 bis 3.15 im Live-Betrieb

Die drei priorisierten Fixes wurden anschließend in `25f30b89` umgesetzt und auf einem TŒRN mit Standard-Panel und 32 Spalten geprüft. [Ergebnisse des Gerätetests](docs/tests/hardware-25f30b89.md)

**Die Sparse-Bank lohnt sich. Vor einem Live-Release würde ich Fast-Record, Page-Paste und den Pattern-Writer korrigieren.** Beim Aufnehmen kann 3.15 einen Trigger verlieren oder eine andere Stimme löschen. Beim Einfügen einer Seite kann die Firmware gleichzeitig Sequencer und Audio-Update sperren, während sie die Bank wiederholt durchsucht. Beide Probleme bleiben auch bei einem vollständig im ITCM laufenden Cursor bestehen.

Die geprüfte Basis ist die reguläre Beta 3.12 (`bd0754e1`, Katalog `02d311a3`), der Zwischenstand die letzte Beta 3.13 (`ecd1aca1`, Katalog `f6758730`), das Ziel die Beta 3.15 (`c923a8ac`, Katalog `e0bf27c8`). Auf diesem Main-Verlauf gibt es keinen eigenen 3.14-Release. Der separate Branch `debug/field-3.12` enthält zusätzliche Diagnostik. Die mitgelieferte `big-changes.md` beginnt erst bei `f6758730`. Der vollständige Katalog-zu-Katalog-Vergleich umfasst **25 Commits, 210 Dateien, +13.669/−2.652 Zeilen**. Davon entfallen 81 Dateien auf PlatformIO, 49 auf Tests, 49 auf Dokumentation und 31 auf Tools.

## Was beim Spielen zuerst auffällt

| Priorität | Auslöser und Befund in 3.15 | Änderung mit dem größten erwarteten Nutzen |
|---|---|---|
| 1 · reproduziert | **Fast-Record/CLEAR bzw. SYNC.** Bei einer fremden Stimme allein am Ziel lehnt `placeTrigger` den Trigger ab. Liegen beide Stimmen dort und die aufgenommene ist fokussiert, kann die fremde Note verschwinden. Bei voller Bank kann die Funktion Erfolg melden, obwohl der Trigger fehlt. Auch auf leerem Ziel kam Velocity 100 statt der angeforderten 73 an. Die Aufnahme kann trotzdem laufen. | Kapazität nach Abzug der zu ersetzenden Noten vorab prüfen. Dann genau die Zielstimme entfernen und den fertigen `Note` in einem einzigen geprüften `noteBankPut` schreiben. Einen abgelehnten Trigger am Gerät anzeigen. [Trigger](platformio/src/toern_fast_record.h#L19) · [Feldschreibzugriff](platformio/src/toern_note_store.h#L249) · [Aufnahmestart](platformio/toern_record.ino#L225) |
| 1 · Codepfad belegt | **Paste während PLAY.** DRAW ruft für jede Zielzelle `noteBankEraseCell` unter `StateGuard` auf. Eine leere 32×16-Zielseite und 512 Noten auf anderen Seiten ergeben **262.144 Vergleiche**, noch vor Einfügen und Metadaten. Im lokalen Clipboard bleibt auch `updateLastPage()` innerhalb der Sperre. Der Guard maskiert Audio-Software-IRQ und PIT. Bei zu wenig Kapazität ignorieren lokales Paste und A–H-Copy fehlgeschlagene Inserts. Die Zielseite kann nur teilweise ankommen. | Endgröße vorab prüfen. Eine sortierte Zielbank außerhalb der Sperre aus altem Inhalt und Clipboard zusammenführen. Aktive Bank und zugehörige Metadaten in einem kurzen Commit veröffentlichen. Bei Platzmangel die bestehende Seite erhalten. [Lokales Paste](platformio/toern.ino#L11585) · [A–H](platformio/toern_pattern_slots.ino#L1574) · [Guard](platformio/src/toern_audio_runtime.h#L15) |
| 1 · Nebenläufigkeitsrisiko | **Paint, Fast-Record und Live-MIDI während eines internen Timerticks.** Der Store verschiebt beim Insert oder Erase bis zu rund 4 KiB per `memmove`. Beispielsweise rufen DRAW und `placeLiveGridNote` diese Routinen auf der lesbaren Bank auf. Der PIT kann mitten in der Verschiebung lesen. Die lokale Veröffentlichung von `lastPage` alleine schützt die Noten nicht. Denkbare Folge sind ausgelassene, doppelte oder falsche Trigger. | Kleine Einzel-Edits konsistent gegenüber dem tatsächlichen Leser veröffentlichen, große Änderungen abseits der Live-Bank vorbereiten. Event-Reihenfolge bei interner, DIN- und Analog-Clock prüfen. [Insert/Erase](platformio/src/toern_note_store.h#L117) · [Live-MIDI](platformio/toern.ino#L684) · [Timer](platformio/toern.ino#L5714) |
| 1 · am Host gemessen | **Speichern von Akkorden/gestapelten Stimmen.** Der kooperative Writer begrenzt das I/O pro Tick auf 512 Byte. Für jedes einzelne TNOT-Byte sucht er erneut ab Bankanfang und für jeden besuchten Eintrag erneut die Primärnote. Ohne SD-Hardware brauchte der langsamste Tick bei 512 Einzelnoten 0,028–0,029 ms, bei 512 Noten mit acht Stimmen je Zelle **26,5–27,2 ms** in drei direkten Wiederholungen. Währenddessen wartet der nächste Vordergrunddurchlauf für Panel und MIDI. | Den unveränderlichen Snapshot mit fortlaufenden Record- und Feldindizes serialisieren. Der niedrigste Kanal steht in jeder sortierten Zellgruppe bereits zuerst. Ein 512-Byte-Block muss bei einem Teilwrite mit dem gültigen Offset fortgesetzt werden. [Writer](platformio/src/toern_pattern_io.h#L194) · [Extrasuche](platformio/src/toern_pattern_io.h#L228) |
| 1 · reproduziert | **Speicherverifikation.** Eine gespeicherte Datei mit einem fehlenden letzten TNOT-Byte war für denselben Streaming-Reader im Prüfmodus gültig und beim Laden mit Zielbank ungültig. Der Writer nutzt beim Verifizieren die erste Variante. Auch `validPatternFile` prüft nur bis zum Legacy-/Pitch-Ende. Damit kann eine als verwendbar bewertete Datei die Auswahl eines nutzbaren Backups verhindern. | Denselben vollständigen Formatprüfer für Schreiben, Recovery und Laden verwenden, einschließlich Record-Anzahl, Bankgrenze und Endposition. [Reader](platformio/src/toern_pattern_io.h#L82) · [Verifikation](platformio/src/toern_pattern_io.h#L199) · [Dateiprüfung](platformio/toern_fileoperations.ino#L52) |
| 2 · Codepfad belegt | **Dichte Sequencer-Steps, besonders VMOD.** Im normalen Sparse-Pfad sucht `playNote` denselben Step für jede der 16 Zeilen neu und läuft jedes Mal über dessen Einträge. VMOD kann bei 15 aktiven Stimmen bis zu **240 Voice-Lookups pro Tick** ausführen. Hinzu kommen Triggerarbeit, temporäre Zeilenpuffer und `appPerformanceGrid()` je Zeile. Mehrfachnoten können die tatsächliche Polyphonie erhöhen. | Grid einmal nach dem Bankwechsel binden. Normale Steps in Sortierreihenfolge einmal durchlaufen. In VMOD pro unterschiedlichem Quellstep einen Bereich bestimmen und Zeilen-/Stimmenmasken nutzen. Reihenfolge von Probability, Glide, Fill, SCRIBE und Note-offs in einem Ereignisvergleich sichern. [Step-Pfad](platformio/toern.ino#L10577) · [Lookup](platformio/src/toern_note_store.h#L72) |
| 2 · Codepfad belegt | **Editieren, COLOR/EASY und Voice-Metadaten.** Paint/Unpaint berechnen Voice-Längen und Seitenbelegung neu. Bis zu 4.096 Zellabfragen suchen auf weitgehend leeren Seiten immer wieder in der Sparse-Bank. EASY und Teile des VMOD-Renderings suchen denselben Step mehrfach. Der A–H-Page-Copy baut Voice-Metadaten sogar nur aus der Primärnote einer Zelle auf. Zweitstimmen können in der zwischengespeicherten Voice-Maske fehlen. | Seiten- und Voice-Masken in einem Durchlauf über höchstens 512 Records bilden. Die sichtbaren Step-Bereiche je Frame wiederverwenden. Zweitstimmen bei Copy, TUNE-Guides und der Kanal-Neuzuordnung alter Looper-Kits abdecken, die teils nur die angezeigte Zelle lesen. [Seiten](platformio/toern.ino#L12649) · [EASY](platformio/toern_ui.ino#L1444) · [Copy-Metadaten](platformio/toern_pattern_slots.ino#L1596) · [Looper](platformio/apps/looper/kit.h#L255) |
| 2 · echte Kompatibilitätsgrenze | **Ältere Sets mit mehr als 512 Noten je Buchstabe.** Zuvor standen 4.096 Zellen zur Verfügung. 33 Steps mit je 16 Noten ergeben bereits 528. Manuelles Laden verwirft so ein Pattern, bei fehlgeschlagenem Autoload wird die Live-Bank geleert. DRAW ignoriert an mehreren Stellen den Rückgabewert bei voller Bank. Die vier mitgelieferten SD-Beispiele haben im Legacy-Präfix 19, 26, 26 und 31 Noten. | Die tatsächlich verwendeten Set-Dateien vor einem Update offline zählen. Bei voller Bank explizites Feedback und atomare Mehrfachaktionen. Wenn die eigenen Sets die Grenze reißen, die Bankkapazität anhand dieser Verteilung dimensionieren. RAM2 bietet dafür Spielraum, die Kosten der aktuellen Such- und Kopierschleifen steigen aber mit. [Loader](platformio/toern_fileoperations.ino#L580) · [Fehlerpfad](platformio/toern_fileoperations.ino#L672) · [DRAW](platformio/toern.ino#L11411) |

### Weitere Grenzen im Live-Pfad

- **Dateibasierte Sample-Vorschau ist ein älteres Risiko, das bis 3.15 besteht.** Der direkte WAV-Pfad liest 512 Byte innerhalb von `AudioStream::update()`, beim Headerübergang ggf. erneut, und schließt die Datei dort. Ein Audio-Block bei 128 Samples und 44,1 kHz hat rund **2,90 ms**. Die Ganzdatei-Vorschau aus RAM umgeht diesen I/O-Pfad. Für die verbleibenden Aufrufer hätte ein im Vordergrund gefüllter Ringpuffer Vorrang vor weiterem UI-Flash-Tuning. [Aufruf](platformio/toern_sample.ino#L246) · [Audio-Callback](platformio/src/play_sd_wav_preview.cpp#L282)
- **MODULR und USB-Mixer.** 50 statt 25 kHz reduziert die nominale Buszeit. Ein vollständiger Scan liest Status und Zähler aller vier Encoder. Schon 324 SCL-Takte entsprechen 6,48 ms auf MODULR bzw. 3,24 ms bei 100 kHz auf Standard, vor Zusatztransaktionen und Clock Stretching. Geteiltes INT, Kontextwechsel, synthetische Turns oder das 16-ms-Fallback lösen solche Scans aus. Der Fader-Poller bleibt im ITCM und liest einen ADC pro berechtigtem Durchlauf. Vier bewegte Fader brauchen mindestens vier Durchläufe. Bei aktiver MIDIMAP endet die Eingabeschleife nach der ersten ausgeführten Aktion, trotz eines Lesebudgets von 16. Längere Vordergrundpausen stauen daher gerade Faderbewegungen und Releases. [Encoder](platformio/toern.ino#L6027) · [Fader](platformio/toern.ino#L5227) · [MIDIMAP](platformio/apps/midimap/app.cpp#L162)
- **Aufnahme, Persistenz und USB-Dateitransfer.** ON1 schreibt direkt in den reservierten Sample-Slot und publiziert vor dem Downbeat. Das verbessert den musikalisch entscheidenden Zeitpunkt. Das Take-Archiv schreibt und verifiziert im Vordergrund auch während PLAY. Eine zweite Aufnahme auf dieselbe Stimme kann bis dahin gesperrt sein. 2-KiB-Portionen begrenzen die Datenmenge. Langsame Karten bestimmen die Wartezeit. Der ältere allgemeine serielle PUT-Pfad entfernt das Ziel vor vollständigem Empfang und wartet bis zu 60 s je I/O-Timeout. Die neuen FLASHMEM-Markierungen ändern diese Eigenschaften nicht. [Take-Writer](platformio/toern_sample.ino#L1672) · [Aufnahmefreigabe](platformio/toern.ino#L3039) · [PUT](platformio/toern_sd_serial.ino#L361)
- **Lautsprecherbetrieb.** Phantom Bass rechnet pro aktivem Stereokanal und Sample drei Biquads, eine Division, nichtlineare Harmonische und Sättigung. Bei 44,1 kHz sind das rund 264.600 Biquad-Durchläufe/s. Jeder aktive Stream fordert einen Ausgabeblock aus dem 96er-Pool an. Bei Allokationsfehler reicht er das trockene Signal durch. Bei SPKR OFF entfällt die Sample-Schleife. Codec-BASS ist ein eigener SGTL5000-Effekt, USB wird vor Phantom Bass abgegriffen. Der vorhandene Klangtest prüft Harmonische und Bypass. CPU-Spitzen und Pool-Reserve am Gerät bleiben offen. [Kernel und Bypass](platformio/src/toern_phantom_bass.h#L21) · [Audiograph](platformio/audioinit.h)
- **FIREWORK betrifft ein anderes Profil.** Es pausiert den Sequencer, zeichnet mit 60 statt 30 fps, verwendet feste Rocket-/Burst-Pools und kann bis zu sechs Sekunden im Preview-Slot aufnehmen. Der Silence-Chop durchsucht die Aufnahme synchron und kopiert bis zu acht Slices. Im aktivierten Profil kann die Bedienung beim Beenden einer langen Aufnahme warten. Beide empfohlenen Standard-/MODULR-Builds führen FIREWORK nicht aus. [Chop](platformio/toern_record.ino#L542) · [Profile](platformio/platformio.ini)
- **Speicherplatz und Ausführung.** Die Einstellungen COLOR und BASS lösen EEPROM-Persistenz beim Einstellen bzw. Wiederherstellen aus. Die per Sample laufende Bassbearbeitung schreibt kein EEPROM. Die Notenbanken liegen in RAM2, Kopier-/Undo-Scratch in PSRAM, nummerierte Pattern auf SD. Das sind getrennte Kosten von Codeausführung aus Flash. [BASS-Einstellung](platformio/toern_menu.ino#L3653) · [Bankdeklaration](platformio/toern.ino#L1120)

## Speichervergleich aus frisch gelinkten ELFs

Alle Zahlen in Byte. Gleiche lokale Toolchain für alle Stände, Teensy-Plattform 6.0.0, Framework 1.62, ARM-GCC 15.2.1, 816 MHz, `TEENSY_OPT_SMALLEST_CODE`, jeweilige empfohlene App-Auswahl. `.text.code` umfasst direkt im Flash ausgeführten Code einschließlich Startup. Das gesamte Flash-Abbild enthält zusätzlich den beim Start ins ITCM kopierten Code. „Bis Bankgrenze“ ist das Padding der acht 32-KiB-ITCM-Bänke. „RAM1 frei“ ist der Linkerwert für lokale Variablen, keine gemessene Stackreserve.

| Firmware | Modell | Flash direkt (.text.code) | RAM1-Code | Bis Bankgrenze | RAM1-Daten | RAM1 frei | RAM2 belegt | RAM2 frei |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| 3.12 | Standard | 183136 | 254920 | 7224 | 233984 | 28160 | 410368 | 113920 |
| 3.12 | MODULR | 183976 | 257304 | 4840 | 234112 | 28032 | 410368 | 113920 |
| 3.13, letzter Stand | Standard | 198788 | 256296 | 5848 | 238048 | 24096 | 422464 | 101824 |
| 3.13, letzter Stand | MODULR | 199796 | 258744 | 3400 | 238176 | 23968 | 422464 | 101824 |
| 3.15 | Standard | 212796 | 259160 | 2984 | 238368 | 23776 | 245824 | 278464 |
| 3.15 | MODULR | 213740 | 261592 | 552 | 238496 | 23648 | 245824 | 278464 |
| 3.15, Platzierungsversuch | Standard | 210812 | 261144 | 1000 | 238368 | 23776 | 245824 | 278464 |
| 3.15, Platzierungsversuch | MODULR | 213636 | 261800 | 344 | 238496 | 23648 | 245824 | 278464 |

**Von 3.12 bis 3.15** wächst der direkt im Flash ausgeführte Abschnitt um 29.660 Byte auf Standard und 29.764 auf MODULR. Die RAM1-Reserve sinkt jeweils um 4.384 Byte. RAM2 gewinnt netto **164.544 Byte**, davon 176.640 allein von 3.13 auf 3.15. Die neun neuen Notenbanken benötigen 36.882 Byte einschließlich Zähler. Die gelinkte PSRAM-Belegung sinkt von 16.624.064 auf 16.606.080 Byte. Die separate Flash-Datensektion `.text.progmem` beträgt bei allen sechs Release-Builds 2.952 Byte. Weniger RAM2-Belegung schafft keine zusätzliche ITCM-Bank. Eine neunte würde weitere 32.768 Byte RAM1 beanspruchen und mit den aktuellen Daten auf beiden Modellen die Reserve überziehen.

**Welche Funktionen tatsächlich den Ausführungsort wechselten.** Im Vergleich gleichnamiger eindeutiger MODULR-ELF-Symbole wanderten bis zur letzten 3.13 `appApplyPanelTurn`, `defaultSettingValue`, `drawFilterCheck`, `drawIndicator`, `drawNoSD`, `drawPages`, `drawVerticalSlider`, `serviceKitSave`, `setFilterDefaults` und `toggleCopyPaste` von ITCM nach Flash. Dazu kamen neue Flash-Funktionen etwa für Grid-Aktionsdispatch, MIDIMAP-Service/Feedback, USB-Host-Tick, Take-Persistenz, Batteriedienst und Subpattern-Helfer. Umbenannte, eingebettete und neu hinzukompilierte Funktionen erklären, warum eine Zählung von FLASHMEM-Zeilen keine Bytebilanz ergibt.

Von der letzten 3.13 auf 3.15 wechselten **genau sieben gleichnamige Symbole** von ITCM nach Flash auf MODULR. Vier davon sind administrative Transferkommandos (`sdSerCmdGet`, `sdSerCmdPut`, `sdSerCmdGetPat`, `sdSerCmdPutPat`). Die anderen sind **`paint` (888 Byte), `unpaint` (460) und `drawCursor` (646)**. Der Cursor gehört zum normalen Grid-Refresh. `playNote`, `updateNeoSliderVolume` auf MODULR und der DSP-Einstieg `AudioEffectPhantomBass::update` liegen im Release im ITCM. Ein Flash-Fetch kann vom Instruktionscache bedient werden. Aus der Adresse allein lässt sich keine Eingabeverzögerung in Millisekunden ableiten.

### Eine kleinere Flash-Belegung, die auf beiden Profilen linkt

In einer isolierten 3.15-Quellkopie habe ich die Attribute von `paint`, `unpaint` und `drawCursor` entfernt. **Standard braucht dafür keinerlei Ersatzverschiebung.** Auf MODULR habe ich nur Code des einmal beim Start gelesenen `/controls.json` für `ConfigReader::binding` und `ConfigReader::parse` einschließlich ihrer Lambda-Körper ins Flash gelegt. Beide ELFs enthalten die drei Bedienfunktionen einschließlich der abgetrennten Paint-Funktionskörper im ITCM. Beide enthalten dieselben sechs empfohlenen Apps. Die vier Transferhandler liegen weiter im Flash.

Der Versuchsaufbau ist mit dem Teensy-4.1-Linkerskript reproduzierbar. Nur für `teensy41-modulr` eine lokale Kopie von `imxrt1062_t41.ld` als `board_build.ldscript` wählen. Die folgende Auswahl gehört in den Abschnitt `.text.code` direkt nach `*(.flashmem*)`.

```ld
*(.text.*ConfigReader7binding* .text.*ConfigReader5parse*)
```

Der Versuch spart **1.984 Byte** direkt ausgeführten Flash-Code auf Standard und **104 Byte** auf MODULR. Die RAM1-Stackbudgets bleiben gleich. Die 344 Byte bis zur nächsten ITCM-Bank auf MODULR sind für weitere Features knapp. Für mehr Reserve bietet sich der restliche Boot-Parser an, sobald der zusätzliche Flash-Bedarf gegen einen konkreten Live-Pfad abgewogen ist. Für eine dauerhafte Umsetzung würde ich die Parseraufgaben im C++-Quelltext explizit platzieren und die ELF-Sektionen beider Profile beim Build prüfen. Die Symbolnamen-Auswahl im Versuch hängt am Compiler. Dies ist ein Link- und Platzierungsnachweis. Ein Timinggewinn ist noch zu messen.

## Änderungen in Entwicklungsreihenfolge

Die Ausgangsversion 3.12 brachte bereits Slider-Polling im ITCM, MIDI-Eingangserholung bei Overrun, das Festhalten kurzer Tastendrücke über SD-Pausen und fünf empfohlene Apps. Diese Eigenschaften sind die Vergleichsbasis. Der Katalog behält über den Vergleich hinweg 3.05 als Default.

| Commit | Änderung |
|---|---|
| `df88e69a` | USB-Dauertest für laufendes Playback mit Zeitprotokoll, Transport-/Clockfortschritt und Fehlerzählern. Umfang hängt von den Diagnosefunktionen des Builds ab. |
| `b63c7c6f` | Konfigurierbare DRAW-/SINGLE-Bedienung. Encoderrollen, Tastenbilder, Release-/FN-Aktionen und Feedback kommen aus Tabellen. PlatformIO erzeugt die eingebauten Defaults aus JSON. Beim Boot kann eine gültige SD-Konfiguration sie ersetzen. CONTROL-Präferenz und Wizard/Handbuch werden an die neue Bedienung angepasst. |
| `c0b5190b` | Optionale SMCMIX-App für USB-Mixer mit Fadern, Mute/Solo-/Transport- und Panelaktionen. Eigene Profile, App-API und Geräte-/Webdokumentation. |
| `9f155621` | SMCMIX erhält Navigation für Filter und Menüs sowie kontextabhängige Regler. |
| `e7e1f929` | Inventar blockierender Wartepfade und Plan für Live- und Hardwaretests. |
| `2233fd9e` | Aufnahmeziel beim Armen festhalten, ON1 am Downbeat vorbereiten, Previewfehler beenden, Mixerturns dem richtigen Filterkontext zuordnen. DIN-Realtime-Pulse bereits am UART-Empfang ableiten, Ausgangsnachrichten als Ganzes einreihen, Platz für Releases und Fehlerzähler vorsehen. Seitengains gebündelt anwenden, Batterie-ADC in Einzelschritten abfragen, Playback-Checkpoints standardmäßig aus. MODULR-Panel auf 50 kHz. |
| `85175720` | I2CSTAT zeigt die tatsächlich konfigurierte externe Busfrequenz an. |
| `27e54e0f` | ON1 nimmt direkt in den reservierten Slot auf und publiziert vor dem ersten erneuten Trigger. Release-Rampe beim Samplewechsel, NEW-/Cancel-Feedback per Zeitstatus, Wiederholungen bei fehlender SD pro Durchlauf getaktet. Encoder über gemeinsames INT mit Fallback scannen, USB-Eingangsbereinigung begrenzen. |
| `43bafb33` | Erste 3.13-Firmware. Lokale USBHost_t36-Anpassung für Root-Port-Wiederanlauf, nichtblockierende MIDI-Ausgabe mit 1.024-Paket-Puffer und Diagnose. Launchpad/Mixer berücksichtigen Ausgangskapazität und Disconnect. Fader-Overlay, Take-/SP0-Persistenz und Kit-Writes in portionierten Jobs. |
| `dfc1eabf` | Firmware-Wizard zeigt auf die erste Beta 3.13. |
| `430edaee` | MIDIMAP mit browserbasiertem MIDI-Learn, Dateiformat, Mapping-Aktionen, USB-Serial-Übertragung und verifiziertem SD-Installieren samt Backup. Neuer Map-Editor und eigene Buildvarianten. |
| `4862bcfd` | Gemeinsames Web-Layout und lesbare Beschriftungen der Mapping-Felder auf kleinen Bildschirmen. |
| `336ec883` | MIDIMAP unterstützt Encoderdrücken/-drehen, Touch/FN, Grid, Seiten, Transport und Pitchbend als Schalter. Getrennte gehaltene Quellen, Schaltschwellen mit Hysterese, englischer Editor. |
| `cde1084a` | Eigenständige SMCMIX-App durch MIDIMAP mit eingebautem SMC-Mixer-Preset ersetzt. MIDIMAP gehört zu beiden empfohlenen Builds, startet deaktiviert. Konfigurationsdatei/Backup können eigene Controller zuordnen. |
| `b5a67ddf` | Katalog aktualisiert beide empfohlenen App-Sätze auf MIDIMAP. |
| `18ed36f2` | Physische Seitenwahl in DRAW/SINGLE braucht zwei Rastungen. Synthetische Turns und absolute Seitenwerte behalten eigene Semantik. |
| `bded784a` | Katalog auf die Zwei-Rastungs-Version aktualisiert. |
| `9461be30` | Normales Weiterdrehen überspringt leere Seiten anhand der Belegungsmaske. FN+E3 erreicht auch leere Seiten. |
| `db63657a` | FN-Schnellfilter standardmäßig auf E1, Samplerichtung auf E4, mit cyanfarbener Anzeige und Richtungsfeedback. Abweichende Filterzuordnung wird berücksichtigt. |
| `9943eed2` | A–H besitzen feste RAM2-Banken und eine zusätzliche Leerbank. Belegung der Patternfamilie aus `.sub`-Helfer, RAM-Masken und kooperativem Nachladen. Selektor/Launchpad zeigen Seite, Vorschau und ungespeicherte Belegung, schützen vor versehentlichem Paste. Full-Mute hält den Grid-Kontext und friert Regler ein. USERMUTE-Maske und P-MODE-Bedienung überarbeitet (OFF/ON/NEXT, PAGE/GLOB, SONG aus der App). Looper übernimmt den gemeinsamen Voice-Pegel 0–16, vermeidet doppelte Pegelskalierung und löscht NO INPUT bei zurückkehrendem Signal. |
| `3365b23b` | Beta-Wizard auf die Fassung mit A–H-/Selektoränderungen aktualisiert. |
| `ecd1aca1` | Wechsel während PLAY veröffentlicht die gewählte Seite und Bank ohne Notenkopie. Der temporäre Grid-Kontext darf einen inzwischen erfolgten Bankwechsel beim Verlassen nicht rückgängig machen. UI und Simulator folgen der gewählten Seite. |
| `f6758730` | Katalog auf den letzten 3.13-Fix aktualisiert. Hier steht auch der Branchzeiger `fixer-notenspeicher`. |
| `c923a8ac` | Firmware 3.15 vereint den Sparse-Store, Dateierweiterungen, Audio-/UI-Änderungen und FIREWORK. Einzeldetails unten. |
| `e0bf27c8` | Beta-Katalog, Versionsmetadaten und Release-Test auf 3.15 aus `c923a8ac` aktualisiert. |

### Funktionsumfang des 3.15-Commits

- **Noten und Editing.** Sortierte 8-Byte-Records mit Step, Zeile, Kanal, Velocity, Probability, Condition und MIDI-Pitch. Maximal 512 pro A–H-Bank. Mehrere Stimmen dürfen denselben Ort belegen. Boot initialisiert die Zähler von Live-, Scratch- und Subpattern-Banken. DRAW und SINGLE setzen/löschen gezielt Stimmen, Image-Modus ersetzt die angezeigte Note. Fokus, EASY-Heimatzeile, MIDI-Aufnahme, Glide, Fill, App-Controller, Shift, Clipboard/Undo und Companion-Generierung werden auf die neuen Zugriffe umgestellt. Companion kann Stimmen überlagern und weicht bei derselben Stimme um bis zu vier Zeilen aus. AGENT-Performance-Grids unterstützen weiterhin den dichten Pfad. LOOPER, TUNE und SCRIBE lesen Noten als Werte. SCRIBE löst ausstehende Anschläge über Zeile, Stimme und Pitch auf.
- **Pattern-Dateien, USB und Simulator.** Auf SD bleibt die niedrigste Kanalnummer je Zelle im alten Noten-/Settings-/Pitch-Präfix. Nach der optionalen TSUB-Kennung enthält TNOT v1 die weiteren Stimmen. Alte Leser können nur das Präfix wiedergeben. GETPAT, PUTPAT und PUTSUB verwenden ein RAM-Bild mit BPM, 20.494 Byte Basis und optionalem TNOT. Staging, Kapazitätschecks und USB-Rollback wurden ergänzt. Simulator, Library, Pattern-Import/-Export, Autogen, Random, Looper und Anzeige übernehmen den Sparse-Store. Die generierten Menü-/Versionsdaten wurden aktualisiert. Die Unterschiede zwischen Verifikation und echtem Dateiladen stehen oben.
- **Cursor und Eingabe.** CURSOR hat NORM, CHNR und COLOR am EEPROM-Offset +19. COLOR betont die Stimme unter dem Cursor in FULL/EASY/SINGLE, behält die markierte Zeile bei Mute und das Seitenoverlay bei. Setup-Wizard und Simulator kennen den dritten Wert. Wechsel von der Eingangszeile zur ersten Stimme lädt wieder deren eigenen Pegel in den Encoder. Der FN-Schnellfilter an E1 dreht im Uhrzeigersinn auf.
- **Audio und Settings.** Stereo-Phantom-Bass vor I2S bei aktivem Speaker-Amp. Kopfhörer/Line am selben Codec hören den Effekt in diesem Zustand ebenfalls. Der USB-Mix bleibt trocken. VOLUME → BASS (ID 75, EEPROM +70, Default OFF) steuert den Codec-Bass bei ausgeschaltetem Speaker-Amp. Zusammenspiel mit HF-CUT und Aufnahme-/Monitor-Umschaltung angepasst. SETS schreibt V4 mit Bass-Byte und liest V2/V3 mit Bass OFF.
- **FIREWORK.** Eigenes Buildflag, Einzelprofil und Aktivierung im kapazitiven No-USB-Host-Profil. Raketen, Ausbrüche mit zyklischen Sample-Stimmen 1–8 und zeitweilige 2027-Anzeige. E1 steuert Rate/Aufnahme, E2 die Salve, E4 oder Touch 1 beendet die App. Nach Stille geschnittene Takes werden als Voice-Samples gespeichert. Kein Eintrag im empfohlenen Wizard-App-Satz.
- **Tooling und Dokumentation über beide Etappen.** Firmware-Builder prüft USB-Host-Abhängigkeiten für MIDIMAP, aktualisiert App-Katalog, Defaults und Snapshot-Metadaten. Neuer Web-Editor unter `tools/map`, gemeinsames Theme, Soak-Skript, native Looper-Simulation und Release-/Setup-Tests. Handbuch, Devdocs und Bedieninventare decken Belegung, Audio, Panel/Pinbelegung, Clock, Apps, SD, Einstellungen, USB-Transfer und Live-Prüfung ab. Die vollständige Dateiliste mit Zeilensummen steht im Anhang.

## Prüfergebnisse und Abnahme am Gerät

Die sechs unveränderten Release-Builds und die zwei Platzierungsversuche wurden separat aus Git-Quellkopien für Standard und MODULR gelinkt. Die 3.15-Speicherzahlen decken sich mit der Branch-Notiz. Die empfohlene App-Auswahl wurde in beiden Release- und Versuchs-ELFs separat geprüft. Es wurde kein Gerät geflasht oder vermessen.

Der zusätzliche Fast-Record-Test nutzte echte `NoteGridView`-, `NoteBank`- und `placeTrigger`-Implementierungen, Voice 1, Seite 1, Ziel (1,2), Velocity 73. Im Fall „beide“ lagen Voice 1 und 2 am Ziel, Fokus 1. Im Fall „voll“ standen 512 Noten der Voice 2 außerhalb der Zielseite. Für den Writer-Test liefen die echten Reader-/Writer-Templates gegen ein Dateisystem im Arbeitsspeicher, 256×16 Zellen, Settings-Größe 4.292 Byte, Host-C++ mit `-O2`. Beide vollständigen Bilder ergaben einen identischen Noten-Roundtrip. Bei acht Stimmen pro belegter Zelle entstanden 448 Extras, beim Einzelnotenfall null. Gemessen wurde CPU-Zeit pro Tick. Die Größenordnung zeigt Arbeit im Serialisierer, unabhängig von SD-Latenz.

Der Repository-Lauf `python3 _debug/run_tests.py` endete bei **111/135 bestanden, 24 fehlgeschlagen**. Unter anderem waren Note-Store, Phantom-Bass, COLOR, FIREWORK und Voice-1-Reload grün. Die Fehlschläge umfassen fehlende Einzelprofil-ELFs, unpassende Extraktions-/Host-Fixtures und fehlgeschlagene Assertions. Beispielsweise bestand der isolierte `test_foreground_budget.py` mit dem letzten 3.13-Stand, sein 3.15-Harness kompiliert nicht mehr. Die Einzelprüfungen für die beiden empfohlenen ELF-Profile bestanden. Der Suite-Status allein belegt weder 24 Gerätefehler noch eine fehlerfreie Firmware.

**Abnahmekriterien für die Bühne**

1. Identisches Set auf 3.12, 3.15 und einem korrigierten Build spielen. Standard und MODULR getrennt messen. Internen Clock-Out und Audio-Transient gemeinsam aufnehmen, später externen DIN-Takt als Referenz einspeisen. Jeweils maximale und p99,9-Abweichung sowie ausgelassene/doppelte Trigger zählen.
2. Gleiche musikalische Last mit 0, 256 und 512 Records, konzentrierten Akkorden und versetzten VMOD-Seiten wiederholen. Während PLAY am Patternanfang malen/löschen, volle Zielseite einfügen, A–H am Taktwechsel schalten, ON1 aufnehmen. Auf atomare Änderungen und die erste Wiedergabe am Downbeat prüfen.
3. Vier Fader bewegen, dichten CC-Strom und Note-offs einspeisen, Controller mit gehaltenem FN/REC trennen und verbinden. Schlechtesten Bedien-Serviceabstand, MIDI-Overruns/TX-Rejections und I²C-Fehler erfassen. Speaker an/aus, USB-Audio, maximale Stimmenlast, SD-Preview und Take-Save mit langsamer Karte kombinieren. Audio-Update-Maximum, Blockausfälle und AudioMemoryUsageMax mit erfassen.
4. Rund 2,90 ms pro Audioblock sind die absolute Zeitgrenze. Für eine Freigabe erwarte ich Reserve darunter, keine fehlenden Releases/Trigger/Blöcke, ein unverändertes Ziel bei Platzmangel und vollständige bzw. wiederherstellbare Pattern nach abgebrochenem Save. Panel-Latenz und Clock-Jitter anhand der auf demselben Gerät gemessenen 3.12-Referenz bewerten. Der dreistündige USB-Soak ergänzt die externe Messung. [Soak](tools/soak.py)

<details>
<summary>Die 24 fehlgeschlagenen Testskripte</summary>

- `test_4demo_app.py`
- `test_app_builds.py`
- `test_apps_navigation.py`
- `test_attack_curve.py`
- `test_autogen_baseline.py`
- `test_backing_track.py`
- `test_channel_swap.py`
- `test_configured_release.py`
- `test_foreground_budget.py`
- `test_grid_controls_config.py`
- `test_led_strip_menu.py`
- `test_looper.py`
- `test_main_volume.py`
- `test_menu_hierarchy.py`
- `test_menu_navigation.mjs`
- `test_midi_arp_release.py`
- `test_pmode_volume.py`
- `test_remote_mcp.py`
- `test_reverb_bypass_reset.py`
- `test_seek_controls.py`
- `test_settings_config.py`
- `test_song_lpad_controls.py`
- `test_startup_blinks.py`
- `test_touch_fill.py`

</details>

## Vollständiges Dateiinventar

Netto-Diff zwischen den beiden Katalogständen. Vorübergehend eingeführte und wieder entfernte Komponenten wie die SMCMIX-App sind in der Commitliste enthalten. A bedeutet hinzugefügt, M geändert.

<details>
<summary>platformio · 81 Dateien</summary>

| Status | Datei | + | − |
|---|---|---:|---:|
| M | [platformio/apps/README.md](platformio/apps/README.md) | 6 | 4 |
| M | [platformio/apps/agen/agen_engine.ino.h](platformio/apps/agen/agen_engine.ino.h) | 29 | 24 |
| A | [platformio/apps/firework/README.md](platformio/apps/firework/README.md) | 36 | 0 |
| A | [platformio/apps/firework/app.cpp](platformio/apps/firework/app.cpp) | 1 | 0 |
| A | [platformio/apps/firework/firework_chop.h](platformio/apps/firework/firework_chop.h) | 96 | 0 |
| A | [platformio/apps/firework/firework_engine.ino.h](platformio/apps/firework/firework_engine.ino.h) | 494 | 0 |
| A | [platformio/apps/firework/toern_app_firework.ino](platformio/apps/firework/toern_app_firework.ino) | 123 | 0 |
| M | [platformio/apps/launchpad/toern_launchpad.cpp](platformio/apps/launchpad/toern_launchpad.cpp) | 11 | 1 |
| M | [platformio/apps/looper/README.md](platformio/apps/looper/README.md) | 3 | 3 |
| M | [platformio/apps/looper/engine.h](platformio/apps/looper/engine.h) | 4 | 0 |
| M | [platformio/apps/looper/kit.h](platformio/apps/looper/kit.h) | 6 | 4 |
| M | [platformio/apps/looper/toern_app_looper.ino](platformio/apps/looper/toern_app_looper.ino) | 14 | 8 |
| A | [platformio/apps/midimap/README.md](platformio/apps/midimap/README.md) | 43 | 0 |
| A | [platformio/apps/midimap/SMC-Mixer.md](platformio/apps/midimap/SMC-Mixer.md) | 55 | 0 |
| A | [platformio/apps/midimap/app.cpp](platformio/apps/midimap/app.cpp) | 297 | 0 |
| A | [platformio/apps/midimap/mapping.h](platformio/apps/midimap/mapping.h) | 139 | 0 |
| A | [platformio/apps/midimap/panel.h](platformio/apps/midimap/panel.h) | 71 | 0 |
| A | [platformio/apps/midimap/smc_preset.h](platformio/apps/midimap/smc_preset.h) | 54 | 0 |
| A | [platformio/apps/midimap/smcmix_midi.h](platformio/apps/midimap/smcmix_midi.h) | 69 | 0 |
| M | [platformio/apps/scribe/host.h](platformio/apps/scribe/host.h) | 12 | 7 |
| M | [platformio/apps/tune/host.h](platformio/apps/tune/host.h) | 1 | 1 |
| M | [platformio/apps_manifest.json](platformio/apps_manifest.json) | 9 | 0 |
| M | [platformio/audioinit.h](platformio/audioinit.h) | 57 | 21 |
| A | [platformio/controls_defaults.json](platformio/controls_defaults.json) | 153 | 0 |
| M | [platformio/platformio.ini](platformio/platformio.ini) | 38 | 6 |
| A | [platformio/scripts/generate_grid_defaults.py](platformio/scripts/generate_grid_defaults.py) | 73 | 0 |
| M | [platformio/scripts/platformio_patch_dependencies.py](platformio/scripts/platformio_patch_dependencies.py) | 2 | 0 |
| A | [platformio/scripts/prepare_usb_host.py](platformio/scripts/prepare_usb_host.py) | 72 | 0 |
| A | [platformio/scripts/usb_root.inc](platformio/scripts/usb_root.inc) | 29 | 0 |
| A | [platformio/scripts/usb_tx.inc](platformio/scripts/usb_tx.inc) | 35 | 0 |
| M | [platformio/src/play_sd_wav_preview.cpp](platformio/src/play_sd_wav_preview.cpp) | 23 | 8 |
| M | [platformio/src/play_sd_wav_preview.h](platformio/src/play_sd_wav_preview.h) | 16 | 1 |
| A | [platformio/src/toern_capture_queue.h](platformio/src/toern_capture_queue.h) | 38 | 0 |
| M | [platformio/src/toern_fast_record.h](platformio/src/toern_fast_record.h) | 53 | 11 |
| A | [platformio/src/toern_grid_bindings.h](platformio/src/toern_grid_bindings.h) | 52 | 0 |
| A | [platformio/src/toern_grid_config.cpp](platformio/src/toern_grid_config.cpp) | 30 | 0 |
| A | [platformio/src/toern_grid_config.h](platformio/src/toern_grid_config.h) | 137 | 0 |
| A | [platformio/src/toern_grid_config_reader.h](platformio/src/toern_grid_config_reader.h) | 321 | 0 |
| A | [platformio/src/toern_grid_defaults.h](platformio/src/toern_grid_defaults.h) | 30 | 0 |
| M | [platformio/src/toern_kit_writer.h](platformio/src/toern_kit_writer.h) | 43 | 14 |
| M | [platformio/src/toern_midi_serial.h](platformio/src/toern_midi_serial.h) | 33 | 9 |
| M | [platformio/src/toern_note_scope.h](platformio/src/toern_note_scope.h) | 5 | 3 |
| A | [platformio/src/toern_note_store.h](platformio/src/toern_note_store.h) | 337 | 0 |
| A | [platformio/src/toern_page_detents.h](platformio/src/toern_page_detents.h) | 30 | 0 |
| M | [platformio/src/toern_pattern_io.h](platformio/src/toern_pattern_io.h) | 98 | 26 |
| M | [platformio/src/toern_pattern_slots.h](platformio/src/toern_pattern_slots.h) | 8 | 0 |
| A | [platformio/src/toern_phantom_bass.h](platformio/src/toern_phantom_bass.h) | 123 | 0 |
| A | [platformio/src/toern_release.h](platformio/src/toern_release.h) | 9 | 0 |
| M | [platformio/src/toern_settings_config.h](platformio/src/toern_settings_config.h) | 1 | 1 |
| M | [platformio/src/toern_settings_snapshot.h](platformio/src/toern_settings_snapshot.h) | 13 | 8 |
| M | [platformio/src/toern_subpattern_visual.h](platformio/src/toern_subpattern_visual.h) | 25 | 7 |
| A | [platformio/src/usb_retry.h](platformio/src/usb_retry.h) | 21 | 0 |
| M | [platformio/toern.ino](platformio/toern.ino) | 1602 | 932 |
| M | [platformio/toern_app_api.h](platformio/toern_app_api.h) | 11 | 1 |
| M | [platformio/toern_app_controller.h](platformio/toern_app_controller.h) | 18 | 0 |
| M | [platformio/toern_app_controller.ino](platformio/toern_app_controller.ino) | 164 | 6 |
| M | [platformio/toern_app_performance.h](platformio/toern_app_performance.h) | 4 | 3 |
| M | [platformio/toern_app_performance.ino](platformio/toern_app_performance.ino) | 2 | 2 |
| M | [platformio/toern_apps.ino](platformio/toern_apps.ino) | 52 | 3 |
| M | [platformio/toern_apps_config.h](platformio/toern_apps_config.h) | 13 | 2 |
| M | [platformio/toern_control_input.h](platformio/toern_control_input.h) | 4 | 0 |
| M | [platformio/toern_control_input.ino](platformio/toern_control_input.ino) | 82 | 5 |
| M | [platformio/toern_fileoperations.ino](platformio/toern_fileoperations.ino) | 100 | 34 |
| M | [platformio/toern_filter.ino](platformio/toern_filter.ino) | 3 | 1 |
| M | [platformio/toern_filterUI.ino](platformio/toern_filterUI.ino) | 15 | 9 |
| M | [platformio/toern_fn.ino](platformio/toern_fn.ino) | 42 | 7 |
| M | [platformio/toern_generate.ino](platformio/toern_generate.ino) | 135 | 46 |
| M | [platformio/toern_hardware.h](platformio/toern_hardware.h) | 1 | 1 |
| M | [platformio/toern_helpers.ino](platformio/toern_helpers.ino) | 22 | 6 |
| M | [platformio/toern_menu.ino](platformio/toern_menu.ino) | 183 | 121 |
| M | [platformio/toern_midi.ino](platformio/toern_midi.ino) | 124 | 27 |
| M | [platformio/toern_parameters.ino](platformio/toern_parameters.ino) | 1 | 1 |
| M | [platformio/toern_pattern_slots.ino](platformio/toern_pattern_slots.ino) | 548 | 140 |
| M | [platformio/toern_record.ino](platformio/toern_record.ino) | 223 | 104 |
| M | [platformio/toern_remote.ino](platformio/toern_remote.ino) | 1 | 0 |
| M | [platformio/toern_remote_ui.ino](platformio/toern_remote_ui.ino) | 5 | 1 |
| M | [platformio/toern_sample.ino](platformio/toern_sample.ino) | 119 | 72 |
| M | [platformio/toern_sd_serial.ino](platformio/toern_sd_serial.ino) | 116 | 22 |
| M | [platformio/toern_ui.ino](platformio/toern_ui.ino) | 367 | 215 |
| M | [platformio/toern_usb_midi_host.cpp](platformio/toern_usb_midi_host.cpp) | 43 | 3 |
| M | [platformio/toern_usb_midi_host.h](platformio/toern_usb_midi_host.h) | 5 | 0 |

</details>

<details>
<summary>tools · 31 Dateien</summary>

| Status | Datei | + | − |
|---|---|---:|---:|
| M | [tools/_shared/sync-tool-theme.py](tools/_shared/sync-tool-theme.py) | 1 | 1 |
| M | [tools/firmware/README.md](tools/firmware/README.md) | 5 | 5 |
| M | [tools/firmware/builder/README.md](tools/firmware/builder/README.md) | 3 | 4 |
| M | [tools/firmware/builder/catalog.py](tools/firmware/builder/catalog.py) | 5 | 3 |
| M | [tools/firmware/builder/snapshot.py](tools/firmware/builder/snapshot.py) | 1 | 1 |
| M | [tools/firmware/builder/test_builder.py](tools/firmware/builder/test_builder.py) | 7 | 0 |
| M | [tools/firmware/firmware-wizard.js](tools/firmware/firmware-wizard.js) | 6 | 5 |
| M | [tools/firmware/public/firmware-releases.json](tools/firmware/public/firmware-releases.json) | 11 | 4 |
| M | [tools/firmware/public/firmware-version.json](tools/firmware/public/firmware-version.json) | 1 | 1 |
| M | [tools/firmware/setup-settings.js](tools/firmware/setup-settings.js) | 10 | 11 |
| M | [tools/firmware/tests/release.test.mjs](tools/firmware/tests/release.test.mjs) | 3 | 3 |
| M | [tools/firmware/tests/setup.test.mjs](tools/firmware/tests/setup.test.mjs) | 14 | 9 |
| A | [tools/map/editor.js](tools/map/editor.js) | 213 | 0 |
| A | [tools/map/favicon.svg](tools/map/favicon.svg) | 15 | 0 |
| A | [tools/map/index.html](tools/map/index.html) | 128 | 0 |
| A | [tools/map/map.js](tools/map/map.js) | 221 | 0 |
| A | [tools/map/style.css](tools/map/style.css) | 254 | 0 |
| A | [tools/map/tool-shell.css](tools/map/tool-shell.css) | 102 | 0 |
| A | [tools/map/tool-theme.css](tools/map/tool-theme.css) | 111 | 0 |
| M | [tools/sim/native/looper.cpp](tools/sim/native/looper.cpp) | 2 | 0 |
| M | [tools/sim/src/firmware/autogen.js](tools/sim/src/firmware/autogen.js) | 5 | 2 |
| M | [tools/sim/src/firmware/buildData.js](tools/sim/src/firmware/buildData.js) | 3 | 3 |
| M | [tools/sim/src/firmware/device.js](tools/sim/src/firmware/device.js) | 250 | 179 |
| M | [tools/sim/src/firmware/library.js](tools/sim/src/firmware/library.js) | 2 | 2 |
| M | [tools/sim/src/firmware/looper.js](tools/sim/src/firmware/looper.js) | 6 | 3 |
| A | [tools/sim/src/firmware/noteStore.js](tools/sim/src/firmware/noteStore.js) | 281 | 0 |
| M | [tools/sim/src/firmware/patternFile.js](tools/sim/src/firmware/patternFile.js) | 73 | 7 |
| M | [tools/sim/src/firmware/random.js](tools/sim/src/firmware/random.js) | 46 | 28 |
| M | [tools/sim/src/firmware/screens.js](tools/sim/src/firmware/screens.js) | 136 | 41 |
| M | [tools/sim/src/main.js](tools/sim/src/main.js) | 4 | 3 |
| A | [tools/soak.py](tools/soak.py) | 171 | 0 |

</details>

<details>
<summary>docs · 49 Dateien</summary>

| Status | Datei | + | − |
|---|---|---:|---:|
| M | [docs/devdocs/docs/apps/api-reference.md](docs/devdocs/docs/apps/api-reference.md) | 8 | 0 |
| M | [docs/devdocs/docs/apps/build-an-app.md](docs/devdocs/docs/apps/build-an-app.md) | 1 | 1 |
| M | [docs/devdocs/docs/apps/overview.md](docs/devdocs/docs/apps/overview.md) | 3 | 2 |
| M | [docs/devdocs/docs/apps/performance-and-generation.md](docs/devdocs/docs/apps/performance-and-generation.md) | 1 | 1 |
| M | [docs/devdocs/docs/audio/effects.md](docs/devdocs/docs/audio/effects.md) | 1 | 1 |
| M | [docs/devdocs/docs/audio/graph.md](docs/devdocs/docs/audio/graph.md) | 6 | 5 |
| M | [docs/devdocs/docs/contributing/build-setup.md](docs/devdocs/docs/contributing/build-setup.md) | 2 | 2 |
| M | [docs/devdocs/docs/contributing/firmware-edits.md](docs/devdocs/docs/contributing/firmware-edits.md) | 3 | 3 |
| M | [docs/devdocs/docs/contributing/memory.md](docs/devdocs/docs/contributing/memory.md) | 4 | 4 |
| M | [docs/devdocs/docs/core/data-model.md](docs/devdocs/docs/core/data-model.md) | 14 | 7 |
| M | [docs/devdocs/docs/core/modes.md](docs/devdocs/docs/core/modes.md) | 1 | 1 |
| M | [docs/devdocs/docs/hardware/connectors.md](docs/devdocs/docs/hardware/connectors.md) | 1 | 1 |
| M | [docs/devdocs/docs/hardware/firmware-pins.md](docs/devdocs/docs/hardware/firmware-pins.md) | 1 | 1 |
| M | [docs/devdocs/docs/hardware/power.md](docs/devdocs/docs/hardware/power.md) | 4 | 2 |
| M | [docs/devdocs/docs/hardware/settings-presets.md](docs/devdocs/docs/hardware/settings-presets.md) | 2 | 2 |
| M | [docs/devdocs/docs/intro.md](docs/devdocs/docs/intro.md) | 1 | 1 |
| M | [docs/devdocs/docs/subsystems/menu.md](docs/devdocs/docs/subsystems/menu.md) | 5 | 5 |
| M | [docs/devdocs/docs/subsystems/midi-clock.md](docs/devdocs/docs/subsystems/midi-clock.md) | 5 | 1 |
| M | [docs/devdocs/docs/subsystems/sd-storage.md](docs/devdocs/docs/subsystems/sd-storage.md) | 66 | 24 |
| M | [docs/devdocs/docs/subsystems/ui-leds.md](docs/devdocs/docs/subsystems/ui-leds.md) | 2 | 2 |
| M | [docs/devdocs/docs/tools/sd-tool.md](docs/devdocs/docs/tools/sd-tool.md) | 5 | 2 |
| M | [docs/handbook/advanced-sequencing.html](docs/handbook/advanced-sequencing.html) | 6 | 5 |
| M | [docs/handbook/apps.html](docs/handbook/apps.html) | 18 | 2 |
| M | [docs/handbook/audiopath.html](docs/handbook/audiopath.html) | 1 | 1 |
| M | [docs/handbook/controls.html](docs/handbook/controls.html) | 5 | 4 |
| M | [docs/handbook/generation.html](docs/handbook/generation.html) | 3 | 3 |
| M | [docs/handbook/handbook-led.js](docs/handbook/handbook-led.js) | 7 | 8 |
| M | [docs/handbook/hardware.html](docs/handbook/hardware.html) | 2 | 2 |
| M | [docs/handbook/index.html](docs/handbook/index.html) | 1 | 1 |
| M | [docs/handbook/locales/fun.json](docs/handbook/locales/fun.json) | 40 | 45 |
| M | [docs/handbook/matrix.html](docs/handbook/matrix.html) | 1 | 0 |
| M | [docs/handbook/menus.html](docs/handbook/menus.html) | 20 | 20 |
| M | [docs/handbook/modes.html](docs/handbook/modes.html) | 5 | 6 |
| M | [docs/handbook/note-detail.html](docs/handbook/note-detail.html) | 1 | 1 |
| M | [docs/handbook/pages-more.html](docs/handbook/pages-more.html) | 3 | 3 |
| M | [docs/handbook/pattern.html](docs/handbook/pattern.html) | 3 | 3 |
| M | [docs/handbook/prefs.html](docs/handbook/prefs.html) | 13 | 17 |
| M | [docs/handbook/reference.html](docs/handbook/reference.html) | 1 | 1 |
| M | [docs/handbook/sequencing.html](docs/handbook/sequencing.html) | 13 | 11 |
| M | [docs/handbook/song.html](docs/handbook/song.html) | 2 | 2 |
| M | [docs/handbook/sound.html](docs/handbook/sound.html) | 4 | 4 |
| M | [docs/handbook/volume.html](docs/handbook/volume.html) | 2 | 2 |
| A | [docs/plans/control-config-format.md](docs/plans/control-config-format.md) | 116 | 0 |
| A | [docs/plans/control-inventory-screens.md](docs/plans/control-inventory-screens.md) | 127 | 0 |
| A | [docs/plans/control-inventory.md](docs/plans/control-inventory.md) | 160 | 0 |
| A | [docs/plans/control-patch-bay.md](docs/plans/control-patch-bay.md) | 67 | 0 |
| A | [docs/plans/controls-example.json](docs/plans/controls-example.json) | 168 | 0 |
| A | [docs/plans/controls.json](docs/plans/controls.json) | 400 | 0 |
| A | [docs/plans/live-performance.md](docs/plans/live-performance.md) | 59 | 0 |

</details>

<details>
<summary>_debug · 49 Dateien</summary>

| Status | Datei | + | − |
|---|---|---:|---:|
| M | [_debug/tests/test_app_builds.py](_debug/tests/test_app_builds.py) | 6 | 2 |
| M | [_debug/tests/test_app_performance.py](_debug/tests/test_app_performance.py) | 2 | 2 |
| M | [_debug/tests/test_apps_navigation.py](_debug/tests/test_apps_navigation.py) | 2 | 1 |
| M | [_debug/tests/test_audio_graph_memory.py](_debug/tests/test_audio_graph_memory.py) | 7 | 1 |
| M | [_debug/tests/test_autogen.py](_debug/tests/test_autogen.py) | 28 | 12 |
| M | [_debug/tests/test_canceled_animation.py](_debug/tests/test_canceled_animation.py) | 10 | 3 |
| M | [_debug/tests/test_channel_routing.py](_debug/tests/test_channel_routing.py) | 5 | 3 |
| M | [_debug/tests/test_clock_selection.py](_debug/tests/test_clock_selection.py) | 5 | 3 |
| A | [_debug/tests/test_cursor_color.py](_debug/tests/test_cursor_color.py) | 70 | 0 |
| M | [_debug/tests/test_file_subpatterns.py](_debug/tests/test_file_subpatterns.py) | 257 | 40 |
| M | [_debug/tests/test_filter_reset_overlay.py](_debug/tests/test_filter_reset_overlay.py) | 1 | 1 |
| A | [_debug/tests/test_firework_app.py](_debug/tests/test_firework_app.py) | 273 | 0 |
| M | [_debug/tests/test_fn_inputs.py](_debug/tests/test_fn_inputs.py) | 59 | 1 |
| A | [_debug/tests/test_foreground_budget.py](_debug/tests/test_foreground_budget.py) | 176 | 0 |
| M | [_debug/tests/test_generation_preserves_notes.py](_debug/tests/test_generation_preserves_notes.py) | 86 | 35 |
| A | [_debug/tests/test_grid_control_feedback.py](_debug/tests/test_grid_control_feedback.py) | 238 | 0 |
| A | [_debug/tests/test_grid_controls_config.py](_debug/tests/test_grid_controls_config.py) | 444 | 0 |
| M | [_debug/tests/test_kit_save_audio.py](_debug/tests/test_kit_save_audio.py) | 23 | 0 |
| M | [_debug/tests/test_launchpad_pmod.py](_debug/tests/test_launchpad_pmod.py) | 9 | 5 |
| M | [_debug/tests/test_launchpad_subpatterns.py](_debug/tests/test_launchpad_subpatterns.py) | 2 | 2 |
| A | [_debug/tests/test_live_safety.py](_debug/tests/test_live_safety.py) | 147 | 0 |
| M | [_debug/tests/test_looper.py](_debug/tests/test_looper.py) | 2 | 0 |
| M | [_debug/tests/test_menu_hierarchy.py](_debug/tests/test_menu_hierarchy.py) | 1 | 0 |
| M | [_debug/tests/test_menu_navigation.mjs](_debug/tests/test_menu_navigation.mjs) | 14 | 9 |
| M | [_debug/tests/test_midi_clock_following.py](_debug/tests/test_midi_clock_following.py) | 1 | 1 |
| M | [_debug/tests/test_midi_pitch.py](_debug/tests/test_midi_pitch.py) | 1 | 0 |
| M | [_debug/tests/test_midi_recording.py](_debug/tests/test_midi_recording.py) | 18 | 9 |
| M | [_debug/tests/test_midi_transport_parser.py](_debug/tests/test_midi_transport_parser.py) | 3 | 1 |
| A | [_debug/tests/test_midimap.py](_debug/tests/test_midimap.py) | 179 | 0 |
| A | [_debug/tests/test_midimap_serial.mjs](_debug/tests/test_midimap_serial.mjs) | 35 | 0 |
| M | [_debug/tests/test_mute_controls.py](_debug/tests/test_mute_controls.py) | 29 | 10 |
| A | [_debug/tests/test_note_store.py](_debug/tests/test_note_store.py) | 95 | 0 |
| M | [_debug/tests/test_pattern_boot_recovery.py](_debug/tests/test_pattern_boot_recovery.py) | 13 | 5 |
| M | [_debug/tests/test_pause_effects.py](_debug/tests/test_pause_effects.py) | 1 | 0 |
| A | [_debug/tests/test_phantom_bass.py](_debug/tests/test_phantom_bass.py) | 74 | 0 |
| M | [_debug/tests/test_pmode_volume.py](_debug/tests/test_pmode_volume.py) | 17 | 6 |
| M | [_debug/tests/test_preview_pcm.py](_debug/tests/test_preview_pcm.py) | 1 | 1 |
| M | [_debug/tests/test_record_release_feedback.py](_debug/tests/test_record_release_feedback.py) | 19 | 6 |
| M | [_debug/tests/test_remote_app.py](_debug/tests/test_remote_app.py) | 1 | 0 |
| M | [_debug/tests/test_sample_reload.py](_debug/tests/test_sample_reload.py) | 8 | 5 |
| M | [_debug/tests/test_sd_subpattern_transfer.py](_debug/tests/test_sd_subpattern_transfer.py) | 10 | 5 |
| M | [_debug/tests/test_sd_upload_protocol.py](_debug/tests/test_sd_upload_protocol.py) | 2 | 1 |
| M | [_debug/tests/test_settings_presets.py](_debug/tests/test_settings_presets.py) | 6 | 5 |
| M | [_debug/tests/test_settings_snapshots.py](_debug/tests/test_settings_snapshots.py) | 11 | 5 |
| M | [_debug/tests/test_sidechain_pulses.py](_debug/tests/test_sidechain_pulses.py) | 21 | 1 |
| A | [_debug/tests/test_smcmix.py](_debug/tests/test_smcmix.py) | 210 | 0 |
| M | [_debug/tests/test_touch_fill.py](_debug/tests/test_touch_fill.py) | 16 | 16 |
| A | [_debug/tests/test_usb_host_live.py](_debug/tests/test_usb_host_live.py) | 65 | 0 |
| M | [_debug/tests/test_volume_unmute.py](_debug/tests/test_volume_unmute.py) | 9 | 0 |

</details>
