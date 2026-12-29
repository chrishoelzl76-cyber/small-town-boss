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

# Rolle, Figur, Namen deiner Stimmen (die erste vorhandene wird vorgeschlagen)
$rollen = [ordered]@{
  '0'  = @('Oma Resi', 'Resi')
  '1'  = @('Mama Monika', 'Monika')
  '2'  = @('Papa Josef', 'Josef')
  '3'  = @('Bauer Sepp', 'Sepp')
  '4'  = @('Frau Gruber', 'Gruber')
  '5'  = @('Postler Karl', 'Karl')
  '6'  = @('Student Kevin', 'Kevin')
  '7'  = @('Friseurin Nicole', 'Nicole')
  '8'  = @('Mia (Kind)', 'Mia')
  '9'  = @('Schulbub Tobi', 'Tobi;Mia')
  '10' = @('Fahrgast', 'Fahrgast;Karl')
  '11' = @('Ein Fremder', 'Fremder;Josef')
  '12' = @('Saenger Franzi', 'Franzi')
  '13' = @('Wirtin Hanni', 'Hanni')
  '14' = @('Baeckerin Leni', 'Leni')
  '15' = @('Mechaniker Toni', 'Toni')
  '16' = @('Rudi Kranz', 'Kranz')
  '17' = @('Buergermeisterin Moser', 'Moser')
  '18' = @('Pfarrer Benedikt', 'Benedikt')
  '19' = @('Frau Pichler', 'Pichler')
  '20' = @('Inspektor Hubert', 'Hubert')
  '21' = @('Pfandleiher Ziegler', 'Ziegler')
  '22' = @('Autohaendler Mario', 'Mario')
  '23' = @('Tankwartin Jessi', 'Jessi')
  '24' = @('Doktorin Amara', 'Amara')
  '25' = @('Altfahrer Walter', 'Walter')
  '26' = @('Trafikantin Gerti', 'Gerti')
  '27' = @('Imbisswirt Mehmet', 'Mehmet')
  '28' = @('Lehrerin Sabine', 'Sabine')
  '29' = @('Kommandant Ferdl', 'Ferdl')
  '30' = @('Reporterin Lisa', 'Lisa')
  '31' = @('Dominik Kranz', 'Dominik')
  '32' = @('Alex', 'Alex;Nicole')
  '80' = @('Zurufe Mann', 'Sepp')
  '81' = @('Zurufe Frau', 'Gruber')
  '82' = @('Zurufe Kind', 'Mia')
  '90' = @('Du (Fahrer)', 'Fahrer;Kevin')
  '91' = @('Radio', 'Radio;Josef')
  '92' = @('Du (Fahrerin)', 'Fahrerin')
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
$neuWaehlen = @($rollen.Keys | Where-Object { -not $wahl[$_] }).Count -gt 0
if (-not $neuWaehlen) { $neuWaehlen = (Read-Host "Stimmen neu waehlen? J oder N") -eq 'j' }
if ($neuWaehlen) {
  Write-Host ""; Write-Host "Ich hole die Hoerproben (kostet nichts) ..."
  # Zuerst deine eigenen Stimmen, dann Dialektstimmen aus der Library
  $kandidaten = @($eigene | Where-Object { $_.category -ne 'premade' } | Sort-Object name)
  $anzahlEigene = $kandidaten.Count
  foreach ($akzent in 'austrian', 'bavarian') {
    foreach ($k in (Suche "page_size=30&language=de&accent=$akzent")) {
      if (-not ($kandidaten | Where-Object { $_.voice_id -eq $k.voice_id })) { $kandidaten += $k }
    }
  }
  if ($kandidaten.Count -eq 0) { Write-Host "Keine Stimme gefunden. Speichere zuerst Stimmen unter My Voices." -ForegroundColor Red; return }
  $html = '<!doctype html><meta charset="utf-8"><title>Stimmen anhoeren</title><body style="font-family:sans-serif;max-width:700px;margin:auto">'
  $html += '<h2>Deine Stimmen</h2>'
  for ($i = 0; $i -lt $kandidaten.Count; $i++) {
    if ($i -eq $anzahlEigene) { $html += '<h2>Aus der Library: Oesterreich und Bayern</h2>' }
    $k = $kandidaten[$i]
    $info = (@($k.gender, $k.age, $k.accent) | Where-Object { $_ }) -join ', '
    $html += "<p><b>$($i + 1)</b> " + [Net.WebUtility]::HtmlEncode("$($k.name)  $info")
    if ($k.preview_url) { $html += "<br><audio controls preload=`"none`" src=`"" + [Net.WebUtility]::HtmlEncode($k.preview_url) + "`"></audio>" }
    $html += "</p>"
  }
  $seite = Join-Path $hier 'Anhoeren.html'
  Set-Content -Path $seite -Value $html -Encoding UTF8
  Invoke-Item $seite
  Write-Host "Im Browser kannst du jetzt alle Stimmen anhoeren." -ForegroundColor Yellow
  Write-Host "Tippe dann hier je Figur die Nummer ein. Enter nimmt den Vorschlag."
  Write-Host "Mit 0 laesst du eine Figur fuer spaeter aus."
  foreach ($r in $rollen.Keys) {
    $vorschlag = 0; $behalten = $false
    if ($wahl[$r] -and $wahl[$r] -ne 'spaeter') {
      $behalten = $true
      for ($i = 0; $i -lt $kandidaten.Count; $i++) { if ($kandidaten[$i].voice_id -eq $wahl[$r]) { $vorschlag = $i + 1; $behalten = $false; break } }
    }
    if (-not $vorschlag -and -not $behalten) {
      foreach ($name in $rollen[$r][1].Split(';')) {
        for ($i = 0; $i -lt $anzahlEigene; $i++) { if ($kandidaten[$i].name -like "*$name*") { $vorschlag = $i + 1; break } }
        if ($vorschlag) { break }
      }
    }
    do {
      $text = "Nummer fuer " + $rollen[$r][0]
      if ($behalten) { $text += " (Enter = alte Stimme behalten)" }
      elseif ($vorschlag) { $text += " (Enter = $vorschlag, $($kandidaten[$vorschlag - 1].name))" }
      $eingabe = Read-Host $text
      if (-not $eingabe -and $vorschlag) { $eingabe = "$vorschlag" }
      $n = -1; if ($eingabe) { if (-not [int]::TryParse($eingabe, [ref]$n)) { $n = -1 } }
    } until (($behalten -and -not $eingabe) -or ($n -ge 0 -and $n -le $kandidaten.Count))
    if ($behalten -and -not $eingabe) { continue }
    if ($n -eq 0) {
      $wahl[$r] = 'spaeter'
      $rollen.Keys | Where-Object { $wahl[$_] } | ForEach-Object { [pscustomobject]@{ rolle = $_; id = $wahl[$_] } } | Export-Csv $wahlDatei -NoTypeInformation
      continue
    }
    $k = $kandidaten[$n - 1]
    $id = $k.voice_id
    if ($k.public_owner_id -and -not ($eigene | Where-Object { $_.voice_id -eq $id })) {
      try {
        $neu = Invoke-RestMethod -Method Post -Headers $kopf -ContentType 'application/json' `
          -Uri "$basis/voices/add/$($k.public_owner_id)/$id" -Body (@{ new_name = "STB $($k.name)" } | ConvertTo-Json)
        if ($neu.voice_id) { $id = $neu.voice_id }
        $eigene += [pscustomobject]@{ voice_id = $id; category = 'professional' }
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
if (Test-Path $fertigDatei) { Get-Content $fertigDatei | ForEach-Object { if ($_) { $fertig[$_.Split('|')[0]] = $_ } } }

function Fertig($satz) { return $fertig[$satz.datei] -eq ($satz.datei + '|' + $wahl[$satz.rolle]) }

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
  $marke = $satz.datei + '|' + $wahl[$satz.rolle]
  # je Datei zaehlt nur die letzte Stimme
  $fertig[$satz.datei] = $marke
  Add-Content $fertigDatei $marke
}

try {
  # Zuerst eine Probe je Rolle
  $proben = foreach ($r in $rollen.Keys) { if ($wahl[$r] -eq 'spaeter') { continue }; $saetze | Where-Object { $_.rolle -eq $r } | Select-Object -First 1 }
  Write-Host ""; Write-Host "Probe: ein Satz je Rolle ..."
  $ordner = Join-Path $hier 'Proben'
  New-Item -ItemType Directory -Force $ordner | Out-Null
  foreach ($p in $proben) {
    if (-not (Fertig $p)) { Sprich $p }
    $name = ($rollen[$p.rolle][0] -replace '[^A-Za-z ]', '') + '.wav'
    Copy-Item (Join-Path $audio ($p.datei + '.wav')) (Join-Path $ordner $name) -Force
  }
  Invoke-Item $ordner
  Write-Host "Die Proben liegen im Ordner Stimmen\Proben. Hoer sie an." -ForegroundColor Yellow
  Write-Host "Passt eine Stimme nicht, druecke N, starte neu und waehle mit J neu."
  $rest = @($saetze | Where-Object { $wahl[$_.rolle] -ne 'spaeter' -and -not (Fertig $_) })
  $braucht = 0; $rest | ForEach-Object { $braucht += $_.text.Length }
  Write-Host "Die restlichen $($rest.Count) Saetze brauchen etwa $braucht Credits."
  try {
    $abo = Invoke-RestMethod -Uri "$basis/user/subscription" -Headers $kopf
    Write-Host "Du hast noch $($abo.character_limit - $abo.character_count) Credits."
  } catch {}
  if ((Read-Host "Jetzt alle restlichen Saetze sprechen? J oder N") -ne 'j') { return }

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
