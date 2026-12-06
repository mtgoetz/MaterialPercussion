<#
.SYNOPSIS
    Build and run tasks for Material Percussion (like gradlew).

.EXAMPLE
    .\mp.ps1 run            # build the standalone app and start it
    .\mp.ps1 install        # ask where to install (default Common Files\VST3), build, copy
    .\mp.ps1 install -Path D:\Plugins\VST3
    .\mp.ps1 vst -Config Debug
#>
param(
    [Parameter(Position = 0)]
    [ValidateSet("help", "configure", "standalone", "vst", "build", "run", "install", "clean")]
    [string] $Task = "help",

    [ValidateSet("Release", "Debug")]
    [string] $Config = "Release",

    # install only: the folder to copy the .vst3 into. Skips the prompt.
    [string] $Path
)

$ErrorActionPreference = "Stop"
$root = $PSScriptRoot
$buildDir = Join-Path $root "build"
$artefacts = Join-Path $buildDir "MaterialPercussion_artefacts\$Config"
$exe = Join-Path $artefacts "Standalone\Material Percussion.exe"
$vst3 = Join-Path $artefacts "VST3\Material Percussion.vst3"
$defaultVst3Folder = Join-Path ${env:CommonProgramFiles} "VST3"

function Show-Help {
    @"
Usage: .\mp.ps1 <task> [-Config Release|Debug] [-Path <folder>]   (default: Release)

  standalone  build the standalone app
  vst         build the VST3 plugin
  build       build both
  run         build the standalone app and start it
  install     build the VST3 and copy it to a folder you pick (default: $defaultVst3Folder).
              -Path <folder> skips the question. Asks for admin rights only if the
              folder needs them.
  configure   (re)generate the Visual Studio solution in build\
  clean       delete the compiled output for -Config (keeps the solution and the JUCE download)
"@
}

function Find-CMake {
    # Keep using the CMake that configured build\: a different version can't reuse its cache.
    $cache = Join-Path $buildDir "CMakeCache.txt"
    if (Test-Path $cache) {
        $line = Select-String -Path $cache -Pattern '^CMAKE_COMMAND:INTERNAL=(.+)$' | Select-Object -First 1
        if ($line) {
            $configured = $line.Matches[0].Groups[1].Value.Trim()
            if (Test-Path -LiteralPath $configured) { return $configured }
        }
    }

    $onPath = Get-Command cmake -ErrorAction SilentlyContinue
    if ($onPath) { return $onPath.Source }

    $vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path $vswhere) {
        foreach ($vs in & $vswhere -prerelease -products * -property installationPath) {
            $candidate = Join-Path $vs "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
            if (Test-Path $candidate) { return $candidate }
        }
    }
    throw "CMake not found. Install Visual Studio's 'Desktop development with C++' workload, or put cmake on PATH."
}

function Invoke-CMake {
    & $script:cmake @args
    if ($LASTEXITCODE -ne 0) { throw "cmake $($args -join ' ') failed (exit code $LASTEXITCODE)" }
}

function Initialize-Build ([switch] $Force) {
    if ($Force -or -not (Test-Path (Join-Path $buildDir "CMakeCache.txt"))) {
        Write-Host "==> Configuring (first time downloads JUCE)" -ForegroundColor Cyan
        Push-Location $root
        try { Invoke-CMake --preset vs2026 } finally { Pop-Location }
    }
}

function Stop-Standalone {
    # A running copy locks the .exe, so the linker can't replace it.
    $running = Get-Process "Material Percussion" -ErrorAction SilentlyContinue
    if ($running) {
        Write-Host "==> Closing the running standalone app" -ForegroundColor Yellow
        $running | Stop-Process -Force
        $running | Wait-Process -Timeout 10 -ErrorAction SilentlyContinue
    }
}

function Build-Target ([string[]] $Targets) {
    Initialize-Build
    $preset = "vs2026-" + $Config.ToLower()
    Write-Host "==> Building $($Targets -join ', ') ($Config)" -ForegroundColor Cyan
    Push-Location $root
    try { Invoke-CMake --build --preset $preset --target @Targets --parallel }
    finally { Pop-Location }
}

# Turns what the user typed or passed into an absolute folder path, or returns $null with a reason.
function Resolve-InstallFolder ([string] $text) {
    $folder = [Environment]::ExpandEnvironmentVariables($text.Trim().Trim('"').Trim("'"))
    if ($folder -eq "") { return $null }
    if (-not [IO.Path]::IsPathRooted($folder) -or $folder -notmatch '^[A-Za-z]:\\|^\\\\') {
        Write-Host "  '$text' isn't a full path (it should start with a drive, like C:\)." -ForegroundColor Yellow
        return $null
    }
    $folder = [IO.Path]::GetFullPath($folder).TrimEnd('\')
    # Accept the bundle itself too: ...\VST3\Material Percussion.vst3 means ...\VST3.
    if ((Split-Path $folder -Leaf) -eq "Material Percussion.vst3") { $folder = Split-Path $folder -Parent }
    if (Test-Path -LiteralPath $folder -PathType Leaf) {
        Write-Host "  '$folder' is a file, not a folder." -ForegroundColor Yellow
        return $null
    }
    $drive = [IO.Path]::GetPathRoot($folder)
    if (-not (Test-Path -LiteralPath $drive)) {
        Write-Host "  Drive $drive doesn't exist." -ForegroundColor Yellow
        return $null
    }
    return $folder
}

function Read-InstallFolder {
    if ($Path) {
        $folder = Resolve-InstallFolder $Path
        if (-not $folder) { throw "Invalid -Path '$Path'" }
        return $folder
    }
    Write-Host "Where should the VST3 be installed?"
    Write-Host "  Press Enter for the default, which Ableton and most hosts scan: $defaultVst3Folder"
    while ($true) {
        $answer = Read-Host "Install folder [$defaultVst3Folder]"
        if ($null -eq $answer -or $answer.Trim() -eq "") { return $defaultVst3Folder }
        $folder = Resolve-InstallFolder $answer
        if ($folder) { return $folder }
    }
}

# True if this process can create files in $folder (or in the nearest folder above it that
# exists, since the copy will create the rest).
function Test-CanWrite ([string] $folder) {
    $probe = $folder
    while (-not (Test-Path -LiteralPath $probe)) { $probe = Split-Path $probe -Parent }
    $file = Join-Path $probe ("mp-write-test-" + [guid]::NewGuid() + ".tmp")
    try {
        [IO.File]::WriteAllText($file, "")
        Remove-Item -LiteralPath $file -Force
        return $true
    } catch {
        return $false
    }
}

function Install-Vst3 ([string] $folder) {
    if (-not (Test-Path $vst3)) { throw "No VST3 at $vst3" }
    $dest = Join-Path $folder "Material Percussion.vst3"
    Write-Host "==> Copying the VST3 to $folder" -ForegroundColor Cyan

    # Replace the whole bundle so no stale files are left behind. If a DAW has the plugin
    # loaded the old .vst3 is locked and this fails; close the DAW (or remove the plugin) first.
    $q = { param($s) "'" + $s.Replace("'", "''") + "'" }   # quote for a PowerShell command line
    $copy = "`$ErrorActionPreference = 'Stop'; " +
            "if (Test-Path -LiteralPath $(& $q $dest)) { Remove-Item -LiteralPath $(& $q $dest) -Recurse -Force }; " +
            "New-Item -ItemType Directory -Force -Path $(& $q $folder) | Out-Null; " +
            "Copy-Item -LiteralPath $(& $q $vst3) -Destination $(& $q $folder) -Recurse -Force"

    if (Test-CanWrite $folder) {
        try { & ([scriptblock]::Create($copy)) }
        catch { throw "Copy failed: $($_.Exception.Message) Is a DAW holding the plugin open?" }
    } else {
        Write-Host "    $folder needs admin rights; Windows will ask for permission." -ForegroundColor Yellow
        $p = Start-Process powershell -Verb RunAs -Wait -PassThru -WindowStyle Hidden `
            -ArgumentList "-NoProfile", "-ExecutionPolicy", "Bypass", "-Command", $copy
        if ($p.ExitCode -ne 0) { throw "Copy failed (exit code $($p.ExitCode)). Is a DAW holding the plugin open?" }
    }

    Write-Host "Installed to $dest" -ForegroundColor Green
    if ($folder -ne $defaultVst3Folder) {
        Write-Host "Hosts don't scan this folder by default. In Ableton: Preferences > Plug-Ins, turn on"
        Write-Host "'Use VST3 Plug-in Custom Folder' and set it to $folder, then Rescan."
    } else {
        Write-Host "In Ableton: Preferences > Plug-Ins, turn on 'Use VST3 Plug-in System Folders', then Rescan."
    }
}

$cmake = $null
if ($Task -ne "help") { $script:cmake = Find-CMake }

switch ($Task) {
    "help"       { Show-Help }
    "configure"  { Initialize-Build -Force }
    "standalone" { Stop-Standalone; Build-Target MaterialPercussion_Standalone }
    "vst"        { Build-Target MaterialPercussion_VST3 }
    "build"      { Stop-Standalone; Build-Target MaterialPercussion_Standalone, MaterialPercussion_VST3 }
    "run"        {
        Stop-Standalone
        Build-Target MaterialPercussion_Standalone
        Write-Host "==> Starting $exe" -ForegroundColor Cyan
        Start-Process -FilePath $exe
    }
    "install"    {
        $folder = Read-InstallFolder   # ask first, so the build isn't waiting on an answer
        Build-Target MaterialPercussion_VST3
        Install-Vst3 $folder
    }
    "clean"      { Stop-Standalone; Build-Target clean }
}
