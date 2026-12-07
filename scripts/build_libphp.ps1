# build_libphp.ps1 — builds PHP 8.3 on Windows with MSVC.
#
# Windows embedding model: the build produces php8.dll plus php8embed.lib,
# a static archive of the embed SAPI into which the PHP Makefile merges
# the php8.dll import entries, so PHPBridge.dll only links that archive.
# The published artifact carries both DLLs (unlike Linux/Android, where
# libphp.a is baked into the plugin .so).
#
# The script must run with the vcvarsall x64 environment (cl, nmake,
# INCLUDE/LIB): the CI job calls vcvarsall from its cmd step and a local
# developer starts from the x64 Native Tools prompt. Everything else the
# build needs — the PHP SDK binary tools (phpsdk_version) and the bison,
# sed and re2c their bundled msys2 tree provides — is fetched into the
# work dir by this script.
#
# Usage: scripts\build_libphp.ps1 -InstallDir <dir>
# Environment: PHP_VERSION (default 8.3.15), LIBPHP_WORK_DIR (default %TEMP%)
#
# An install dir that already contains lib\php8embed.lib is reused, so a
# CI cache restore skips the whole build. Only core, standard, date, pcre,
# SPL, JSON, hash and PHAR are enabled, and ZTS is turned off: Windows
# PHP defaults to ZTS, while the bridge embeds the same NTS PHP the Unix
# builds produce.
param(
    [Parameter(Mandatory = $true)][string]$InstallDir
)

$ErrorActionPreference = 'Stop'

# The workflow passes a repo-relative install dir; pin it to an absolute
# path before the script cd's into the PHP source tree, or every install
# step would re-anchor under that tree.
$InstallDir = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($InstallDir)

$PhpVersion = if ($env:PHP_VERSION) { $env:PHP_VERSION } else { '8.3.15' }
$WorkDir = if ($env:LIBPHP_WORK_DIR) { $env:LIBPHP_WORK_DIR } else { Join-Path $env:TEMP "libphp-build-windows-x86_64" }
New-Item -ItemType Directory -Force -Path $WorkDir | Out-Null

if (Test-Path (Join-Path $InstallDir 'lib\php8embed.lib')) {
    Write-Host "[libphp] reuse existing build: $InstallDir"
    exit 0
}

# configure.js aborts unless phpsdk_version (major >= 2) is on PATH; the
# same tools ship the msys2 tree whose bison, sed and re2c configure
# requires even when the parser sources are pre-generated.
$SdkToolsDir = Join-Path $WorkDir 'php-sdk-binary-tools'
if (-not (Test-Path (Join-Path $SdkToolsDir 'bin\phpsdk_version.bat'))) {
    Write-Host '[libphp] cloning the PHP SDK binary tools'
    git clone --depth 1 https://github.com/php/php-sdk-binary-tools.git $SdkToolsDir
    if ($LASTEXITCODE -ne 0) { throw "git clone failed with $LASTEXITCODE" }
}
$env:PATH = "$env:PATH;" + (Join-Path $SdkToolsDir 'bin') + ';' +
    (Join-Path $SdkToolsDir 'msys2\usr\bin')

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

Set-Location $SrcDir

# A release tarball ships no root configure.js/configure.bat; buildconf
# generates the pair from the w32 build files.
cmd /c buildconf.bat
if ($LASTEXITCODE -ne 0) { throw "buildconf failed with $LASTEXITCODE" }

$ConfigureArgs = @(
    '--disable-all', '--disable-zts', '--enable-cli', '--enable-embed', '--enable-phar'
)
Write-Host "[libphp] configuring PHP $PhpVersion"
cmd /c "configure.bat $($ConfigureArgs -join ' ')"
if ($LASTEXITCODE -ne 0) { throw "configure failed with $LASTEXITCODE" }

# nmake has no parallel option; the minimal module set keeps the serial
# build inside the CI time budget.
nmake /NOLOGO
if ($LASTEXITCODE -ne 0) { throw "nmake failed with $LASTEXITCODE" }

if (Test-Path $InstallDir) { Remove-Item -Recurse -Force $InstallDir }
New-Item -ItemType Directory -Force -Path (Join-Path $InstallDir 'lib') |
    Out-Null
New-Item -ItemType Directory -Force -Path (Join-Path $InstallDir 'bin') |
    Out-Null
New-Item -ItemType Directory -Force -Path (Join-Path $InstallDir 'include\php\main') |
    Out-Null

# The embed archive and the runtime DLL, plus the CLI (which loads the
# DLL, so the copy goes beside php.exe) for packing .phar samples. The
# header tree is copied from the source: the MSVC build does not have a
# unix-style `make install` for headers.
Copy-Item "$SrcDir\x64\Release\php8embed.lib" (Join-Path $InstallDir 'lib\php8embed.lib')
Copy-Item "$SrcDir\x64\Release\php8.dll" (Join-Path $InstallDir 'lib\php8.dll')
Copy-Item "$SrcDir\x64\Release\php8.dll" (Join-Path $InstallDir 'bin\php8.dll')
Copy-Item "$SrcDir\x64\Release\php.exe" (Join-Path $InstallDir 'bin\php.exe')
Copy-Item (Join-Path $SrcDir 'main\config.w32.h') (Join-Path $InstallDir 'include\php\main\config.w32.h')
foreach ($dir in 'main', 'Zend', 'TSRM', 'ext', 'sapi', 'win32') {
    Copy-Item -Recurse (Join-Path $SrcDir $dir) (Join-Path $InstallDir "include\php\$dir")
}

Write-Host "[libphp] installed PHP $PhpVersion (windows-x86_64) into $InstallDir"
