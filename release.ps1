# Builds, tests and packages the version in version.h.
#   .\release.ps1 -Check   a trial, into native-build\candidate; works with uncommitted changes
#   .\release.ps1          the release, into dist\<version>, with a git tag; pushes nothing
#   .\release.ps1 -Publish the release, and puts it on GitHub: pushes main and the tag, uploads the files.
#                          If this version is released here already, it only publishes that.
# -SkipLinux leaves the PengVIn package out.
param([switch]$Check, [switch]$Publish, [switch]$SkipLinux)
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
Set-Location $root

if ($Publish -and ($Check -or $SkipLinux)) { throw '-Publish releases both systems; it does not go with -Check or -SkipLinux' }

if (-not $env:VISE) { $env:VISE = "$env:TEMP\opencode\photo-vise" }
if (-not $env:GAME) { $env:GAME = 'D:\scarlett\game_scarlett_master.exe' }
if ([IO.File]::ReadAllText("$root\version.h") -notmatch '#define PME_VERSION "(\d+\.\d+\.\d+)"') { throw 'No version in version.h' }
$version = $Matches[1]
$final = "$root\dist\$version"

# What CHANGELOG.md says about this version, without its heading.
function Get-ReleaseNotes {
    $changes = [IO.File]::ReadAllText("$root\CHANGELOG.md").Replace("`r`n", "`n")
    if ($changes -notmatch "(?ms)^## $([regex]::Escape($version)) - \d{4}-\d\d-\d\d\n+(- \S.*?)(?=^## |\z)") { throw "Describe $version in CHANGELOG.md first" }
    $Matches[1].Trim()
}
# Everything that can go wrong on GitHub's side is found before anything is built.
function Assert-CanPublish {
    if (-not (Get-Command gh -ErrorAction SilentlyContinue)) { throw 'Publishing needs the GitHub CLI, gh' }
    gh auth status | Out-Null
    if ($LASTEXITCODE -ne 0) { throw 'Log in first: gh auth login' }
    git fetch --quiet origin main
    if ($LASTEXITCODE -ne 0) { throw 'GitHub could not be reached' }
    git merge-base --is-ancestor origin/main HEAD
    if ($LASTEXITCODE -ne 0) { throw 'main on GitHub has commits that are not here. Pull them first' }
    $there = gh release list --limit 1000 --json tagName --jq '.[].tagName'
    if ($LASTEXITCODE -ne 0) { throw 'The releases on GitHub could not be read' }
    if ($there -contains "v$version") { throw "v$version is on GitHub already. Run set-version.ps1 first" }
}
function Publish-Release {
    $files = "PhotoModeExtended-Native-$version.zip", "PhotoModeExtended-PengVIn-$version.tar.gz"
    $sums = [IO.File]::ReadAllText("$final\SHA256SUMS.txt")
    foreach ($name in $files) {
        if (-not (Test-Path "$final\$name")) { throw "$name is missing in dist\$version" }
        if (-not $sums.Contains("$((Get-FileHash "$final\$name").Hash.ToLower())  $name")) { throw "$name is not the file that was released: its checksum differs" }
    }
    git merge-base --is-ancestor "v$version" HEAD
    if ($LASTEXITCODE -ne 0) { throw "The tag v$version is not part of main" }
    $notes = "$root\native-build\release-notes.md"
    New-Item -ItemType Directory "$root\native-build" -Force | Out-Null
    [IO.File]::WriteAllText($notes, (Get-ReleaseNotes) + "`n")
    git push --atomic origin main "refs/tags/v$version"
    if ($LASTEXITCODE -ne 0) { throw 'The push failed. Run release.ps1 -Publish again' }
    $paths = @($files + 'SHA256SUMS.txt' | ForEach-Object { "$final\$_" })
    gh release create "v$version" $paths --verify-tag --title "Photo Mode Extended $version" --notes-file $notes
    if ($LASTEXITCODE -ne 0) { throw 'The upload failed. If GitHub shows a draft of it, delete that, then run release.ps1 -Publish again' }
    "`nPublished $version."
}

if ($Publish) {
    if ((git rev-parse --abbrev-ref HEAD) -ne 'main') { throw 'Releases are made from main' }
    Assert-CanPublish
    if ((git tag --list "v$version") -and (Test-Path $final)) { Publish-Release; return }
}
if (-not (Test-Path "$env:VISE\sdk\include\vise.h")) { throw 'Set VISE to a VISE source checkout' }
if (-not (Test-Path $env:GAME)) { throw 'Set GAME to game_scarlett_master.exe, build 1.0.2.1' }

if (-not $Check) {
    if (git status --porcelain) { throw 'Commit your changes first' }
    if ((git rev-parse --abbrev-ref HEAD) -ne 'main') { throw 'Releases are made from main' }
    if (git tag --list "v$version") { throw "v$version is already tagged. Run set-version.ps1 first" }
    if (Test-Path $final) { throw "dist\$version already exists. Run set-version.ps1 first" }
    Get-ReleaseNotes | Out-Null
}

# Everything is made here first, so a failed build leaves nothing in dist.
$stage = "$root\native-build\candidate"
if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
New-Item -ItemType Directory $stage | Out-Null

function ConvertTo-WslPath($path) { '/mnt/' + $path.Substring(0, 1).ToLower() + $path.Substring(2).Replace('\', '/') }

$linux = $null
$linuxGame = "$root\native-build\linux-game.exe"
$linuxLog = "$root\native-build\linux-build.log"
try {
    if (-not $SkipLinux) {
        Copy-Item $env:GAME $linuxGame -Force      # WSL may not see the game's own drive
        $arguments = @('--cd', "`"$root`"", '--', 'env',
            "`"GAME=$(ConvertTo-WslPath $linuxGame)`"", "`"VISE=$(ConvertTo-WslPath $env:VISE)`"",
            "`"PACKAGE=$(ConvertTo-WslPath "$stage\PhotoModeExtended-PengVIn-$version.tar.gz")`"",
            'bash', 'linux/build.sh')
        $linux = Start-Process wsl.exe $arguments -PassThru -NoNewWindow -RedirectStandardOutput $linuxLog -RedirectStandardError "$linuxLog.err"
        $null = $linux.Handle                     # keeps ExitCode readable
        # The tests measure real time, so the two systems take turns.
        $linux.WaitForExit()
    }
    & cmd.exe /c "`"$root\build-native.cmd`""
    $windowsCode = $LASTEXITCODE
    if ($linux) {
        $linux.WaitForExit()
        Get-Content $linuxLog, "$linuxLog.err"
        if ($linux.ExitCode -ne 0) { throw 'The Linux build or its tests failed' }
    }
    if ($windowsCode -ne 0) { throw 'The Windows build or its tests failed' }
} finally {
    if ($linux -and -not $linux.HasExited) { $linux.WaitForExit() }
    if (Test-Path $linuxGame) { Remove-Item $linuxGame -Force }
}

Compress-Archive -Path "$root\native-package\*" -DestinationPath "$stage\PhotoModeExtended-Native-$version.zip"
$sums = Get-ChildItem $stage -File | Sort-Object Name | ForEach-Object { "$((Get-FileHash $_.FullName).Hash.ToLower())  $($_.Name)" }
[IO.File]::WriteAllText("$stage\SHA256SUMS.txt", ($sums -join "`n") + "`n")

if ($Check) { "`nTrial $version is in native-build\candidate"; $sums; return }

New-Item -ItemType Directory "$root\dist" -Force | Out-Null
Move-Item $stage $final
git tag -a "v$version" -m "Photo Mode Extended $version"
if ($LASTEXITCODE -ne 0) { throw "dist\$version is ready, but the git tag failed" }
"`nReleased $version in dist\$version, tagged v$version."
$sums
if ($Publish) { Publish-Release } else { 'Nothing was pushed. To put it on GitHub: .\release.ps1 -Publish' }
