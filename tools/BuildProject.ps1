param(
    [Parameter(Mandatory)][string] $Scene,
    [Parameter(Mandatory)][string] $CMake,
    [ValidateSet('Scene', '2D')][string] $PlayerProfile
)

$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)
$name = [IO.Path]::GetFileNameWithoutExtension($Scene)
$output = Join-Path $PWD "out/dist/$name"

if ($PlayerProfile) {
    $build = "out/build/editor-player-$PlayerProfile"
    $destination = Join-Path $output $PlayerProfile
    [IO.Directory]::CreateDirectory($destination) | Out-Null
    $log = Join-Path $destination 'build.log'
    $lock = [IO.File]::Open("$PWD/out/build/editor-player-$PlayerProfile.lock", 'OpenOrCreate', 'ReadWrite', 'None')
    try {
        & $CMake --preset windows-x64 -B $build -DFLINT_BUILD_EDITOR=OFF -DBUILD_TESTING=OFF -DFLINT_BUILD_PLAYER=ON "-DFLINT_PLAYER_PROFILE=$PlayerProfile" "-DFLINT_PLAYER_SCENE:FILEPATH=$Scene" *> $log
        if ($LASTEXITCODE) { exit 1 }
        & $CMake --build $build --config Release --target Player *>> $log
        if ($LASTEXITCODE) { exit 1 }
        & $CMake --install $build --config Release --component Player --prefix $destination *>> $log
        exit $LASTEXITCODE
    } finally {
        $lock.Dispose()
    }
}

Add-Type -AssemblyName System.Windows.Forms
$form = New-Object System.Windows.Forms.Form
$form.Text = 'Build - Flint Editor'
$form.ClientSize = '530,235'
$form.StartPosition = 'CenterScreen'
$form.FormBorderStyle = 'FixedDialog'
$form.MaximizeBox = $false
function Add-Control($type, $bounds, $text) {
    $control = New-Object "System.Windows.Forms.$type"
    $control.SetBounds($bounds[0], $bounds[1], $bounds[2], $bounds[3])
    $control.Text = $text
    $form.Controls.Add($control)
    return $control
}
$heading = Add-Control Label (16,16,490,20) 'Windows x64    /    Release'
$source = Add-Control TextBox (16,40,498,24) $Scene
$source.ReadOnly = $true
$choice = Add-Control ComboBox (16,76,140,24) ''
$choice.DropDownStyle = 'DropDownList'
$choice.Items.AddRange(@('Scene','2D'))
$label = Add-Control Label (16,112,490,18) 'Output folder'
$folder = Add-Control TextBox (16,132,498,24) ''
$folder.ReadOnly = $true
$choice.Add_SelectedIndexChanged({ $folder.Text = Join-Path $output $choice.Text })
$choice.SelectedIndex = 0
$status = Add-Control Label (16,176,370,46) ''
$button = Add-Control Button (400,174,114,32) 'Build'
$timer = New-Object System.Windows.Forms.Timer
$timer.Interval = 300
$scriptPath = $PSCommandPath
$button.Add_Click({
    try {
        $arguments = "-NoProfile -ExecutionPolicy Bypass -File `"$scriptPath`" -Scene `"$Scene`" -CMake `"$CMake`" -PlayerProfile $($choice.Text)"
        $script:worker = Start-Process "$PSHOME/powershell.exe" -ArgumentList $arguments -WindowStyle Hidden -PassThru
        $button.Enabled = $choice.Enabled = $false
        $status.Text = 'Building...'
        $timer.Start()
    } catch {
        $status.Text = $_.Exception.Message
    }
})
$timer.Add_Tick({
    if (!$worker.HasExited) { return }
    $timer.Stop()
    $status.Text = if ($worker.ExitCode -eq 0) { 'Build succeeded. Run player.exe in the output folder.' }
                   else { 'Build failed. Check build.log or wait for other builds to finish.' }
    $worker.Dispose()
    $button.Enabled = $choice.Enabled = $true
})
$form.Add_FormClosing({ param($sender, $eventArgs) $eventArgs.Cancel = $timer.Enabled })
[void]$form.ShowDialog()
$form.Dispose()
