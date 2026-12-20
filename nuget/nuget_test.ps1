$ErrorActionPreference = 'Stop'
$metadata = ([xml](Get-Content "$PSScriptRoot\Package.nuspec" -Raw)).package.metadata
$root = Join-Path $PSScriptRoot "..\build\nuget-test\$([guid]::NewGuid())"
New-Item -ItemType Directory -Path $root | Out-Null
$source = Join-Path $PSScriptRoot '..\build\x64\bin\exiv2.dll'
$image = (Resolve-Path "$PSScriptRoot\..\test\data\exiv2-bug2565.jpg").Path

@'
using System.Runtime.InteropServices;

class Program
{
    [DllImport("exiv2.dll", CallingConvention = CallingConvention.Cdecl)]
    static extern int GetOrientation([MarshalAs(UnmanagedType.LPWStr)] string path);

    static int Main(string[] args) => GetOrientation(args[0]) == 6 ? 0 : 1;
}
'@ | Set-Content "$root\Program.cs"

foreach ($tfm in 'net462', 'net8.0-windows') {
    @"
<Project Sdk="Microsoft.NET.Sdk">
  <PropertyGroup>
    <OutputType>Exe</OutputType>
    <TargetFramework>$tfm</TargetFramework>
    <PlatformTarget>x64</PlatformTarget>
  </PropertyGroup>
  <ItemGroup>
    <PackageReference Include="$($metadata.id)" Version="[$($metadata.version)]" />
  </ItemGroup>
</Project>
"@ | Set-Content "$root\Consumer.csproj"
    $output = Join-Path $root $tfm
    dotnet build "$root\Consumer.csproj" -c Release -o $output --source $PSScriptRoot "-p:RestorePackagesPath=$root\packages"
    if ($LASTEXITCODE) { throw "Build failed for $tfm" }
    $native = if ($tfm -eq 'net462') { 'exiv2.dll' } else { 'runtimes\win-x64\native\exiv2.dll' }
    if ((Get-FileHash "$output\$native").Hash -ne (Get-FileHash $source).Hash) { throw "Incorrect DLL for $tfm" }
    & "$output\Consumer.exe" $image
    if ($LASTEXITCODE) { throw "GetOrientation failed for $tfm" }
    Write-Host "$tfm passed"
}
