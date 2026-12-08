# Builds the submission package from an existing Release build:
#   dist\Ermarin\  (the game folder players run)  and  dist\Ermarin.zip
#
# Usage (repository root, after building SimpleGame Release x64 on the release branch):
#   powershell -NoProfile -ExecutionPolicy Bypass -File tools\release\PackageRelease.ps1
#
# The folder is rebuilt from scratch with the same copy script the build uses
# (SimpleGame\CopyRuntimeAssets.ps1), so stale files from older builds (old world sets, saves,
# logs, caches) never reach the package. Only the executable is taken from the build output.
param(
    [string]$Configuration = 'Release',
    [string]$Platform = 'x64',
    [string]$Name = 'Ermarin',
    [switch]$NoZip,
    # Keep the large human test models used only by the --test-3d comparison mode (about 200 MB).
    [switch]$IncludeTest3D
)
$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..'))
$build = Join-Path $root "$Platform\$Configuration"
$exe = Join-Path $build 'SimpleGame.exe'
$dist = Join-Path $root 'dist'
$package = Join-Path $dist $Name
$zip = Join-Path $dist "$Name.zip"

function Warn([string]$message) { Write-Host "경고: $message" -ForegroundColor Yellow }

if (-not (Test-Path -LiteralPath $exe -PathType Leaf)) {
    throw "빌드 결과가 없습니다: $exe`nSimpleGame을 $Configuration|$Platform 로 먼저 빌드하세요."
}

# Submission checks: warnings only, so a test package can still be made from main.
$branch = (& git -C $root rev-parse --abbrev-ref HEAD 2>$null)
if ($branch -ne 'release') { Warn "현재 브랜치가 '$branch' 입니다. 제출용은 release 브랜치에서 만드세요." }
$options = Get-Content -LiteralPath (Join-Path $root 'SimpleGame\BuildOptions.h') -Raw
if ($options -notmatch 'DevTools\s*=\s*false') { Warn 'BuildOptions.h의 DevTools가 false가 아닙니다(디버그 순간이동 키가 켜진 빌드).' }
if ($Configuration -ne 'Release') { Warn "$Configuration 구성입니다. 제출용은 Release로 만드세요." }
if (& git -C $root status --porcelain --untracked-files=no) { Warn '커밋하지 않은 변경이 있습니다. 패키지가 커밋된 상태와 다를 수 있습니다.' }
$sources = Get-ChildItem -LiteralPath (Join-Path $root 'SimpleGame') -File -Include *.cpp, *.h -Recurse |
    Where-Object { $_.FullName -notmatch '\\(Dependencies|\.build|x64)\\' }
$newest = ($sources | Measure-Object -Property LastWriteTime -Maximum).Maximum
if ($newest -gt (Get-Item -LiteralPath $exe).LastWriteTime) { Warn '실행 파일보다 최근에 고친 소스가 있습니다. 다시 빌드했는지 확인하세요.' }

# Fresh folder inside dist\ only.
if (-not $package.StartsWith($dist + '\', [StringComparison]::OrdinalIgnoreCase)) { throw 'Package path escaped dist.' }
if (Test-Path -LiteralPath $package) { Remove-Item -LiteralPath $package -Recurse -Force }
New-Item -ItemType Directory -Force -Path $package | Out-Null

& (Join-Path $root 'SimpleGame\CopyRuntimeAssets.ps1') -Repository $root -OutputDirectory $package
Copy-Item -LiteralPath $exe -Destination $package
if (-not $IncludeTest3D) {
    Get-ChildItem -LiteralPath (Join-Path $package 'Resources\Characters') -Recurse -File -Filter '*_test_v*.glb' |
        Remove-Item -Force
}

# Player guide as README.txt (UTF-8 with BOM so Notepad shows Korean on any Windows 10).
$guide = Get-Content -LiteralPath (Join-Path $root 'docs\PLAYER_README.md') -Raw -Encoding UTF8
[IO.File]::WriteAllText((Join-Path $package 'README.txt'), $guide, (New-Object Text.UTF8Encoding($true)))

# Everything the code loads by a literal "Resources/..." path must be in the package.
$missing = @()
$literals = Select-String -Path (Join-Path $root 'SimpleGame\*.cpp'), (Join-Path $root 'SimpleGame\*.h') `
    -Pattern '"(Resources/[^"*]+\.(png|glb|json|ttf|otf|wav|ogg|mp4))"' -AllMatches
foreach ($match in $literals.Matches) {
    $relative = $match.Groups[1].Value
    if (-not (Test-Path -LiteralPath (Join-Path $package $relative))) { $missing += $relative }
}
$missing = $missing | Sort-Object -Unique
foreach ($item in $missing) { Warn "코드가 쓰는 파일이 패키지에 없습니다: $item" }

$files = Get-ChildItem -LiteralPath $package -Recurse -File
$megabytes = [math]::Round((($files | Measure-Object -Property Length -Sum).Sum) / 1MB, 1)
Write-Host "게임 폴더: $package ($($files.Count)개 파일, $megabytes MB)"

if (-not $NoZip) {
    if (Test-Path -LiteralPath $zip) { Remove-Item -LiteralPath $zip -Force }
    Compress-Archive -Path $package -DestinationPath $zip -CompressionLevel Optimal
    $zipMegabytes = [math]::Round((Get-Item -LiteralPath $zip).Length / 1MB, 1)
    Write-Host "압축 파일: $zip ($zipMegabytes MB)"
}
