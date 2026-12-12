# Run in PowerShell 7 after cmake --install to a fresh directory.
param(
    [Parameter(Mandatory)][string]$InstallDir,
    [Parameter(Mandatory)][string]$QtDir,
    [Parameter(Mandatory)][string]$VisualStudioDir,
    [Parameter(Mandatory)][string]$OutputDir,
    [string]$Tag,
    [ValidatePattern('^[0-9a-f]{40}$')][string]$SourceCommit
)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$install = (Resolve-Path -LiteralPath $InstallDir).Path
$info = (Get-Item -LiteralPath "$install/Kadruno.exe").VersionInfo
$version = $info.ProductVersion
if ($info.ProductName -ne 'Kadruno' -or $version -notmatch '^\d+\.\d+\.\d+$' -or
    ($Tag -and $Tag -cne "v$version")) { throw "Unexpected product or tag for version $version" }

$out = (New-Item -ItemType Directory -Force -Path $OutputDir).FullName
$stage = (New-Item -ItemType Directory -Path "$out/runtime").FullName
Copy-Item -LiteralPath "$install/Kadruno.exe","$install/qt.conf" -Destination $stage
foreach ($dir in 'bin','plugins','qml','translations') {
    foreach ($file in Get-ChildItem -LiteralPath "$install/$dir" -Recurse -File) {
        $path = [IO.Path]::GetRelativePath($install,$file.FullName).Replace('\','/')
        if ($path -match '^(qml/QtTest/|plugins/qmltooling/|plugins/sqldrivers/(?!qsqlite\.dll)|bin/Qt6(Quick)?Test\.dll)') { continue }
        if ($path -notmatch '^(bin/[^/]+\.dll|plugins/.+\.dll|qml/.+/([^/]+\.dll|qmldir)|translations/[^/]+\.qm)$') { continue }
        [IO.Directory]::CreateDirectory((Split-Path "$stage/$path")) | Out-Null
        Copy-Item -LiteralPath $file.FullName -Destination "$stage/$path"
    }
}

$crt = Get-ChildItem "$VisualStudioDir/VC/Redist/MSVC/*/x64/Microsoft.VC143.CRT" -Directory |
    Sort-Object FullName -Descending | Select-Object -First 1
if (!$crt) { throw 'MSVC 2022 x64 redistributable DLLs missing' }
Copy-Item "$($crt.FullName)/*.dll" -Destination "$stage/bin" -Force
Copy-Item -LiteralPath "$root/LICENSE" -Destination $stage
Copy-Item -LiteralPath "$root/packaging/licenses" -Destination $stage -Recurse
$notice = "$stage/licenses/NOTICE.txt"
$sourceRef = if ($SourceCommit) { $SourceCommit } else { "v$version" }
(Get-Content -Raw -LiteralPath $notice).Replace('@VERSION@',$version).Replace('@SOURCE_REF@',$sourceRef) |
    Set-Content -LiteralPath $notice -NoNewline
foreach ($module in 'qtbase','qtdeclarative','qtimageformats','qtsvg','qttranslations') {
    Copy-Item -LiteralPath "$QtDir/sbom/$module-6.8.3.spdx" -Destination "$stage/licenses"
}
# Rebuild the private assembly manifest for the DLLs actually shipped.
cmake "-DRUNTIME_ROOT=$stage" -P "$root/packaging/runtime.cmake"
if ($LASTEXITCODE) { throw 'Cannot generate the runtime manifest' }
foreach ($item in 'Kadruno.exe','bin/Qt6Core.dll','qt.conf','bin/bin.manifest','bin/msvcp140.dll','bin/vcruntime140_1.dll',
                  'qml/QtQuick/Controls/Basic/qmldir','plugins/platforms/qwindows.dll',
                  'plugins/sqldrivers/qsqlite.dll','plugins/imageformats/qwebp.dll') {
    if (!(Test-Path -LiteralPath "$stage/$item" -PathType Leaf)) { throw "Missing $item" }
}
# Test the installed application without the build machine's Qt SDK.
$start = [Diagnostics.ProcessStartInfo]::new("$stage/Kadruno.exe", '--check-install')
$start.UseShellExecute = $false
$start.WorkingDirectory = $out
$start.Environment['PATH'] = "$env:WINDIR\System32;$env:WINDIR"
foreach ($key in 'QT_PLUGIN_PATH','QML_IMPORT_PATH','QML2_IMPORT_PATH','QT_QPA_PLATFORM_PLUGIN_PATH') {
    [void]$start.Environment.Remove($key)
}
$process = [Diagnostics.Process]::Start($start)
try {
    if (!$process.WaitForExit(30000)) {
        $process.Kill()
        throw 'Kadruno startup check timed out'
    }
    if ($process.ExitCode) { throw "Kadruno startup check failed ($($process.ExitCode))" }
} finally {
    $process.Dispose()
}
$zip = "$out/Kadruno-$version-win-x64.zip"
[IO.Compression.ZipFile]::CreateFromDirectory($stage,$zip)
$hash = (Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash.ToLowerInvariant()
Write-Output "$hash  $(Split-Path $zip -Leaf)"
