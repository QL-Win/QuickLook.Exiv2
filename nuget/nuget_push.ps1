param([string]$ApiKey = $env:NUGET_API_KEY)

$ErrorActionPreference = 'Stop'
if (-not $ApiKey) { throw 'Set NUGET_API_KEY or supply -ApiKey.' }
$metadata = ([xml](Get-Content "$PSScriptRoot\Package.nuspec" -Raw)).package.metadata
$package = Join-Path $PSScriptRoot "$($metadata.id).$($metadata.version).nupkg"
dotnet nuget push $package --api-key $ApiKey --source https://api.nuget.org/v3/index.json
if ($LASTEXITCODE) { throw 'NuGet push failed.' }
