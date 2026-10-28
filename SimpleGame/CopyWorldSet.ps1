param([Parameter(Mandatory=$true)][string]$Repository,
      [Parameter(Mandatory=$true)][string]$OutputDirectory,
      [switch]$ValidateOnly)
$ErrorActionPreference = 'Stop'
$repositoryRoot = [IO.Path]::GetFullPath($Repository)
$outputRoot = [IO.Path]::GetFullPath($OutputDirectory)
$manifestRelative = 'Resources/Game/WorldSet_v013/world_set_manifest_v013.json'
$manifestPath = Join-Path $repositoryRoot $manifestRelative
$manifest = Get-Content -LiteralPath $manifestPath -Raw -Encoding UTF8 | ConvertFrom-Json
if ($manifest.version -ne 'world_set_v013') { throw 'Unsupported world-set manifest version.' }
$assetPaths = @($manifestRelative) + @($manifest.resources.PSObject.Properties | ForEach-Object { $_.Value.glb })
foreach ($relative in ($assetPaths | Select-Object -Unique)) {
    if (-not $relative.StartsWith('Resources/') -or $relative.Contains('..') -or $relative.Contains(':') -or $relative.Contains('\')) {
        throw "Invalid resource path: $relative"
    }
    $source = [IO.Path]::GetFullPath((Join-Path $repositoryRoot $relative))
    $destination = [IO.Path]::GetFullPath((Join-Path $outputRoot $relative))
    if (-not $source.StartsWith($repositoryRoot.TrimEnd('\','/') + [IO.Path]::DirectorySeparatorChar, [StringComparison]::OrdinalIgnoreCase) -or
        -not $destination.StartsWith($outputRoot.TrimEnd('\','/') + [IO.Path]::DirectorySeparatorChar, [StringComparison]::OrdinalIgnoreCase)) {
        throw 'Asset copy escaped the configured root.'
    }
    if (-not (Test-Path -LiteralPath $source -PathType Leaf)) { throw "Missing asset: $source" }
    if ($ValidateOnly) { continue }
    $folder = [IO.Path]::GetDirectoryName($destination)
    New-Item -ItemType Directory -Force -Path $folder | Out-Null
    Copy-Item -LiteralPath $source -Destination $destination -Force
}
