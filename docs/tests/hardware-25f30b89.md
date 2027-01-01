# TŒRN-Gerätetest zum Commit 25f30b89

Ein Teensy 4.1 mit Standard-Panel und 32 Spalten wurde von v3.13 auf den Standard-Build v3.15 aktualisiert. Der installierte reguläre Build stammt vom Branch fixer-notenspeicher. SHA-256 der übertragenen HEX-Datei ist `3c4be44d80dc44a42e4188dba557b813f6eaf4ec69ee40025bd261d950da49a1`.

| Test am Gerät | Ergebnis |
|---|---|
| Fast-Record CLEAR und SYNC | Je 7.424 Frames erfasst. Der Trigger landete auf Schritt 1 bzw. 5. Die fremde Stimme am selben Feld behielt Velocity und Pitch. Die Testaufnahme wurde nur im RAM verwendet. |
| Page-Paste unter PLAY | Das Einfügen einer Seite dauerte in der Einzelmessung 217 µs. Bei Kapazitätsüberschreitung erfolgte die Ablehnung in 61 µs. Der zurückgelesene Inhalt entsprach nach beiden Aktionen exakt dem erwarteten 512-Noten-Pattern. |
| Laufender Sequencer | In 60 s wurden bei 120 BPM 480 Schrittwechsel beobachtet. |
| SD mit acht Stimmen je Feld | 512 Noten, darunter 448 TNOT-Einträge. Das geschriebene Pattern war 28.382 Byte groß. Die geladenen Noten stimmten mit dem Snapshot überein. |
| Drei Speichervorgänge in einem Testordner unter patterns | 41,334 bis 44,586 ms für den jeweils langsamsten Writer-Aufruf. Die Spitzen lagen beim Umbenennen der neuen Datei zum Ziel oder der alten Datei zum Backup. Der langsamste 512-Byte-Schreibaufruf dort lag bei 2,381 ms. |
| Zeit am Sequencer-Einstieg während dieser Messreihe | 312 aufeinanderfolgende Intervalle, Minimum 124,625 ms, Maximum 127,056 ms bei einem Soll von 125 ms. Eine Messung am Audioausgang oder der Tasterlatenz war nicht Teil des Versuchs. |
| Backup-Recovery | Nach dem Abschneiden des letzten TNOT-Bytes der dritten Generation stellte die Firmware die zweite Generation mit der erwarteten unterscheidbaren Velocity 42 wieder her. |
| Reguläre Firmware nach dem letzten Flash | Ein komplettes USB-Testpattern stimmte byteweise überein. Zwei weitere Importe mit abgeschnittenem bzw. doppeltem TNOT-Eintrag wurden jeweils abgewiesen. Der gültige RAM-Inhalt blieb erhalten. |

Die internen Messwerte stammen aus temporären Testbuilds, die die Produktionsfunktionen auf derselben Hardware aufgerufen haben. Bei der Messung im Pattern-Ordner erhielt das Hostskript einmal keine auswertbare Antwort. Nach erneutem Verbinden antwortete das Gerät bei laufendem Transport und setzte denselben Speicherauftrag fort. Die Ursache ist offen.

Zum Abschluss meldete das Gerät v3.15 und lehnte das temporäre Testkommando ab. Das vor dem ersten Flash gesicherte RAM-Pattern, Autosave und Autosave-Backup wurden byteweise verglichen. Auch die exportierten Einstellungen stimmten überein. Der Transport stand wie zu Beginn. Testdatei und Testordner waren entfernt. SD meldete Fehler 0, I²C meldete 0 Fehler und 0 Recoveries.
