param([string]$Build = "out/build/script")
$ErrorActionPreference = "Stop"
$root = (Resolve-Path $Build).Path
$bin = Join-Path $root Release
dotnet build "$PSScriptRoot/Bench.csproj" --artifacts-path "$root/net" -c Release
if ($LASTEXITCODE) { throw "CoreCLR build failed" }
Push-Location $bin
try {
    $vm = @(./ScriptBench.exe)
    if ($LASTEXITCODE) { throw "VM failed" }
    $clr = @(dotnet "$root/net/bin/Bench/release/Bench.dll")
    if ($LASTEXITCODE -or $vm.Count -ne 5 -or $clr.Count -ne 6) { throw "Missing results" }
    for ($i = 0; $i -lt $clr.Count; ++$i) {
        $a = $vm[[Math]::Min($vm.Count - 1,$i)] -split ' '
        $b = $clr[$i] -split ' '
        if ($a[1] -ne $a[2] -or $a[1] -ne $b[1] -or !$b[0].Contains($a[0])) { throw "Mismatched result for $($a[0])" }
        [pscustomobject]@{
            Case = if ($a[0] -eq "Batch") { $b[0] } else { $a[0] }
            Bits = $a[1]
            VM_ns = $a[3]
            JIT_ns = if ($a.Count -ge 7) { if ($a[5] -ne $a[1]) { throw "JIT mismatch" }; $a[6] }
            AOT_ns = $a[4]
            CLR_ns = $b[2]
            AOT_over_CLR = [math]::Round([double]$a[4] / [double]$b[2], 2)
        }
    }
}
finally { Pop-Location }
