# TŒRN 32×16 · Kartoneinlagen für ein Set

Desktop 32×16 mit revJ-Trägerplatine, acht flach eingelegten Gehäuseteilen und
bereits angelöteten Kabelsätzen. Fertigmaß **365 × 285 mm**, Materialstärke
**ca. 4 mm**. Vier belegte Ebenen, drei geschlossene Zwischenböden sowie
Boden und Decklage. Stapelhöhe **ca. 84 mm** bei 4 mm Materialstärke, gemessen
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
| `02_Platinen` | 1× | Trägerplatine, Teensy, Stift- und Buchsenleisten, vier Encoder, Inlay und Kleinteile |
| `03_Matrix_Touch` | 1× | LED-Matrix, Moosgummi, Touch-Kabelbaum und optionaler BAT1 |
| `04_Audio_Zubehoer` | 1× | Lautsprecher, vier Panelbuchsen, Kappen, Füße, Knöpfe und USB-C-Kabel |
| `05_Stege_4_4_8` | 1× | Zwei Sätze 4-mm-Stege und ein Satz 8-mm-Stege |
| `06_Stege_12_20` | 1× | Ein Satz 12-mm-Stege und ein Satz 20-mm-Stege |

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
| 02 · Platinen | 4-mm-Stege, Lochmaske, 20-mm-Stege | 28 mm |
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
- Platinen in flache ESD-Beutel legen, die Encoder seitlich mit frei liegender
  Welle. Kurze Teile wie Teensy, Kleinteilebeutel und Gummifüße bei Bedarf
  von unten unterfüttern, damit sie in die Lochmaske greifen.
- Den Abstand zu jedem Zwischenboden mit weichen, passend zugeschnittenen
  Auflagen ausgleichen. Die Auflagen an Gehäuseflächen oder freien
  Platinenrändern ansetzen. Stecker, LED-Fläche, Wellen, Membran und Lötstellen
  bleiben frei. Die Abdeckung soll das Teil halten und bündig auf den Stegen
  aufliegen. Schrauben und Buchsenleisten in ihren flachen Beuteln fixieren.
- USB-C-Kabel locker aufrollen und mit Papierband zusammenhalten.
  Das Fach hat 145 × 121 mm Grundfläche. Knöpfe stehen flach in den
  vier runden Taschen mit Ø 25 mm.

## Kabelkanäle

Die Kanäle sind **10 mm breit** und rechteckig. Die Taschen für die
Bauteilkörper münden direkt in den jeweiligen Kanal. Leitungen bleiben
am Teil angelötet und werden mit Reserve zum Stecker eingelegt. Die
Längen in der Tabelle enthalten den Platz für den JST-Stecker und einen
kurzen Übergang an der Körpertasche.

| Leitung | Längste Ader im Viewer | Kanalmaß |
|---|---:|---:|
| J9 · LED-Matrix | 113,4 mm | 10 × 124 mm |
| J16 · BAT1 | 38,8 mm | 10 × 49 mm |
| J10 · Lautsprecher | 110,6 mm | 10 × 120 mm |
| J25 · Clock Out | 43,9 mm | 10 × 54 mm |
| J26 · Clock In | 51,7 mm | 10 × 62 mm |
| J27 · Sidechain Out | 39,5 mm | 10 × 50 mm |

Die fünf Touch-Elektroden bleiben zusammen am J13-Stecker. Das gemeinsame
Rechteck ist 10 × 157 mm. Die fünf 10 mm breiten Abzweige führen zu den
Taschen T1–T5. Den Stecker längs bei der Markierung J13 einlegen. Die
längste Ader gehört zu T3 (152,8 mm), die kürzeste zu T4 (16,7 mm).
Die Leitungen locker in der Mitte des Kanals halten, während die Elektroden
in ihre Taschen gesetzt werden. Ein lösbares Papierband über dem Kanal hält
die Leitungen beim Stapeln in Position. Bei der Matrix kommt der
Kabelabgang vom Lötpunkt auf der Rückseite über die nahe Ecke in den Kanal.
Die Matrix bei Bedarf weich unterlegen, damit der Kabelabgang frei bleibt.

## Maße und Passprobe

Acrylkonturen aus den Gehäusedaten
`tools/board-explorer/assets/housing-32_16.json`, mit ca. 1,2 mm Zugabe
je Seite. Körpermaße und Kabellängen stammen aus der Desktop-Side-by-Side-Ansicht.
Die Taschen für Inlay, USB-C und Kleinteile sind nach Beutel- bzw. Packmaß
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
