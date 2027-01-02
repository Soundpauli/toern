# TŒRN Hardware-Teststand

Auf dem Mac [Start.command](Start.command) doppelklicken oder im Repository `./tests/Start.command` ausführen. Beim ersten Start werden Python-Abhängigkeiten in `tests/.venv` installiert. Der Starter öffnet **http://127.0.0.1:8765**. Das Terminal während der Messung geöffnet lassen. Die Webseite enthält die vollständige Anleitung und erkennt verfügbare Anschlüsse. Python 3.10 oder neuer und eine REMOTE-fähige Firmware werden benötigt.

MIDI-Master, MIDI-Slave und analoger PPQN-Slave sind einzeln oder als Serie wählbar. Jede Auswahl läuft 90 Minuten je Profil, zusätzlich zu einem akustischen Clock-Vorabcheck und der Einrichtung. Für die Funktionsprüfung gibt es einen 30-Sekunden-Probelauf. Musikalische MIDI-Clock läuft über ein externes MIDI-Interface und die TŒRN-TRS-Buchsen. Für PPQN den linken Mac-Kopfhörerkanal an J26 anschließen. Für alle Profile TŒRN als USB-Stereo-Eingang wählen. Die separate [PPQN-Seite](ppqn.html) dient nur zur manuellen Kabelprüfung.

Die Anwendung nutzt denselben lokalen REMOTE-Geräteclient wie der MCP-Server, den CONFIG-Endpunkt und den CRC-gesicherten RAM-Patterntransfer. Eine zweite serielle Sitzung würde den Zugriff blockieren. KIT 1 kann von Hand vorbereitet oder nach Sichern eigener Samples über die Weboberfläche geladen werden. Der Runner prüft das Kit, verifiziert Pattern und Effektwerte und startet und stoppt den Transport. Nach Abschluss oder Abbruch stellt er die gesicherten Einstellungen und das ursprüngliche Pattern samt TNOT wieder her. Nach einem Verbindungsverlust das Gerät erneut verbinden und im betroffenen Lauf **Gesicherten Gerätezustand wiederherstellen** wählen.

Bericht, zeitgestempelte JSONL-Messwerte und WAV-Ausschnitte finden sich in `tests/results/<lauf>/`. Die Browserseite zeigt vergangene und laufende Messungen. Grenzwerte und Ampellogik stehen im Abschnitt **Wie wird die Ampel berechnet?**. Die Analyse misst den hörbaren Rhythmus und Clock-Stabilität auf diesem Aufbau. Sie identifiziert die Ursache eines Fehlers nicht automatisch.

Host-Tests aus dem Repository mit `tests/.venv/bin/python -m unittest discover -s tests -p 'test_*.py'` starten.
