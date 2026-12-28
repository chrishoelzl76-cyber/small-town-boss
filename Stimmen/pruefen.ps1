# Zeigt, welche Saetze schon mit der gewaehlten Stimme gesprochen sind. Kostet nichts, aendert nichts.
$hier = $PSScriptRoot
$namen = @{ '0'='Oma Resi'; '1'='Mama Monika'; '2'='Papa Josef'; '3'='Bauer Sepp'; '4'='Frau Gruber'; '5'='Postler Karl'; '6'='Student Kevin'; '7'='Friseurin Nicole'; '8'='Mia'; '9'='Schulbub Tobi'; '10'='Fahrgast'; '11'='Ein Fremder'; '12'='Saenger Franzi'; '80'='Zurufe Mann'; '81'='Zurufe Frau'; '82'='Zurufe Kind'; '90'='Du (Fahrer)'; '91'='Radio'; '92'='Du (Fahrerin)'; '13'='Wirtin Hanni'; '14'='Baeckerin Leni'; '15'='Mechaniker Toni'; '16'='Rudi Kranz'; '17'='Buergermeisterin Moser'; '18'='Pfarrer Benedikt'; '19'='Frau Pichler'; '20'='Inspektor Hubert'; '21'='Pfandleiher Ziegler'; '22'='Autohaendler Mario'; '23'='Tankwartin Jessi'; '24'='Doktorin Amara'; '25'='Altfahrer Walter'; '26'='Trafikantin Gerti'; '27'='Imbisswirt Mehmet'; '28'='Lehrerin Sabine'; '29'='Kommandant Ferdl'; '30'='Reporterin Lisa'; '31'='Dominik Kranz'; '32'='Alex' }
$wahl = @{}
if (Test-Path (Join-Path $hier 'wahl.csv')) { Import-Csv (Join-Path $hier 'wahl.csv') | ForEach-Object { $wahl[$_.rolle] = $_.id } }
$fertig = @{}
if (Test-Path (Join-Path $hier 'fertig.txt')) { Get-Content (Join-Path $hier 'fertig.txt') | ForEach-Object { if ($_) { $fertig[$_.Split('|')[0]] = $_ } } }
$saetze = @(Import-Csv (Join-Path $hier 'saetze.csv') -Delimiter ';' -Encoding UTF8)

$zeilen = @("Figur              neu gesprochen   Hinweis")
$fehlt = 0; $zeichen = 0; $erste = @{}
foreach ($r in ($namen.Keys | Sort-Object { [int]$_ })) {
  $alle = @($saetze | Where-Object { $_.rolle -eq $r })
  $offen = @($alle | Where-Object { -not $wahl[$r] -or $fertig[$_.datei] -ne ($_.datei + '|' + $wahl[$r]) })
  $hinweis = ''
  if (-not $wahl[$r]) { $hinweis = 'noch keine Stimme gewaehlt' }
  elseif ($wahl[$r] -eq 'spaeter') { $hinweis = 'mit 0 ausgelassen' }
  elseif ($erste[$wahl[$r]]) { $hinweis = 'gleiche Stimme wie ' + $erste[$wahl[$r]] }
  else { $erste[$wahl[$r]] = $namen[$r] }
  $fehlt += $offen.Count
  $offen | ForEach-Object { $zeichen += $_.text.Length }
  $zeilen += "{0,-18} {1,4} von {2,-6}  {3}" -f $namen[$r], ($alle.Count - $offen.Count), $alle.Count, $hinweis
}
$zeilen += ""
$zeilen += "Noch nicht neu: $fehlt Saetze, etwa $zeichen Credits."
$zeilen | ForEach-Object { Write-Host $_ }
Set-Content -Path (Join-Path $hier 'Pruefbericht.txt') -Value $zeilen -Encoding UTF8
