<#
  Publishes a release on GitHub for the tag already pushed by the caller.

  The token is read from git's own credential helper inside this process, used
  for the two API calls and never printed or written anywhere.

  Usage:  .\scripts\publish-release.ps1 -Version 0.3.6
#>
param(
  [Parameter(Mandatory = $true)][string]$Version,
  [string]$Zip = '',
  [string]$BodyFile = ''
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
if (-not $Zip) { $Zip = Join-Path $root ('work\dist\cindylooper-' + $Version + '-win64.zip') }
if (-not (Test-Path $Zip)) { throw ('manca lo zip: ' + $Zip) }

# The repository slug comes from the configured remote, so the script cannot be
# pointed at another account by accident.
$remote = (git -C $root remote get-url origin).Trim()
if ($remote -notmatch 'github\.com[:/](?<slug>[^/]+/[^/.]+)') { throw 'remote github non riconosciuto' }
$slug = $Matches.slug

$token = $null
try {
  $cred = "protocol=https`nhost=github.com`n`n" | git credential fill
  foreach ($line in $cred) {
    if ($line -like 'password=*') { $token = $line.Substring('password='.Length).Trim() }
  }
  if (-not $token) { throw 'nessun token nel credential manager' }

  $headers = @{ Authorization = ('Bearer ' + $token); Accept = 'application/vnd.github+json' }
  $tag = 'v' + $Version
  # ReadAllText, not Get-Content: the latter can hand back an object that
  # ConvertTo-Json serializes as a wrapper instead of the plain string the API
  # expects.
  $body = if ($BodyFile) { [IO.File]::ReadAllText((Join-Path $root $BodyFile)) }
          else { 'CindyLooper ' + $Version }

  # The body is sent as UTF-8 bytes on purpose: PowerShell encodes a *string* body
  # with the console code page, so an accent in the notes reaches GitHub as an
  # invalid byte and the API answers "Problems parsing JSON".
  $payload = ConvertTo-Json -InputObject ([ordered]@{
    tag_name = $tag; name = 'CindyLooper ' + $Version; body = [string]$body
    draft = $false; prerelease = $false
  })
  $release = Invoke-RestMethod -Method Post -Uri ('https://api.github.com/repos/' + $slug + '/releases') `
    -Headers $headers -ContentType 'application/json; charset=utf-8' `
    -Body ([Text.Encoding]::UTF8.GetBytes($payload))
  Write-Output ('release: ' + $release.tag_name + ' id=' + $release.id)

  $asset = Invoke-RestMethod -Method Post `
    -Uri ('https://uploads.github.com/repos/' + $slug + '/releases/' + $release.id +
          '/assets?name=' + [Uri]::EscapeDataString((Split-Path -Leaf $Zip))) `
    -Headers $headers -ContentType 'application/zip' -InFile $Zip
  Write-Output ('asset: ' + $asset.name + ' ' + $asset.size + ' bytes  ' + $asset.browser_download_url)
}
finally {
  $token = $null
}
