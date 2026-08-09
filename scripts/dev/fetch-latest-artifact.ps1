#Requires -Version 5.1
$ErrorActionPreference = "Stop"
$Repo = "TimoVinkk/xLights"
$Workflow = "effect-blocks-win-ci.yml"
$ArtifactName = "xLights_Exe"
$OutRoot = Join-Path $PSScriptRoot "..\..\artifacts"
New-Item -ItemType Directory -Force -Path $OutRoot | Out-Null

Write-Host "Fetching latest successful run for $Workflow on effect-blocks..."
$runId = gh run list --repo $Repo --workflow $Workflow --branch effect-blocks --limit 20 --json databaseId,conclusion,status `
  | ConvertFrom-Json `
  | Where-Object { $_.conclusion -eq "success" } `
  | Select-Object -First 1 -ExpandProperty databaseId

if (-not $runId) {
  Write-Error "No successful run found. Push to effect-blocks and wait for CI, or use workflow_dispatch."
}

$dest = Join-Path $OutRoot $ArtifactName
if (Test-Path $dest) { Remove-Item -Recurse -Force $dest }
New-Item -ItemType Directory -Force -Path $dest | Out-Null

Write-Host "Downloading artifact from run $runId to $dest"
gh run download $runId --repo $Repo --name $ArtifactName --dir $dest
Write-Host "Done. Set XLIGHTS_ARTIFACT_DIR to the folder containing xLights.exe, or run scripts\dev\run-from-artifact.bat"
