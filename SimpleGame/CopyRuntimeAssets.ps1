param([Parameter(Mandatory=$true)][string]$Repository,
      [Parameter(Mandatory=$true)][string]$OutputDirectory,
      [switch]$ValidateOnly)
$ErrorActionPreference = 'Stop'
$repositoryRoot = [IO.Path]::GetFullPath($Repository)
$outputRoot = [IO.Path]::GetFullPath($OutputDirectory)
& (Join-Path $PSScriptRoot 'CopyWorldSet.ps1') -Repository $repositoryRoot -OutputDirectory $outputRoot -ValidateOnly:$ValidateOnly

$testAssets = @(
    'Resources/Characters/Human/GameParts_v007/Exports/hum_adult_game_worn_test_v007.glb',
    'Resources/Characters/Human/GameParts_v007/Exports/hum_adult_game_body_test_v007.glb',
    'Resources/Characters/Human/GameParts_v006/Exports/hum_adult_game_hands_test_v006.glb',
    'Resources/Characters/Human/Accessories/HighDetailHairShoes_v002/Exports/hum_adult_hd_accessories_test_v002.glb',
    'Resources/Characters/Human/ProductionHigh_v003/TestExports/hum_adult_production_preview_test_v003.glb'
)
$locomotion = 'Resources/Characters/Human/Animations/Locomotion_v001/hum_adult_walk_run_test_v001.glb'
if (Test-Path -LiteralPath (Join-Path $repositoryRoot $locomotion) -PathType Leaf) { $testAssets += $locomotion }
$pairs = @($testAssets | ForEach-Object { @{ Source = $_; Destination = $_ } })
$pairs += @(
    @{ Source = 'SimpleGame/Dependencies/glfw/LICENSE.md'; Destination = 'licenses/GLFW-LICENSE.md' },
    @{ Source = 'SimpleGame/Dependencies/glew/LICENSE.txt'; Destination = 'licenses/GLEW-LICENSE.txt' },
    @{ Source = 'monitoring/index.html'; Destination = 'monitoring/index.html' },
    @{ Source = 'monitoring/serve.py'; Destination = 'monitoring/serve.py' },
    @{ Source = 'SimpleGame/Shaders/SolidRect.vs'; Destination = 'Shaders/SolidRect.vs' },
    @{ Source = 'SimpleGame/Shaders/SolidRect.fs'; Destination = 'Shaders/SolidRect.fs' }
)
foreach ($assetFolder in @('Resources/Audio_v001', 'Resources/Effects/HitFx_v001')) {
    $assetRoot = Join-Path $repositoryRoot $assetFolder
    if (-not (Test-Path -LiteralPath $assetRoot -PathType Container)) { continue }
    $pairs += @(Get-ChildItem -LiteralPath $assetRoot -Recurse -File | ForEach-Object {
        $relative = $_.FullName.Substring($repositoryRoot.TrimEnd('\','/').Length + 1).Replace('\','/')
        @{ Source = $relative; Destination = $relative }
    })
}
$pairs += @{ Source = 'SimpleGame/Dependencies/miniaudio/LICENSE'; Destination = 'licenses/miniaudio-LICENSE.txt' }
$pairs += @{ Source = 'SimpleGame/Dependencies/miniaudio/stb_vorbis-LICENSE.txt'; Destination = 'licenses/stb_vorbis-LICENSE.txt' }
foreach ($pair in $pairs) {
    $source = [IO.Path]::GetFullPath((Join-Path $repositoryRoot $pair.Source))
    $destination = [IO.Path]::GetFullPath((Join-Path $outputRoot $pair.Destination))
    if (-not $source.StartsWith($repositoryRoot.TrimEnd('\','/') + [IO.Path]::DirectorySeparatorChar, [StringComparison]::OrdinalIgnoreCase) -or
        -not $destination.StartsWith($outputRoot.TrimEnd('\','/') + [IO.Path]::DirectorySeparatorChar, [StringComparison]::OrdinalIgnoreCase)) {
        throw 'Runtime asset copy escaped its configured root.'
    }
    if (-not (Test-Path -LiteralPath $source -PathType Leaf)) { throw "Missing runtime asset: $source" }
    if ($ValidateOnly) { continue }
    New-Item -ItemType Directory -Force -Path ([IO.Path]::GetDirectoryName($destination)) | Out-Null
    Copy-Item -LiteralPath $source -Destination $destination -Force
}
