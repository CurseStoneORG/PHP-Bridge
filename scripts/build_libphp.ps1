# build_libphp.ps1 — builds PHP 8.3 on Windows with MSVC.
#
# Windows embedding model: the build produces php8.dll plus the
# php8embed.lib import library; PHPBridge.dll links the import lib and the
# published artifact carries both DLLs (unlike Linux/Android, where
# libphp.a is baked into the plugin .so).
#
# Usage: scripts\build_libphp.ps1 -InstallDir <dir>
# Environment: PHP_VERSION (default 8.3.15), LIBPHP_WORK_DIR (default %TEMP%)
#
# An install dir that already contains lib\php8embed.lib is reused, so a
# CI cache restore skips the whole build. Only core, standard, date, pcre,
# SPL, JSON, hash and PHAR are enabled.
param(
    [Parameter(Mandatory = $true)][string]$InstallDir
)

$ErrorActionPreference = 'Stop'

$PhpVersion = if ($env:PHP_VERSION) { $env:PHP_VERSION } else { '8.3.15' }
$WorkDir = if ($env:LIBPHP_WORK_DIR) { $env:LIBPHP_WORK_DIR } else { Join-Path $env:TEMP "libphp-build-windows-x86_64" }
New-Item -ItemType Directory -Force -Path $WorkDir | Out-Null

if (Test-Path (Join-Path $InstallDir 'lib\php8embed.lib')) {
    Write-Host "[libphp] reuse existing build: $InstallDir"
    exit 0
}

$Tarball = Join-Path $WorkDir "php-$PhpVersion.tar.gz"
$SrcDir = Join-Path $WorkDir "php-$PhpVersion-src"

if (-not (Test-Path $SrcDir)) {
    if (-not (Test-Path $Tarball)) {
        Write-Host "[libphp] downloading PHP $PhpVersion"
        Invoke-WebRequest -Uri "https://www.php.net/distributions/php-$PhpVersion.tar.gz" -OutFile $Tarball
    }
    New-Item -ItemType Directory -Force -Path $SrcDir | Out-Null
    tar -xzf $Tarball -C $SrcDir --strip-components=1
}

# configure.bat requires the toolchain environment from vcvarsall.
$VsWhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$VsPath = & $VsWhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
& (Join-Path $VsPath 'VC\Aux\Build\vcvarsall.bat') x64 | Out-Null
# vcvarsall.bat runs in a child shell here; the CI job must wrap this
# script in cmd /c "vcvarsall x64 && powershell ..." — the workflow does.

Set-Location $SrcDir

$ConfigureArgs = @(
    '--disable-all', '--enable-cli', '--enable-embed', '--enable-hash', '--enable-phar',
    '--disable-cgi', '--disable-phpdbg', '--without-pear'
)
Write-Host "[libphp] configuring PHP $PhpVersion"
cmd /c "configure.bat $($ConfigureArgs -join ' ')"

$Jobs = if ($env:NUMBER_OF_PROCESSORS) { [Math]::Min($env:NUMBER_OF_PROCESSORS, 8) } else { 4 }
nmake /NOLOGO ("configuration=Release") -j $Jobs 2>$null
if ($LASTEXITCODE -ne 0) {
    nmake /NOLOGO
    if ($LASTEXITCODE -ne 0) { throw "nmake failed with $LASTEXITCODE" }
}

if (Test-Path $InstallDir) { Remove-Item -Recurse -Force $InstallDir }
New-Item -ItemType Directory -Force -Path (Join-Path $InstallDir 'lib') |
    Out-Null
New-Item -ItemType Directory -Force -Path (Join-Path $InstallDir 'bin') |
    Out-Null
New-Item -ItemType Directory -Force -Path (Join-Path $InstallDir 'include\php') |
    Out-Null

# The embed import library and the runtime DLL, plus the CLI for packing
# .phar samples. The header tree is copied from the source: the MSVC build
# does not have a unix-style `make install` for headers.
Copy-Item "$SrcDir\x64\Release\php8embed.lib" (Join-Path $InstallDir 'lib\php8embed.lib')
Copy-Item "$SrcDir\x64\Release\php8.dll" (Join-Path $InstallDir 'lib\php8.dll')
Copy-Item "$SrcDir\x64\Release\php.exe" (Join-Path $InstallDir 'bin\php.exe')
Copy-Item (Join-Path $SrcDir 'main\config.w32.h') (Join-Path $InstallDir 'include\php\main\config.w32.h')
foreach ($dir in 'main', 'Zend', 'TSRM', 'ext') {
    Copy-Item -Recurse (Join-Path $SrcDir $dir) (Join-Path $InstallDir "include\php\$dir")
}

Write-Host "[libphp] installed PHP $PhpVersion (windows-x86_64) into $InstallDir"
