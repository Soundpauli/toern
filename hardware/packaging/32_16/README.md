# TŒRN 32×16 · Kartoneinlagen für ein Set

Desktop 32×16 mit revJ-Trägerplatine, acht flach eingelegten Gehäuseteilen und
bereits angelöteten Kabelsätzen. Fertigmaß **365 × 285 mm**, Materialstärke
**ca. 4 mm**. Vier belegte Ebenen, drei geschlossene Zwischenböden sowie
Boden und Decklage. Stapelhöhe **ca. 92 mm** bei 4 mm Materialstärke, gemessen
ohne Versandkarton und ohne dessen Polsterung.

## Laserschnitt

Die DXF- und SVG-Ordner enthalten dieselbe Geometrie in **Millimetern, 1:1**.
Für den Auftrag einen der beiden Ordner verwenden. DXF R2010, Layer `SCHNITT`.
Alle Vektoren sind geschlossene Schnittkonturen. Innenkonturen zuerst
schneiden. Die Maße sind nominal, die Schnittfuge wird beim Import bzw. an
der Maschine kompensiert.

| Schnittdatei | Je Set | Verwendung |
|---|---:|---|
| `00_Boden_Zwischenboeden_Decklage_5x` | 5× | Boden, drei Zwischenböden, Decklage |
| `01_Gehaeuse` | 1× | Acht Acrylteile |
| `02_Platinen` | 1× | Trägerplatine, Teensy, Stift- und Buchsenleisten, vier Encoder, Inlay, microSD und zwei PSRAM-Chips |
| `03_Matrix_Touch` | 1× | LED-Matrix, Moosgummi und gemeinsames Fach für T1–T5 mit Kabelbaum und J13 |
| `04_Audio_Zubehoer` | 1× | Lautsprecher, vier Panelbuchsen, Kappen, vier Füße und Knöpfe |
| `05_Stege_4_4_8` | 1× | Zwei Sätze 4-mm-Stege und ein Satz 8-mm-Stege |
| `06_Stege_12_28` | 1× | Ein Satz 12-mm-Stege und ein Satz 28-mm-Stege |

Die beiden Stegdateien schneiden lose Streifen. Je Stegsatz liegen zwei
363-mm-Streifen, zwei 275-mm-Streifen für die Seiten und ein 275-mm-Mittelsteg
vor. Die zweite Seite des Streifens ist die Steghöhe. Der Packplan zeigt die
Mittelstege gestrichelt bei x = 186 mm. Koordinaten im Packplan beginnen
links oben. Die DXF hat ihren Ursprung links unten.

## Stapel von unten nach oben

Jede Zeile beginnt auf einem geschlossenen Bogen und endet an dessen nächster
geschlossener Abdeckung. Der Zwischenboden ist zugleich der Boden des
nächsten Fachs.

| Ebene | Aufbau auf dem geschlossenen Bogen | Lichte Fachhöhe |
|---|---|---:|
| 01 · Gehäuse | Lochmaske direkt auflegen | 4 mm |
| 02 · Platinen | 4-mm-Stege, Lochmaske, 28-mm-Stege | 36 mm |
| 03 · Matrix / Touch | Lochmaske direkt auflegen, 8-mm-Stege | 12 mm |
| 04 · Audio / Zubehör | 4-mm-Stege, Lochmaske, 12-mm-Stege | 20 mm |

Die Stege hochkant ausrichten. Die langen Stege jeweils 1 mm von der
Außenkante nach innen setzen. Die kurzen Stege dazwischen stellen und den
Mittelsteg mittig bei x = 186 mm einsetzen. Die unteren Stege am Boden und
an der Lochmaske ankleben, die oberen nur an der Lochmaske. Die obere
Abdeckung bleibt zum Entnehmen auflegbar. Zum Versand den kompletten Stapel
gegen Anheben im Außenkarton fixieren.

- Acryl mit Schutzfolie einlegen. Ein Papierband unter jedem Teil erleichtert
  das Entnehmen aus der passgenauen Kontur.
- Platinen in flache ESD-Beutel legen. Die Encoder stehen mit der Welle nach
  oben in vier quadratischen Taschen à 28 × 28 mm. Den Abstand zur
  Decklage an den Gehäusekanten ausgleichen und Freiraum über den Wellen lassen.
- microSD und die beiden PSRAM-Chips einzeln in flachen kleinen Hüllen
  einlegen. Die drei Taschen sind jeweils 28 × 24 mm groß. Flache Teile
  bei Bedarf von unten unterfüttern, damit sie in die Lochmaske greifen.
  Ein ablösbares Papierband über der Tasche hält die Hülle beim Stapeln.
- Den Abstand zu jedem Zwischenboden mit weichen, passend zugeschnittenen
  Auflagen ausgleichen. Die Auflagen an Gehäuseflächen oder freien
  Platinenrändern ansetzen. Stecker, LED-Fläche, Wellen, Membran und Lötstellen
  bleiben frei. Die Abdeckung soll das Teil halten und bündig auf den Stegen
  aufliegen. Stift- und Buchsenleisten in ihren flachen Beuteln fixieren.
- Die vier Füße gemeinsam in die quadratische Tasche mit 40 × 40 mm
  legen. Die Knöpfe stehen flach in vier runden Taschen mit Ø 25 mm.

## Kabelkanäle

Die Kanäle sind **10 mm breit** und rechteckig. Die Taschen für die
Bauteilkörper münden direkt in den jeweiligen Kanal. Leitungen bleiben
am Teil angelötet und werden mit Reserve zum Stecker eingelegt. Die
Längen in der Tabelle enthalten den Platz für den JST-Stecker und einen
kurzen Übergang an der Körpertasche.

| Leitung | Längste Ader im Viewer | Kanalmaß |
|---|---:|---:|
| J9 · LED-Matrix | 113,4 mm | 10 × 124 mm |
| J10 · Lautsprecher | 110,6 mm | 10 × 120 mm |
| J25 · Clock Out | 43,9 mm | 10 × 54 mm |
| J26 · Clock In | 51,7 mm | 10 × 62 mm |
| J27 · Sidechain Out | 39,5 mm | 10 × 50 mm |

T1–T5 kommen zusammen mit allen Leitungen und dem J13-Stecker in ein
gemeinsames Rechteck von **160 × 157 mm**. Die Leitungen können lose in
einem Bogen eingelegt werden, auch wenn sie gleich lang sind. Den
Kabelbaum in einen flachen Beutel legen und den Beutel mit ablösbarem
Papierband am Fachboden fixieren.

Bei der Matrix kommt der Kabelabgang vom Lötpunkt auf der Rückseite über
die nahe Ecke in den Kanal. Die Matrix bei Bedarf weich unterlegen, damit
der Kabelabgang frei bleibt.

## Maße und Passprobe

Acrylkonturen aus den Gehäusedaten
`tools/board-explorer/assets/housing-32_16.json`, mit ca. 1,2 mm Zugabe
je Seite. Körpermaße und Kabellängen stammen aus der Desktop-Side-by-Side-Ansicht.
Die Taschen für Inlay und Kleinteile sind nach Beutel- bzw. Packmaß
ausgelegt. Die Vektordateien wurden auf Außenmaß, geschlossene Konturen,
Überschneidungen und mindestens 8 mm Stegbreite zwischen separaten Taschen
geprüft.

Vor der Serie einen Satz schneiden und die tatsächlichen Teile, Beutel und
angelöteten Kabel trocken einsetzen. Besonders der konfektionierte
Lautsprecher, der Kabelbaum und die Kartonstärke können vom Modell abweichen.
Bei abweichenden Kabellängen die Kanalrechtecke in der Bearbeitungsdatei
verlängern. Aus dem Repository kann das Paket mit `python3 build.py`
neu erzeugt werden. Der Generator verwendet `ezdxf`, `shapely` und
`matplotlib`.
