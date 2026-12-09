# Copies the KNOKKIN' theme streets into the plugin and checks that every theme has its picture.
#   add-themes.cmd                 copy the set from the mockup folder
#   add-themes.cmd -Build          copy, then build the plugin
#   add-themes.cmd -From <folder>  copy from another folder
param(
    [string]$From = (Join-Path (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent) 'web\assets\scenes\export'),
    [switch]$Build
)

$ErrorActionPreference = 'Stop'
$app  = Split-Path $PSScriptRoot -Parent
$To   = Join-Path $app 'assets\scenes\export'
$csv  = Join-Path $From 'manifest.csv'

Write-Host "KNOKKIN' themes"
Write-Host "  from $From"
Write-Host "  to   $To"

if (-not (Test-Path $csv)) { Write-Host "ERROR: no manifest.csv in that folder." -ForegroundColor Red; exit 1 }
$jpgs = @(Get-ChildItem -Path $From -Filter *.jpg -File)
if ($jpgs.Count -eq 0) { Write-Host "ERROR: no JPG files in that folder." -ForegroundColor Red; exit 1 }

New-Item -ItemType Directory -Force -Path $To | Out-Null

# a file that is no longer in the set must not stay behind and show up under an old name
Get-ChildItem -Path $To -File | Where-Object { $_.Extension -in '.jpg', '.csv' } | ForEach-Object {
    if (-not (Test-Path (Join-Path $From $_.Name))) { Remove-Item $_.FullName -Force }
}

Copy-Item -Path (Join-Path $From '*.jpg') -Destination $To -Force
Copy-Item -Path $csv -Destination $To -Force

$rows    = @(Import-Csv (Join-Path $To 'manifest.csv'))
$missing = @($rows | Where-Object { -not (Test-Path (Join-Path $To $_.file)) })
$extra   = @(Get-ChildItem -Path $To -Filter *.jpg -File | Where-Object { $rows.file -notcontains $_.Name })

Write-Host ("  themes in manifest: {0}" -f $rows.Count)
Write-Host ("  JPG files copied:   {0}" -f $jpgs.Count)
Write-Host ("  themes with no file: {0}" -f $missing.Count)
if ($missing.Count -gt 0) { Write-Host ("  missing: " + (($missing | ForEach-Object { $_.file }) -join ', ')) -ForegroundColor Yellow }
if ($extra.Count -gt 0)   { Write-Host ("  files not in manifest: " + (($extra | ForEach-Object { $_.Name }) -join ', ')) -ForegroundColor Yellow }

if ($Build) {
    Write-Host "  building..."
    dotnet build (Join-Path $app 'Subline.csproj') -nologo -v q
    if ($LASTEXITCODE -ne 0) { Write-Host "ERROR: the build failed." -ForegroundColor Red; exit 1 }
    Write-Host "  build ok"
}

Write-Host "Done. Start the plugin and every theme shows its own street." -ForegroundColor Green
