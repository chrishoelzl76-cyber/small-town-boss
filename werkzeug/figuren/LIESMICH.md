# Figuren: vom TRELLIS-Modell ins Spiel

Vorlage sind die Skripte, mit denen Bauer Sepp gebaut wurde (Blender 5.x, `bpy`).
**Die Pfade darin sind noch fest eingetragen** (Ein- und Ausgabedateien, `/tmp/bl`): vor dem Benutzen anpassen.

1. `konvertieren.py`: GLB auf 40.000 Dreiecke verkleinern, auf 1,75 m bringen, als FBX mit Textur.
2. `reparieren.py`: Netz dicht machen (nur nötig, wenn Mixamo das Modell ablehnt) und OBJ exportieren.
3. Mixamo (macht Christopher selbst, mit seinem Konto): OBJ samt Textur als ZIP hochladen, Figur riggen,
   "Breathing Idle" als "FBX Binary, With Skin" laden.
4. `nach_mixamo.py`: Flächen doppelseitig machen (sonst Löcher) und `jacke.py` anwenden.
   Ergebnis `<Name>_Idle.fbx` ist das Skelett-Mesh.
5. `geste.py -- <bewegung.fbx> <ziel.fbx> <Name>`: weitere Bewegungen auf das Skelett der Figur übertragen.
   Ohne Netz exportierte Dateien machen die Figur in Unreal winzig, darum immer diesen Weg nehmen.
   (`bewegung.py` ist die ältere Fassung mit eingebetteter Textur.)

`jacke.py` trennt Jacke/Weste von den Armknochen. Seine Maße sind auf Sepp abgestimmt:
bei jeder neuen Figur am gerenderten Bild prüfen.

## Import in Unreal
Ordner `Content/Figuren/<Rolle>`. Zuerst das Skelett-Mesh, die Bewegungen mit genau diesem Skelett
und "nur Animationen". Der Name muss `Idle`, `Walk`, `Wav`, `Angry`, `Nod`, `Shake`, `Happy`,
`Rest` oder `Dismiss` enthalten. Keine zweite Datei mit demselben Wort im Namen liegen lassen.

## Brillen
TRELLIS verzieht dünne Brillengestelle. Ausgangsbild ohne Brille nehmen und die Brille am Modell ergänzen.
