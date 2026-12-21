param(
    [Parameter(Mandatory)][string] $Source,
    [Parameter(Mandatory)][string] $Stage
)

$ErrorActionPreference = 'Stop'
$tar = Join-Path $env:SystemRoot 'System32\tar.exe'
$archive = $Source
if ($Source -cmatch '^https://[a-zA-Z0-9.-]+(/[a-zA-Z0-9_.-]+)+$') {
    $env:GIT_TERMINAL_PROMPT = '0'
    $git = (Get-Command git.exe -CommandType Application).Source
    $repo = Join-Path $Stage 'repo.git'
    $archive = Join-Path $Stage 'source.tar'
    & $git -c credential.helper= -c protocol.allow=never -c protocol.https.allow=always clone --bare --depth=1 -- $Source $repo
    if ($LASTEXITCODE) { throw 'Git clone failed' }
    & $git -C $repo archive --format=tar "--output=$archive" HEAD
    if ($LASTEXITCODE) { throw 'Git archive failed' }
} elseif (!(Test-Path -LiteralPath $archive -PathType Leaf)) {
    throw 'Expected an archive or an HTTPS Git URL'
}

$entries = @(& $tar -tf $archive)
if ($LASTEXITCODE -or $entries.Count -gt 4096) { throw 'Invalid or oversized archive' }
$manifests = @($entries | Where-Object { $_ -cmatch '^([a-zA-Z0-9_-][a-zA-Z0-9_.-]*/)?package\.json$' })
if ($manifests.Count -ne 1) { throw 'Expected one root package.json' }
$prefix = $manifests[0].Substring(0, $manifests[0].Length - 12)
$destination = Join-Path $Stage 'content'
$remaining = 16MB
foreach ($entry in $entries) {
    if (!$entry.StartsWith($prefix, [StringComparison]::Ordinal)) { continue }
    $relative = $entry.Substring($prefix.Length)
    if ($relative -cnotmatch '^(package\.json|README\.md|CHANGELOG\.md|(Runtime|Samples~)/([a-zA-Z0-9_-][a-zA-Z0-9_-]*/)*[a-zA-Z0-9_-][a-zA-Z0-9_.-]*\.fscript)$') { continue }
    if ($relative -match '(^|/)(con|prn|aux|nul|com[0-9]|lpt[0-9])(\.|/|$)') { throw 'Invalid file name' }
    # Stream selected members as data. Never extract archive paths or links to disk.
    $target = Join-Path $destination $relative
    [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($target)) | Out-Null
    $start = New-Object Diagnostics.ProcessStartInfo
    $start.FileName = $tar
    $start.UseShellExecute = $false
    $start.CreateNoWindow = $true
    $start.RedirectStandardOutput = $true
    $start.Arguments = '-xOf "' + $archive + '" -- "' + $entry + '"'
    $process = [Diagnostics.Process]::Start($start)
    try {
        $output = [IO.File]::Open($target, 'CreateNew', 'Write')
        try {
            $buffer = New-Object byte[] 16384
            while (($count = $process.StandardOutput.BaseStream.Read($buffer, 0, $buffer.Length)) -gt 0) {
                $remaining -= $count
                if ($remaining -lt 0) { throw 'Package exceeds 16 MiB' }
                $output.Write($buffer, 0, $count)
            }
        } finally { $output.Dispose() }
        $process.WaitForExit()
        if ($process.ExitCode) { throw 'Cannot read package member' }
    } finally {
        if (!$process.HasExited) { $process.Kill() }
        $process.Dispose()
    }
}
