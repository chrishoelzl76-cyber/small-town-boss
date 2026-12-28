# Small Town Boss: alle Saetze mit ElevenLabs neu sprechen
$ErrorActionPreference = 'Stop'
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
$modell = 'eleven_v3'
$hier = $PSScriptRoot
$audio = Join-Path (Split-Path $hier -Parent) 'Audio'
$sicherung = Join-Path (Split-Path $hier -Parent) 'Audio_alt'
$fertigDatei = Join-Path $hier 'fertig.txt'
$wahlDatei = Join-Path $hier 'wahl.csv'

if (-not (Test-Path $audio)) { Write-Host "Der Ordner Audio fehlt. Bitte Stimmen nach C:\Unreal\SmallTownBoss entpacken." -ForegroundColor Red; return }

# Rolle, Name, Vorschlaege aus der Voice Library (Name=ID), Zusatzsuche (Geschlecht, Alter)
$rollen = [ordered]@{
  '0'  = @('Oma Resi', 'Melissa=paJLeKT4SGdqKEMFGc6U', 'female,old')
  '1'  = @('Mama Monika', 'Louisa=1iF3vHdwHKuVKSPDK23Z;Kerstin=NVSsZwbSE09CUqFt7WmS', '')
  '2'  = @('Papa Josef', 'Dieter=cLemPw4efsDYbUMhZbhl;Stephan=IWm8DnJ4NGjFI7QAM5lM', '')
  '3'  = @('Bauer Sepp', 'Michael Danisch=87AwpS6yC86wa2WglbsK;Helmut=5KvpaGteYkNayiswuX2h', 'male,old')
  '4'  = @('Frau Gruber', 'Mila=dCnu06FiOZma2KVNUoPZ;Julia=5XpnZmJA35ZNSAZfsjaz', '')
  '5'  = @('Postler Karl', 'Anton=Ay1WwRHxUsu3hEeAp8JZ;Peter=wDnxGeJ6u1xICsO4Agdh', '')
  '6'  = @('Student Kevin', 'Ben=aTTiK3YzK3dXETpuDE2h;Juan=lx8LAX2EUAKftVz0Dk5z', '')
  '7'  = @('Friseurin Nicole', 'Susi=v3V1d2rk6528UrLKRuy8;Ava=AnvlJBAqSLDzEevYr9Ap', '')
  '8'  = @('Mia (Kind)', 'Lolo=vTJTqNHBdjAKhdigDXCC;Alice=3BJlzlfZWFVNGCc1ha9m', '')
  '9'  = @('Schulbub Tobi', 'Ela=NE7AIW5DoJ7lUosXV2KR;Lolo=vTJTqNHBdjAKhdigDXCC', '')
  '10' = @('Fahrgast', 'Markus=bVOjN7kZvgHpaTG6B3zK;Manuel=s5Ck9ZGHGnX8GsAkilrd', '')
  '11' = @('Ein Fremder', 'Horst=YgfD7xnpDbkAqDwKKlOz;Leo=czb8zR3V35utWZxvKd9a', '')
  '12' = @('Saenger Franzi', 'Lucius=ekJ0doQ5Wa25P7W5HCj7;Horst=YgfD7xnpDbkAqDwKKlOz', '')
  '80' = @('Zurufe Mann', 'Markus=bVOjN7kZvgHpaTG6B3zK;Dieter=cLemPw4efsDYbUMhZbhl', '')
  '81' = @('Zurufe Frau', 'Kerstin=NVSsZwbSE09CUqFt7WmS;Louisa=1iF3vHdwHKuVKSPDK23Z', '')
  '82' = @('Zurufe Kind', 'Lolo=vTJTqNHBdjAKhdigDXCC;Ela=NE7AIW5DoJ7lUosXV2KR', '')
  '90' = @('Du (Fahrer)', 'Manuel=s5Ck9ZGHGnX8GsAkilrd;Stephan=IWm8DnJ4NGjFI7QAM5lM', '')
  '91' = @('Radio', 'Max=xvJlFDEsGD0zHqHqKFVJ;Anton=Ay1WwRHxUsu3hEeAp8JZ', '')
}

Write-Host ""
Write-Host "Den API-Schluessel findest du auf elevenlabs.io unter Developers, API Keys." 
$geheim = Read-Host "Schluessel hier einfuegen (Rechtsklick) und Enter" -AsSecureString
$schluessel = [Runtime.InteropServices.Marshal]::PtrToStringAuto([Runtime.InteropServices.Marshal]::SecureStringToBSTR($geheim))
$kopf = @{ 'xi-api-key' = $schluessel.Trim() }

$basis = 'https://api.elevenlabs.io/v1'
try { $eigene = @((Invoke-RestMethod -Uri "$basis/voices" -Headers $kopf).voices) }
catch { Write-Host "Anmeldung hat nicht geklappt: $($_.Exception.Message)" -ForegroundColor Red; return }

$gemerkt = @{}
function Suche($abfrage) {
  if (-not $gemerkt.ContainsKey($abfrage)) {
    try { $gemerkt[$abfrage] = @((Invoke-RestMethod -Uri "$basis/shared-voices?$abfrage" -Headers $kopf).voices) }
    catch { $gemerkt[$abfrage] = @() }
  }
  return $gemerkt[$abfrage]
}

# Stimme je Rolle waehlen (wird gemerkt)
$wahl = @{}
if (Test-Path $wahlDatei) { Import-Csv $wahlDatei | ForEach-Object { $wahl[$_.rolle] = $_.id } }
$offen = @($rollen.Keys | Where-Object { -not $wahl[$_] })
if ($offen.Count -gt 0) {
  Write-Host ""; Write-Host "Ich hole die Hoerproben (kostet nichts) ..."
  $liste = @{}
  $html = '<!doctype html><meta charset="utf-8"><title>Stimmen anhoeren</title><body style="font-family:sans-serif;max-width:700px;margin:auto">'
  foreach ($r in $offen) {
    $kandidaten = @()
    foreach ($paar in $rollen[$r][1].Split(';')) {
      $name, $id = $paar.Split('=')
      $treffer = Suche ("page_size=100&search=" + [uri]::EscapeDataString($name)) | Where-Object { $_.voice_id -eq $id } | Select-Object -First 1
      if ($treffer) { $kandidaten += $treffer }
    }
    if ($rollen[$r][2]) {
      $g, $alter = $rollen[$r][2].Split(',')
      $kandidaten += @(Suche "page_size=6&language=de&gender=$g&age=$alter" | Where-Object { $k = $_.voice_id; -not ($kandidaten | Where-Object { $_.voice_id -eq $k }) })
    }
    if ($kandidaten.Count -eq 0) { $kandidaten = @(Suche "page_size=6&language=de") }
    $liste[$r] = $kandidaten
    $html += "<h2>$($rollen[$r][0])</h2>"
    $n = 0
    foreach ($k in $kandidaten) {
      $n++
      $html += "<p><b>$n</b> " + [Net.WebUtility]::HtmlEncode($k.name) + "<br><audio controls preload=`"none`" src=`"" + [Net.WebUtility]::HtmlEncode($k.preview_url) + "`"></audio></p>"
    }
  }
  $seite = Join-Path $hier 'Anhoeren.html'
  Set-Content -Path $seite -Value $html -Encoding UTF8
  Invoke-Item $seite
  Write-Host "Im Browser kannst du jetzt alle Stimmen anhoeren." -ForegroundColor Yellow
  Write-Host "Tippe dann hier je Figur die Nummer ein. Nur Enter = 1."
  foreach ($r in $offen) {
    $kandidaten = @($liste[$r])
    if ($kandidaten.Count -eq 0) { Write-Host "Keine Stimme gefunden fuer $($rollen[$r][0]). Bitte Screenshot an Claude." -ForegroundColor Red; return }
    do {
      $eingabe = Read-Host ("Nummer fuer " + $rollen[$r][0] + " (1 bis " + $kandidaten.Count + ")")
      if (-not $eingabe) { $eingabe = '1' }
      $n = 0; [void][int]::TryParse($eingabe, [ref]$n)
    } until ($n -ge 1 -and $n -le $kandidaten.Count)
    $k = $kandidaten[$n - 1]
    $id = $k.voice_id
    if (-not ($eigene | Where-Object { $_.voice_id -eq $id })) {
      try {
        $neu = Invoke-RestMethod -Method Post -Headers $kopf -ContentType 'application/json' `
          -Uri "$basis/voices/add/$($k.public_owner_id)/$id" -Body (@{ new_name = "STB $($k.name)" } | ConvertTo-Json)
        if ($neu.voice_id) { $id = $neu.voice_id }
        $eigene += [pscustomobject]@{ voice_id = $id }
      }
      catch { Write-Host "Hinweis: Stimme liess sich nicht speichern, ich versuche sie direkt." }
    }
    $wahl[$r] = $id
    $rollen.Keys | Where-Object { $wahl[$_] } | ForEach-Object { [pscustomobject]@{ rolle = $_; id = $wahl[$_] } } | Export-Csv $wahlDatei -NoTypeInformation
  }
}

if (-not (Test-Path $sicherung)) { Write-Host "Sichere die alten Stimmen nach Audio_alt ..."; Copy-Item $audio $sicherung -Recurse }

$saetze = Import-Csv (Join-Path $hier 'saetze.csv') -Delimiter ';' -Encoding UTF8
$fertig = @{}
if (Test-Path $fertigDatei) { Get-Content $fertigDatei | ForEach-Object { $fertig[$_] = $true } }

function Sprich($satz) {
  $koerper = @{ text = $satz.text; model_id = $modell } | ConvertTo-Json
  $tmp = Join-Path $env:TEMP 'stb.pcm'
  Invoke-WebRequest -UseBasicParsing -Method Post -Headers $kopf -ContentType 'application/json; charset=utf-8' `
    -Uri ("https://api.elevenlabs.io/v1/text-to-speech/" + $wahl[$satz.rolle] + "?output_format=pcm_22050") `
    -Body ([Text.Encoding]::UTF8.GetBytes($koerper)) -OutFile $tmp
  $roh = [IO.File]::ReadAllBytes($tmp)
  $anzahl = [int][Math]::Floor($roh.Length / 2)
  $werte = New-Object 'Int16[]' $anzahl
  [Buffer]::BlockCopy($roh, 0, $werte, 0, $anzahl * 2)
  # Alle gleich laut machen
  $spitze = 1
  foreach ($w in $werte) { $a = [Math]::Abs([int]$w); if ($a -gt $spitze) { $spitze = $a } }
  $faktor = [Math]::Min(4.0, 26000.0 / $spitze)
  for ($i = 0; $i -lt $anzahl; $i++) { $werte[$i] = [int16]($werte[$i] * $faktor) }
  [Buffer]::BlockCopy($werte, 0, $roh, 0, $anzahl * 2)
  $datei = [IO.File]::Create((Join-Path $audio ($satz.datei + '.wav')))
  $s = New-Object IO.BinaryWriter($datei)
  $s.Write([Text.Encoding]::ASCII.GetBytes('RIFF')); $s.Write([int](36 + $anzahl * 2))
  $s.Write([Text.Encoding]::ASCII.GetBytes('WAVEfmt ')); $s.Write([int]16); $s.Write([int16]1); $s.Write([int16]1)
  $s.Write([int]22050); $s.Write([int]44100); $s.Write([int16]2); $s.Write([int16]16)
  $s.Write([Text.Encoding]::ASCII.GetBytes('data')); $s.Write([int]($anzahl * 2)); $s.Write($roh, 0, $anzahl * 2)
  $s.Close()
  Add-Content $fertigDatei $satz.datei
  $fertig[$satz.datei] = $true
}

try {
  # Zuerst eine Probe je Rolle
  $proben = foreach ($r in $rollen.Keys) { $saetze | Where-Object { $_.rolle -eq $r } | Select-Object -First 1 }
  Write-Host ""; Write-Host "Probe: ein Satz je Rolle ..."
  $ordner = Join-Path $hier 'Proben'
  New-Item -ItemType Directory -Force $ordner | Out-Null
  foreach ($p in $proben) {
    if (-not $fertig[$p.datei]) { Sprich $p }
    $name = ($rollen[$p.rolle][0] -replace '[^A-Za-z ]', '') + '.wav'
    Copy-Item (Join-Path $audio ($p.datei + '.wav')) (Join-Path $ordner $name) -Force
  }
  Invoke-Item $ordner
  Write-Host "Die Proben liegen im Ordner Stimmen\Proben. Hoer sie an." -ForegroundColor Yellow
  Write-Host "Passt eine Stimme nicht, druecke N. Dann kannst du beim naechsten Start neu waehlen."
  if ((Read-Host "Jetzt alle restlichen Saetze sprechen? J oder N") -ne 'j') {
    $neu = Read-Host "Fuer welche Figuren neu waehlen? Namen mit Komma, leer = alle"
    $weg = @($rollen.Keys | Where-Object { $name = $rollen[$_][0]; -not $neu -or ($neu.Split(',') | Where-Object { $_.Trim() -and $name -like "*$($_.Trim())*" }) })
    foreach ($r in $weg) { $wahl.Remove($r); $saetze | Where-Object { $_.rolle -eq $r } | ForEach-Object { $fertig.Remove($_.datei) } }
    $rollen.Keys | Where-Object { $wahl[$_] } | ForEach-Object { [pscustomobject]@{ rolle = $_; id = $wahl[$_] } } | Export-Csv $wahlDatei -NoTypeInformation
    if ($wahl.Count -eq 0) { Remove-Item $wahlDatei -ErrorAction SilentlyContinue }
    Set-Content $fertigDatei @($fertig.Keys)
    Write-Host "Gemerkt. Starte das Programm neu."
    return
  }

  $rest = @($saetze | Where-Object { -not $fertig[$_.datei] })
  $k = 0
  foreach ($satz in $rest) {
    $k++
    Write-Progress -Activity "Spreche Saetze" -Status "$k von $($rest.Count)" -PercentComplete (100 * $k / $rest.Count)
    Sprich $satz
  }
  Write-Host "Fertig. Starte Unreal und drueck Play." -ForegroundColor Green
}
catch {
  Write-Host "Abgebrochen: $($_.Exception.Message)" -ForegroundColor Red
  if ($_.ErrorDetails) { Write-Host $_.ErrorDetails.Message }
  Write-Host "Mach einen Screenshot davon. Beim naechsten Start geht es dort weiter, wo es aufgehoert hat."
}
