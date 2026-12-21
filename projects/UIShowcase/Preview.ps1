$ErrorActionPreference = 'Stop'
$editor = Join-Path $PSScriptRoot '../../out/build/windows-x64/bin/Debug/editor.exe'
if (!(Test-Path -LiteralPath $editor)) {
    $editor = Join-Path $PSScriptRoot '../../out/build/windows-x64/bin/Release/editor.exe'
}
if (!(Test-Path -LiteralPath $editor)) {
    throw 'Build Editor with the windows-debug or windows-release preset first.'
}
& $editor (Join-Path $PSScriptRoot 'UIShowcase.flint')
