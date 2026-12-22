# Publishes the self-contained single-file Windows launcher for a release package:
# Outbreak.Launcher.exe, its controller adapter (XINPUT1_4.dll), the movie decoder check and
# the .NET runtime licences in LICENSES/. tools/release/release.py packages the result with the
# game source (release.yml, job "package-windows"). Needs Visual Studio C++ tools and VULKAN_SDK
# (the Vulkan headers), like build.ps1.
param(
    [Parameter(Mandatory=$true)][string]$Output,
    [Parameter(Mandatory=$true)][string]$Version
)
$ErrorActionPreference = 'Stop'
$Output = [IO.Path]::GetFullPath($Output)
if (Test-Path -LiteralPath $Output) { throw 'Choose a new launcher output directory.' }
if ($Version -notmatch '^\d+\.\d+\.\d+$') { throw 'Use a numeric three-part version.' }
& (Join-Path $PSScriptRoot 'build.ps1')
if ($LASTEXITCODE) { throw 'Launcher build failed.' }
. (Join-Path $PSScriptRoot 'dotnet-sdk.ps1')
$dotnet = Find-LauncherDotNet
$project = Join-Path $PSScriptRoot 'desktop/Reo.Launcher.Desktop.csproj'
& $dotnet publish $project -c Release -r win-x64 --self-contained true -o $Output --nologo `
    /p:PublishSingleFile=true /p:IncludeNativeLibrariesForSelfExtract=true /p:EnableCompressionInSingleFile=true `
    /p:SatelliteResourceLanguages=en /p:DebugType=None /p:DebugSymbols=false ("/p:Version=" + $Version)
if ($LASTEXITCODE) { throw 'Single-file launcher publish failed.' }
# The project ships XINPUT1_4.dll beside the launcher on purpose (ExcludeFromSingleFile); any
# other DLL or runtime JSON there means the bundle is incomplete.
$loose = @(Get-ChildItem -LiteralPath $Output -File | Where-Object {
    ($_.Extension -eq '.dll' -and $_.Name -ne 'XINPUT1_4.dll') -or $_.Name -like 'Outbreak.Launcher.*.json' })
if ($loose.Count) { throw ('Single-file publish left runtime files beside the launcher: ' + ($loose.Name -join ', ')) }
foreach ($native in @('XINPUT1_4.dll', 'reo-movie-check.exe')) {
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot "artifacts/native/$native") -Destination $Output -Force
}
# The bundle embeds runtimeconfig.json; read the copy the publish build wrote for the runtime's licences.
$runtimeConfigPath = (& $dotnet msbuild $project -nologo -getProperty:ProjectRuntimeConfigFilePath `
    /p:Configuration=Release /p:RuntimeIdentifier=win-x64 /p:SelfContained=true | Select-Object -Last 1).Trim()
if ($LASTEXITCODE -or !(Test-Path -LiteralPath $runtimeConfigPath)) { throw 'Missing self-contained runtime configuration.' }
$runtimeConfig = Get-Content -LiteralPath $runtimeConfigPath -Raw | ConvertFrom-Json
if (!$runtimeConfig.runtimeOptions.includedFrameworks) { throw 'Runtime configuration is not self-contained.' }
$nuget = if ($env:NUGET_PACKAGES) { $env:NUGET_PACKAGES } else { Join-Path $env:USERPROFILE '.nuget/packages' }
$licenses = Join-Path $Output 'LICENSES'
New-Item -ItemType Directory -Path $licenses -Force | Out-Null
foreach ($framework in $runtimeConfig.runtimeOptions.includedFrameworks) {
    $package = Join-Path $nuget ($framework.name.ToLowerInvariant() + '.runtime.win-x64/' + $framework.version)
    if (!(Test-Path -LiteralPath $package)) { throw 'Missing self-contained runtime licence package.' }
    Get-ChildItem -LiteralPath $package -File | Where-Object { $_.Name -match '^(LICENSE|THIRD-PARTY-NOTICES)' } | ForEach-Object {
        Copy-Item -LiteralPath $_.FullName -Destination (Join-Path $licenses ($framework.name + '-' + $_.Name))
    }
}
Write-Output $Output
