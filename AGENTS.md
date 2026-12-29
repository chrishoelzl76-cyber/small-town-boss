# Regeln für Gemini / Antigravity: Small Town Boss

Unreal Engine 5.9, C++. Christopher kann nicht programmieren: antworte auf Deutsch, kurz und einfach.
Führe Befehle selbst aus und erkläre nur, was Christopher klicken muss.

## Vor jeder Änderung
1. `git status` prüfen. Liegen ungespeicherte Änderungen herum, erst nachfragen, nichts verwerfen.
2. `git switch main` und `git pull`. Immer vom neuesten Stand ausgehen.
3. Neuen Branch anlegen: `git switch -c gemini/kurze-beschreibung`.

## Beim Programmieren
- Code liegt nur in `Source/SmallTownBoss/`. Direkt in `Source/` nichts anlegen.
- Nur die nötigen Zeilen ändern. Nie eine ganze Datei neu schreiben oder kürzen, nie „Rest bleibt gleich“.
- Keine vorhandene Funktion oder Funktion im Spiel entfernen, außer Christopher verlangt es.
- Wer in einer `.h` etwas deklariert, schreibt auch die Definition in der `.cpp`, und jedes neue `#include` dazu.
- Eigene Typen beginnen mit `FSTB` oder `ESTB` (sonst Namensstreit mit Unreal).
- Lokale Variablen nie so nennen wie eine Member-Variable (Unreal bricht sonst ab).
- UObject-Zeiger, die länger leben, brauchen `UPROPERTY()` oder `TWeakObjectPtr`.
- Eine Aufgabe nach der anderen. Keine Umbauten, nach denen niemand gefragt hat.

## Vor dem Hochladen: wirklich bauen
1. Christopher bitten, Unreal zu schließen.
2. Den Ordner `Source` in das Unreal-Projekt `C:\Unreal\SmallTownBoss` kopieren. Sonst dort nichts ändern, `Content/` nie anfassen.
3. Bauen (Pfad der Engine prüfen):
   `"C:\Program Files\Epic Games\UE_5.9\Engine\Build\BatchFiles\Build.bat" SmallTownBossEditor Win64 Development -Project="C:\Unreal\SmallTownBoss\SmallTownBoss.uproject" -WaitMutex`
4. Fehler beheben, bis der Build durchläuft. Nichts hochladen, was nicht baut.
5. Christopher testen lassen.

## Hochladen
1. `git add` nur für die geänderten Dateien, dann `git commit` mit kurzer deutscher Beschreibung.
2. `git push -u origin <branch>`. Nie direkt auf `main`, nie `--force`.
3. Christopher diesen Link geben: `https://github.com/chrishoelzl76-cyber/small-town-boss/compare/main...<branch>?expand=1`
   Dort „Create pull request“, dann „Merge pull request“.

Nie ins Repo: API-Schlüssel, Passwörter, `Binaries/`, `Intermediate/`, `Saved/`, `DerivedDataCache/`.
Nicht über „Add file → Upload files“ auf der GitHub-Seite hochladen.
