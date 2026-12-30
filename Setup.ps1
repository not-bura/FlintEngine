#requires -Version 5.1
[CmdletBinding()]
param(
    [ValidateSet('Windows', 'Android', 'All')]
    [string] $Target = 'Windows',
    [ValidateSet('Debug', 'Release')]
    [string] $Configuration = 'Debug',
    [ValidateSet('Both', 'Editor', 'CLI', 'MCP', 'Player')]
    [string] $App = 'Both',
    [ValidateSet('2D', 'Scene')]
    [string] $PlayerProfile = '2D',
    [ValidateSet('Vulkan', 'DirectX', 'OpenGL')]
    [string] $GraphicsAPI = 'Vulkan',
    [switch] $Samples,
    [switch] $Test,
    [switch] $Build
)

$ErrorActionPreference = 'Stop'
$external = Join-Path $PSScriptRoot 'External'

function Install-FlintArchive($Url, $Hash, $Folder, $Destination, $Algorithm = 'SHA256') {
    $stage = Join-Path $external ([guid]::NewGuid().ToString())
    $zip = Join-Path $stage 'package.zip'
    New-Item -ItemType Directory -Path $stage -Force | Out-Null
    try {
        Write-Host "Downloading $Url"
        $ProgressPreference = 'SilentlyContinue'
        Invoke-WebRequest -UseBasicParsing -Uri $Url -OutFile $zip
        if ((Get-FileHash -LiteralPath $zip -Algorithm $Algorithm).Hash -ne $Hash) {
            throw "Checksum mismatch for $Url"
        }
        Expand-Archive -LiteralPath $zip -DestinationPath "$stage/unpacked"
        $source = @(Get-ChildItem "$stage/unpacked" -Directory -Filter $Folder)
        if ($source.Count -ne 1 -or (Test-Path -LiteralPath $Destination)) {
            throw "Unexpected archive layout or existing destination: $Destination"
        }
        New-Item -ItemType Directory -Force -Path (Split-Path $Destination) | Out-Null
        Move-Item -LiteralPath $source[0].FullName -Destination $Destination
    }
    finally {
        if ((Split-Path (Resolve-Path -LiteralPath $stage).Path) -eq $external) {
            Remove-Item -LiteralPath $stage -Recurse -Force
        }
    }
}

function Expand-FlintVulkan($Package, $Destination) {
    $tar = (Get-Command tar.exe -CommandType Application -ErrorAction Stop).Source
    $stage = Join-Path $external ([guid]::NewGuid().ToString())
    $root = "$stage\sdk"
    $archive = "$stage\part.7z"
    New-Item -ItemType Directory -Path "$root\Licenses" -Force | Out-Null
    try {
        $stream = [IO.File]::OpenRead($Package)
        try {
            # These byte ranges belong only to the pinned, SHA-256 verified LunarG package.
            # Update them together with the version and digest. Never run the installer.
            $parts = @(
                @{ Offset = 34739490; Length = 944; Entry = 'Licenses\LICENSE.txt' }
                @{ Offset = 34778972; Length = 171067028; Entry = 'Bin/glslc.exe', 'Bin/spirv-cross.exe' }
                @{ Offset = 251802071; Length = 2016613; Entry = 'Include' }
                @{ Offset = 253818724; Length = 22927079; Entry = 'Lib/vulkan-1.lib' }
            )
            foreach ($part in $parts) {
                $stream.Position = $part.Offset
                $bytes = [byte[]]::new($part.Length)
                if ($stream.Read($bytes, 0, $bytes.Length) -ne $bytes.Length) {
                    throw "Incomplete Vulkan SDK package: $($part.Entry)"
                }
                if ($part.Entry -eq 'Licenses\LICENSE.txt') {
                    [IO.File]::WriteAllBytes((Join-Path $root $part.Entry), $bytes)
                    continue
                }
                [IO.File]::WriteAllBytes($archive, $bytes)
                $entries = @($part.Entry)
                & $tar -xf $archive -C $root @entries
                if ($LASTEXITCODE) { throw "Cannot extract $($part.Entry). Windows tar with 7z support is required." }
            }
        }
        finally {
            $stream.Dispose()
        }
        & "$root\Bin\glslc.exe" --version
        if ($LASTEXITCODE) { throw 'Extracted glslc failed to start.' }
        if (Test-Path -LiteralPath "$Destination\Bin\glslc.exe") {
            # Older local SDK extractions only included glslc.
            Copy-Item -LiteralPath "$root\Bin\spirv-cross.exe" -Destination "$Destination\Bin\spirv-cross.exe"
            return
        }
        if (Test-Path -LiteralPath $Destination) { throw "Destination already exists: $Destination" }
        New-Item -ItemType Directory -Force -Path (Split-Path $Destination) | Out-Null
        Move-Item -LiteralPath $root -Destination $Destination
    }
    finally {
        if ((Split-Path (Resolve-Path -LiteralPath $stage).Path) -eq $external) {
            Remove-Item -LiteralPath $stage -Recurse -Force
        }
    }
}

function Initialize-FlintWindows {
    $finder = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $message = 'Install Visual Studio 2026 or Build Tools with Desktop development with C++ (v145) and Windows SDK.'
    if (!(Test-Path $finder)) { throw $message }
    $vs = & $finder -latest -products '*' -version '[18.0,19.0)' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (!$vs) { throw $message }

    Write-Host "Windows: $vs"
    $enableEditor = if ($App -in 'CLI', 'MCP', 'Player' -and !$Test) { 'OFF' } else { 'ON' }
    $enablePlayer = if ($App -eq 'Player' -or $Test) { 'ON' } else { 'OFF' }
    if ($Samples -or $enablePlayer -eq 'ON' -or $enableEditor -eq 'ON') { Initialize-FlintVulkan }
    $cmake = "$vs\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
    if (!(Test-Path -LiteralPath $cmake)) {
        $cmake = (Get-Command cmake.exe -CommandType Application -ErrorAction Stop).Source
    }
    Push-Location -LiteralPath $PSScriptRoot
    try {
        $preset = "windows-$($Configuration.ToLowerInvariant())"
        $enableSamples = if ($Samples) { 'ON' } else { 'OFF' }
        & $cmake --preset windows-x64 "-DFLINT_BUILD_SAMPLES=$enableSamples" "-DFLINT_BUILD_EDITOR=$enableEditor" "-DFLINT_BUILD_PLAYER=$enablePlayer" "-DFLINT_PLAYER_PROFILE=$PlayerProfile" "-DFLINT_GRAPHICS_API=$GraphicsAPI" -DBUILD_TESTING=ON
        if ($LASTEXITCODE) { throw "CMake configure failed ($LASTEXITCODE)" }
        if ($Build -or $Test) {
            $options = @('--build', '--preset', $preset)
            if (!$Test) {
                $options += '--target'
                if ($App -in 'Editor', 'Both') { $options += 'Editor' }
                if ($App -in 'CLI', 'Both') { $options += 'CLI' }
                if ($App -in 'MCP', 'Both') { $options += 'MCP' }
                if ($App -eq 'Player') { $options += 'Player' }
                if ($Samples) { $options += 'Samples' }
            }
            & $cmake @options
            if ($LASTEXITCODE) { throw "CMake build failed ($LASTEXITCODE)" }
        }
        if ($Test) {
            $ctest = Join-Path (Split-Path -Parent $cmake) 'ctest.exe'
            & $ctest --preset $preset
            if ($LASTEXITCODE) { throw "CTest failed ($LASTEXITCODE)" }
        }
    }
    finally {
        Pop-Location
    }
}

function Initialize-FlintVulkan {
    $version = '1.4.370.0'
    $sdk = "$external\Vulkan\$version"
    $installed = Test-Path -LiteralPath "$sdk\Bin\glslc.exe"
    if (!$installed -or !(Test-Path -LiteralPath "$sdk\Bin\spirv-cross.exe")) {
        if (!$installed) {
            Write-Host 'LunarG Vulkan SDK: https://vulkan.lunarg.com/sdk/home'
            if ((Read-Host 'Accept Vulkan SDK licenses and install files locally? [y/N]') -ne 'y') {
                throw 'Vulkan setup cancelled.'
            }
        }
        $name = "vulkansdk-windows-X64-$version.exe"
        $installer = "$external\$name"
        $hash = '05b984f7279c82b5e4cee9db326ade1f759230fa07a37f5f1f486f158f3a4102'
        if (!(Test-Path $installer) -or (Get-FileHash $installer).Hash -ne $hash) {
            $ProgressPreference = 'SilentlyContinue'
            Invoke-WebRequest -UseBasicParsing -Uri "https://sdk.lunarg.com/sdk/download/$version/windows/$name" -OutFile $installer
        }
        if ((Get-FileHash $installer).Hash -ne $hash) { throw 'Vulkan SDK checksum mismatch.' }
        Expand-FlintVulkan $installer $sdk
    }
    foreach ($file in 'Bin/glslc.exe', 'Bin/spirv-cross.exe', 'Include/vulkan/vulkan.hpp', 'Lib/vulkan-1.lib') {
        if (!(Test-Path -LiteralPath "$sdk/$file")) {
            throw "Missing $sdk/$file."
        }
    }
    Write-Host "Vulkan SDK: $sdk"
}

function Initialize-FlintAndroid {
    $sdk = "$external\Android"
    $properties = "$PSScriptRoot/android/local.properties"
    if ((Test-Path $properties) -and (Select-String -LiteralPath $properties -Pattern '^\s*(sdk|ndk|cmake)\.dir\s*=' -Quiet)) {
        throw 'Remove SDK path overrides from android/local.properties to use the repository SDK.'
    }
    $manager = "$sdk\cmdline-tools\19.0\bin\sdkmanager.bat"
    if (!(Test-Path $manager)) {
        Write-Host 'Android SDK License Agreement: https://developer.android.com/studio#downloads'
        if ((Read-Host 'Do you agree to the Android SDK License Agreement and download Command-line Tools? [y/N]') -ne 'y') {
            throw 'Android setup cancelled.'
        }
        Install-FlintArchive 'https://dl.google.com/android/repository/commandlinetools-win-13114758_latest.zip' `
            '54a582f3bf73e04253602f2d1c80bd5868aac115' 'cmdline-tools' "$sdk/cmdline-tools/19.0" SHA1
    }

    $jdk = "$external/jdk-17"
    $compiler = Get-Command javac.exe -ErrorAction SilentlyContinue
    foreach ($candidate in @($env:JAVA_HOME, $(if ($compiler) { Split-Path (Split-Path $compiler.Source) }), $jdk)) {
        if ($candidate -and (Test-Path "$candidate/bin/javac.exe") -and
            (Test-Path "$candidate/release") -and (Select-String -Path "$candidate/release" -Pattern '^JAVA_VERSION="17[."]' -Quiet)) {
            $jdk = $candidate
            break
        }
    }
    if (!(Test-Path "$jdk/bin/javac.exe")) {
        $assets = Invoke-RestMethod 'https://api.adoptium.net/v3/assets/latest/17/hotspot?architecture=x64&image_type=jdk&os=windows'
        $package = $assets[0].binary.package
        Install-FlintArchive $package.link $package.checksum 'jdk-*' $jdk
    }

    $gradle = "$external\gradle-8.9\bin\gradle.bat"
    if (!(Test-Path $gradle)) {
        Install-FlintArchive 'https://services.gradle.org/distributions/gradle-8.9-bin.zip' `
            'd725d707bfabd4dfdc958c624003b3c80accc03f7037b5122c4b1d0ef15cecab' 'gradle-8.9' "$external/gradle-8.9"
    }

    $env:JAVA_HOME = [IO.Path]::GetFullPath($jdk)
    $env:ANDROID_HOME = $sdk
    $env:ANDROID_SDK_ROOT = $sdk
    $env:ANDROID_USER_HOME = "$external\home\.android"
    $env:ANDROID_SDK_HOME = "$external\home"
    $env:GRADLE_USER_HOME = "$external\gradle-cache"
    $env:JAVA_TOOL_OPTIONS = "-Duser.home=`"$external\home`" -Djava.io.tmpdir=`"$env:TEMP`""
    $paths = "$env:JAVA_HOME\bin", "$sdk\platform-tools", "$external\gradle-8.9\bin"
    $env:PATH = ($paths + ($env:PATH.Split(';') | Where-Object { $_ -notin $paths })) -join ';'
    $packages = 'platform-tools', 'platforms;android-35', 'build-tools;35.0.0', 'ndk;27.0.12077973', 'cmake;3.22.1'
    $missing = @($packages | Where-Object { !(Test-Path "$sdk/$($_.Replace(';', '/'))/package.xml") })
    if ($missing.Count) {
        $list = "$external\packages.txt"
        Set-Content -LiteralPath $list -Encoding ASCII -Value $missing
        & $manager "--sdk_root=$sdk" --install "--package_file=$list"
        if ($LASTEXITCODE) { throw "sdkmanager failed ($LASTEXITCODE)" }
    }
    foreach ($package in $missing) {
        $path = $package.Replace(';', '/')
        if (!(Test-Path "$sdk/$path/package.xml")) { throw "Missing Android package: $package" }
    }
    Write-Host "Android SDK: $sdk, JDK: $jdk"
    if ($Build) {
        $finder = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
        $cmake = & $finder -latest -products '*' -find 'Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe' | Select-Object -First 1
        if (!$cmake) { $cmake = (Get-Command cmake.exe -CommandType Application -ErrorAction Stop).Source }
        $hostBuild = "$PSScriptRoot/out/build/script-host"
        & $cmake -S $PSScriptRoot -B $hostBuild -A x64 -DFLINT_BUILD_EDITOR=OFF -DBUILD_TESTING=OFF
        if ($LASTEXITCODE) { throw 'Cannot configure the host script compiler' }
        & $cmake --build $hostBuild --config Release --target fscript fshader
        if ($LASTEXITCODE) { throw 'Cannot build the host script compiler' }
        & $gradle --no-daemon -p "$PSScriptRoot/android" "assemble$Configuration"
        if ($LASTEXITCODE) { throw "Gradle failed ($LASTEXITCODE)" }
    }
}

$saved = @{}
foreach ($key in 'TEMP','TMP','JAVA_HOME','JAVA_TOOL_OPTIONS','ANDROID_HOME','ANDROID_SDK_ROOT','ANDROID_USER_HOME','ANDROID_SDK_HOME','GRADLE_USER_HOME','PATH') {
    $saved[$key] = [Environment]::GetEnvironmentVariable($key)
}
try {
    $env:TEMP = $env:TMP = "$external\tmp"
    New-Item -ItemType Directory -Force -Path $env:TEMP | Out-Null
    if ($Target -ne 'Windows') { New-Item -ItemType Directory -Force -Path "$external\home\.android" | Out-Null }
    if ($Target -ne 'Android') { Initialize-FlintWindows }
    if ($Target -ne 'Windows') { Initialize-FlintAndroid }
}
finally {
    foreach ($key in $saved.Keys) {
        [Environment]::SetEnvironmentVariable($key, $saved[$key])
    }
}
