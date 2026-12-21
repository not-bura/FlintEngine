param(
    [Parameter(Mandatory)][string] $Scene,
    [Parameter(Mandatory)][string] $CMake,
    [ValidateSet('Scene', '2D', 'Android')][string] $PlayerProfile = 'Scene',
    [ValidateSet('Vulkan','DirectX','OpenGL','GLES')][string] $GraphicsAPI = 'Vulkan',
    [ValidateSet('Interpreter', 'JIT', 'AOT', 'Off')][string] $Mode = 'Interpreter'
)

$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)
$name = [IO.Path]::GetFileNameWithoutExtension($Scene)
$destination = Join-Path $PWD "out/dist/$name/$PlayerProfile/$Mode"
if ($PlayerProfile -eq 'Android') { $GraphicsAPI = 'GLES' }
elseif ($GraphicsAPI -eq 'GLES') { throw 'GLES requires Android.' }
elseif ($GraphicsAPI -ne 'Vulkan') { $destination = Join-Path $destination $GraphicsAPI }
[IO.Directory]::CreateDirectory($destination) | Out-Null
$log = Join-Path $destination 'build.log'
$build = "out/build/editor-player-$PlayerProfile"
if ($GraphicsAPI -in 'OpenGL','DirectX') { $build += "-$GraphicsAPI" }
[IO.Directory]::CreateDirectory("$PWD/out/build") | Out-Null
$lock = [IO.File]::Open("$PWD/$build.lock", 'OpenOrCreate', 'ReadWrite', 'None')
try {
    $scriptSource = Join-Path (Split-Path -Parent $Scene) 'Game.fscript'
    if ($Mode -eq 'AOT' -and !(Test-Path -LiteralPath $scriptSource -PathType Leaf)) {
        throw 'AOT requires Game.fscript next to the project.'
    }
    if ($PlayerProfile -eq 'Android') {
        if ($Mode -notin 'Interpreter','AOT','Off') { throw 'Android supports Interpreter, AOT or Off.' }
        $env:FLINT_ANDROID_MODE = $Mode
        $env:FLINT_ANDROID_SCENE = (Get-Item -LiteralPath $Scene).FullName
        # Windows PowerShell treats Gradle's stderr startup banner as an error.
        $ErrorActionPreference = 'Continue'
        & "$PSHOME/powershell.exe" -NoProfile -NonInteractive -ExecutionPolicy Bypass -File ./Setup.ps1 -Target Android -Build -Configuration Debug *> $log
        $ErrorActionPreference = 'Stop'
        if ($LASTEXITCODE) { exit 1 }
        $apk = Get-Item 'android/build/outputs/apk/debug/FlintEngine-debug.apk'
        Add-Type -AssemblyName System.IO.Compression.FileSystem
        $archive = [IO.Compression.ZipFile]::OpenRead($apk.FullName)
        try {
            $entry = $archive.GetEntry('assets/main.flint')
            if (!$entry) { throw 'The APK does not contain main.flint.' }
            $stream = $entry.Open()
            try {
                if ((Get-FileHash -InputStream $stream).Hash -ne (Get-FileHash -LiteralPath $Scene).Hash) {
                    throw 'The project changed during the build. Build again.'
                }
            } finally {
                $stream.Dispose()
            }
        } finally {
            $archive.Dispose()
        }
        Copy-Item -LiteralPath $apk.FullName -Destination $destination
        exit 0
    }

    $scriptEnabled = $PlayerProfile -eq '2D' -and $Mode -ne 'Off'
    if ($scriptEnabled -and !(Test-Path -LiteralPath $scriptSource)) {
        throw '2D scripting requires Game.fscript next to the project.'
    }
    $sceneAot = $PlayerProfile -eq 'Scene' -and $Mode -eq 'AOT'
    if ($PlayerProfile -eq 'Scene' -and $Mode -eq 'Off') {
        throw 'Scene supports Interpreter, JIT and AOT.'
    }
    $options = @(
        '-DFLINT_BUILD_EDITOR=OFF', '-DBUILD_TESTING=OFF', '-DFLINT_BUILD_PLAYER=ON',
        "-DFLINT_GRAPHICS_API=$GraphicsAPI", "-DFLINT_PLAYER_PROFILE=$PlayerProfile", "-DFLINT_PLAYER_SCENE:FILEPATH=$Scene",
        "-DFLINT_SCRIPT=$scriptEnabled",
        "-DFLINT_SCRIPT_JIT=$($Mode -eq 'JIT')", "-DFLINT_SCRIPT_AOT=$($Mode -eq 'AOT')"
    )
    if ($scriptEnabled -or $sceneAot) {
        $packages = Join-Path (Split-Path -Parent $Scene) 'Packages'
        if (Test-Path -LiteralPath $packages -PathType Container) {
            $scripts = @(Get-ChildItem -LiteralPath $packages -File -Filter '*.fscript' |
                Where-Object { $_.Extension -eq '.fscript' -and !($_.Attributes -band [IO.FileAttributes]::ReparsePoint) } |
                Sort-Object Name)
            $manifest = Join-Path $packages 'manifest.json'
            if (Test-Path -LiteralPath $manifest) {
                $lockData = [IO.File]::ReadAllText($manifest) | ConvertFrom-Json
                if ($null -eq $lockData.resolved) { throw 'Missing resolved packages in manifest.json' }
                foreach ($entry in ($lockData.resolved.PSObject.Properties | Sort-Object Name)) {
                    if ($entry.Name -cnotmatch '\A[a-z0-9_-][a-z0-9._-]*\z' -or $entry.Value -notmatch '\A[0-9]+\.[0-9]+\.[0-9]+\z') {
                        throw 'Invalid package identifier or version'
                    }
                    $folder = Join-Path $packages "Cache/$($entry.Name)@$($entry.Value)"
                    if (!(Test-Path -LiteralPath "$folder/package.json" -PathType Leaf)) { throw "Missing package $folder" }
                    if (Test-Path -LiteralPath "$folder/Runtime" -PathType Container) {
                        $scripts += @(Get-ChildItem -LiteralPath "$folder/Runtime" -File -Recurse -Filter '*.fscript' |
                            Where-Object { !($_.Attributes -band [IO.FileAttributes]::ReparsePoint) } | Sort-Object FullName)
                    }
                }
            }
            if ($scripts.Count) {
                $sources = @([IO.File]::ReadAllText($scriptSource))
                foreach ($file in $scripts) {
                    $sources += [IO.File]::ReadAllText($file.FullName)
                }
                $scriptSource = Join-Path $PWD "$build/Game.fscript"
                [IO.Directory]::CreateDirectory((Split-Path -Parent $scriptSource)) | Out-Null
                [IO.File]::WriteAllText($scriptSource, ($sources -join "`n"))
            }
        }
        if ($sceneAot) { $options += "-DFLINT_SCENE_SOURCE:FILEPATH=$scriptSource" }
        else { $options += "-DFLINT_SCRIPT_SOURCE:FILEPATH=$scriptSource" }
    }
    # Native warnings on stderr are nonfatal. Check each CMake exit code.
    $ErrorActionPreference = 'Continue'
    & $CMake --preset windows-x64 -B $build @options *> $log
    if ($LASTEXITCODE) { exit 1 }
    & $CMake --build $build --config Release --target Player *>> $log
    if ($LASTEXITCODE) { exit 1 }
    & $CMake --install $build --config Release --component Player --prefix $destination *>> $log
    exit $LASTEXITCODE
} catch {
    $_.Exception.Message | Out-File -LiteralPath $log -Append
    exit 1
} finally {
    $lock.Dispose()
}
