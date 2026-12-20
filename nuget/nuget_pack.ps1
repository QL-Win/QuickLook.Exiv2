$ErrorActionPreference = 'Stop'
$dll = Join-Path $PSScriptRoot '..\build\x64\bin\exiv2.dll'
if (-not (Test-Path -LiteralPath $dll -PathType Leaf)) {
    throw 'Run build\build64.bat before packing.'
}

dotnet pack (Join-Path $PSScriptRoot 'Package.nuspec') --output $PSScriptRoot
if ($LASTEXITCODE) { throw 'NuGet pack failed.' }
