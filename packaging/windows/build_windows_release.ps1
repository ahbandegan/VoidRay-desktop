param(
    [string]$Version = "1.1.0",
    [string]$QtDir = "",
    [switch]$SkipTests,
    [switch]$SkipInstaller
)

$ErrorActionPreference = "Stop"

$ScriptDir  = Split-Path -Parent $MyInvocation.MyCommand.Path
$DesktopDir = (Resolve-Path (Join-Path $ScriptDir "..\..")).Path
$BuildDir   = Join-Path $DesktopDir "build-win-release"
$DistDir    = Join-Path $DesktopDir "dist"
$StageName  = "voidray-$Version-windows-x64"
$StageDir   = Join-Path $DistDir $StageName

if (-not $QtDir) {
    if ($env:QT_ROOT_DIR) {
        $QtDir = $env:QT_ROOT_DIR
    } elseif ($env:Qt6_DIR) {
        $QtDir = $env:Qt6_DIR
    } elseif ($env:Qt6_Dir) {
        $QtDir = $env:Qt6_Dir
    } else {
        $foundDeploy = Get-Command windeployqt.exe -ErrorAction SilentlyContinue
        if ($foundDeploy) {
            $QtDir = Split-Path -Parent (Split-Path -Parent $foundDeploy.Source)
        }
    }
}

if (-not $QtDir) {
    throw "Qt root directory is not set. Pass -QtDir or set QT_ROOT_DIR / Qt6_DIR environment variable."
}

$QtBin = Join-Path $QtDir "bin"
if (-not (Test-Path (Join-Path $QtBin "windeployqt.exe"))) {
    throw "windeployqt.exe not found in $QtBin"
}

$env:PATH = "$QtBin;$env:PATH"

if (-not (Get-Command ninja -ErrorAction SilentlyContinue)) {
    if ($env:VSINSTALLDIR) {
        $VsNinjaDir = Join-Path $env:VSINSTALLDIR "Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja"
        if (Test-Path (Join-Path $VsNinjaDir "ninja.exe")) {
            $env:PATH = "$VsNinjaDir;$env:PATH"
        }
    }
}

Write-Host "==> [1/5] Configuring & building VoidRay Desktop $Version (Windows x64 Release)..."
cmake -S $DesktopDir -B $BuildDir -G Ninja `
    -DCMAKE_BUILD_TYPE=Release `
    -DCMAKE_PREFIX_PATH="$QtDir" `
    -DCMAKE_INSTALL_PREFIX="$StageDir" `
    -DVOIDRAY_BUNDLE_QT=OFF
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed." }

cmake --build $BuildDir
if ($LASTEXITCODE -ne 0) { throw "CMake build failed." }

if (-not $SkipTests) {
    Write-Host "==> [2/5] Running unit tests..."
    ctest --test-dir $BuildDir --output-on-failure
    if ($LASTEXITCODE -ne 0) { throw "Unit tests failed." }
}

Write-Host "==> [3/5] Staging portable Windows bundle & deploying Qt runtime..."
if (Test-Path $StageDir) { Remove-Item -Recurse -Force $StageDir }
New-Item -ItemType Directory -Force -Path $DistDir | Out-Null

cmake --install $BuildDir
if ($LASTEXITCODE -ne 0) { throw "CMake install failed." }

$ExePath = Join-Path $StageDir "voidray.exe"
if (-not (Test-Path $ExePath)) {
    throw "Expected installed executable at $ExePath"
}

& (Join-Path $QtBin "windeployqt.exe") `
    --release `
    --qmldir (Join-Path $DesktopDir "qml") `
    --no-translations `
    --no-compiler-runtime `
    $ExePath
if ($LASTEXITCODE -ne 0) { throw "windeployqt failed." }

# Ensure essential Qt plugins (SQLite, TLS Schannel, SVG) are present
$QtPlugins = Join-Path $QtDir "plugins"
foreach ($pluginSpec in @(
    @{ Sub = "sqldrivers"; File = "qsqlite.dll" },
    @{ Sub = "tls";        File = "qschannelbackend.dll" },
    @{ Sub = "tls";        File = "qcertonlybackend.dll" },
    @{ Sub = "imageformats"; File = "qsvg.dll" },
    @{ Sub = "iconengines";  File = "qsvgicon.dll" }
)) {
    $src = Join-Path (Join-Path $QtPlugins $pluginSpec.Sub) $pluginSpec.File
    $dstDir = Join-Path $StageDir $pluginSpec.Sub
    $dst = Join-Path $dstDir $pluginSpec.File
    if ((Test-Path $src) -and -not (Test-Path $dst)) {
        New-Item -ItemType Directory -Force -Path $dstDir | Out-Null
        Copy-Item $src $dst -Force
    }
}

# Remove OpenSSL TLS plugin if OpenSSL runtime DLLs are not bundled so Qt always uses Windows Schannel cleanly
$OpenSslPlugin = Join-Path (Join-Path $StageDir "tls") "qopensslbackend.dll"
if (Test-Path $OpenSslPlugin) {
    Remove-Item $OpenSslPlugin -Force
}

# Verify critical runtime files exist in stage directory
foreach ($requiredRel in @(
    "Qt6Svg.dll",
    "sqldrivers\qsqlite.dll",
    "tls\qschannelbackend.dll",
    "imageformats\qsvg.dll"
)) {
    $reqPath = Join-Path $StageDir $requiredRel
    if (-not (Test-Path $reqPath)) {
        throw "Critical Windows runtime file missing from stage directory: $requiredRel"
    }
}

# Bundle MSVC C++ runtime DLLs so portable ZIP works on clean Windows installs
if ($env:VCToolsRedistDir) {
    $CrtDirs = Get-ChildItem -Path (Join-Path $env:VCToolsRedistDir "x64") -Directory -Filter "Microsoft.VC*.CRT" -ErrorAction SilentlyContinue
    foreach ($crtDir in $CrtDirs) {
        Copy-Item (Join-Path $crtDir.FullName "*.dll") $StageDir -Force
        Write-Host "    Bundled MSVC CRT from $($crtDir.FullName)"
    }
}

Write-Host "==> [4/5] Creating portable ZIP archive..."
$ZipPath = Join-Path $DistDir "$StageName.zip"
if (Test-Path $ZipPath) { Remove-Item -Force $ZipPath }
if (Get-Command 7z -ErrorAction SilentlyContinue) {
    Push-Location $DistDir
    try {
        & 7z a -tzip -mx=9 $ZipPath $StageName | Out-Null
        if ($LASTEXITCODE -ne 0) { throw "7z packaging failed." }
    } finally {
        Pop-Location
    }
} else {
    Compress-Archive -Path $StageDir -DestinationPath $ZipPath -CompressionLevel Optimal
}

if (-not $SkipInstaller) {
    Write-Host "==> [5/5] Building Windows Inno Setup installer..."
    $Iscc = Get-Command iscc -ErrorAction SilentlyContinue
    if (-not $Iscc) {
        $DefaultIscc = "C:\Program Files (x86)\Inno Setup 6\ISCC.exe"
        if (Test-Path $DefaultIscc) {
            $Iscc = $DefaultIscc
        }
    } else {
        $Iscc = $Iscc.Source
    }

    if ($Iscc) {
        $IssPath = Join-Path $ScriptDir "voidray.iss"
        & $Iscc "/DAppVersion=$Version" "/DStageDir=$StageDir" "/DOutputDir=$DistDir" $IssPath
        if ($LASTEXITCODE -ne 0) { throw "Inno Setup compilation failed." }
    } else {
        Write-Warning "Inno Setup (ISCC.exe) not found; skipping installer build."
    }
}

Write-Host "==> Windows release artifacts in ${DistDir}:"
Get-ChildItem $DistDir | Format-Table Name, Length -AutoSize
