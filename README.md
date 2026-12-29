# Small Town Boss

Life-Simulator von HC Brain Kick. Aktuell: Unreal-Prototyp mit dem Bus (Unreal Engine 5.9).

## Was liegt wo
| Ordner | Inhalt |
| --- | --- |
| `Source/` | der gesamte Programmcode (C++) |
| `Config/`, `SmallTownBoss.uproject` | Projekteinstellungen |
| `Audio/` | Geräusche, Radio und gesprochene Sätze |
| `Stimmen/` | Programm, das die Sätze mit ElevenLabs neu spricht |
| `werkzeug/` | Skripte, mit denen Sätze und erste Stimmen erzeugt wurden (zum Nachlesen, nicht eigenständig lauffähig) |

Starten und Steuerung: siehe `LIESMICH.md` (Stand Grundgerüst).

## Änderungen nachverfolgen
Auf GitHub unter **Commits** steht jeder Schritt. Ein Klick darauf zeigt, welche Zeilen sich geändert haben.
Die ersten Schritte wurden nachträglich aus den Zip-Paketen übernommen; Zwischenstände vor dem letzten lassen sich
nicht unbedingt einzeln bauen.

## Wie neue Stände ins Repo kommen
Für Claude-Threads, die am Spiel arbeiten:

1. Vor einer Änderung den aktuellen Stand aus diesem Repo holen.
2. Änderung als Commit mit kurzer deutscher Beschreibung hochladen und als Pull Request nach `main` anbieten.
3. Zip-Paket für den Laptop wie bisher liefern, mit demselben Stand wie im Commit.

Programmcode gehört nach `Source/SmallTownBoss/`. Dateien direkt in `Source/` baut Unreal nicht mit.

Nie ins Repo: API-Schlüssel oder Passwörter, `Binaries/`, `Intermediate/`, `Saved/`, `DerivedDataCache/`.
Der ElevenLabs-Schlüssel wird nur beim Start des Programms eingetippt und nirgends gespeichert.
Wurden die Stimmen am Laptop neu gesprochen, liegen die neuen Dateien zunächst nur dort.
