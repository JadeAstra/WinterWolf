# Every kernel, best of $Runs, in C++ (kernels.exe, from build.bat) and in WinterWolf on each build
# given, all kept on the fast cores (bench\fastcores.ps1): a line per kernel, its time on each,
# for plans/M10-speed.html. A build given as `exe@NAME=VALUE` runs with that variable set (the SSA
# tier beside the first: build\clang\ww.exe,build\clang\ww.exe@WW_SSA=on).
#   powershell -ExecutionPolicy Bypass -File bench\kernels\time.ps1 -Ww build\clang\ww.exe[,other\ww.exe] [-Runs 3] [-Only blur,flood]
param([string[]]$Ww = @('build\clang\ww.exe'), [int]$Runs = 3, [string]$Only = '')
$Ww = $Ww | ForEach-Object { $_ -split ',' }   # one string, from -File
$here = $PSScriptRoot
$repo = Split-Path (Split-Path $here)
. (Join-Path $repo 'bench\fastcores.ps1')
$mask = Get-FastCoreMask
$kernels = @('lineEnds', 'idct', 'huffman', 'gradient', 'radial', 'blur', 'gaussian', 'shrink', 'flood', 'lineIndex', 'lineWorker', 'base64Encode', 'base64Decode', 'xml')
if ($Only) { $kernels = $kernels | Where-Object { ($Only -split ',') -contains $_ } }
$programs = @(@{ name = 'C++'; key = 'C++'; exe = (Join-Path $here 'kernels.exe'); args = @(); variable = $null; value = $null })
foreach ($j in $Ww) {
    $path, $setting = $j -split '@', 2
    $variable, $value = if ($setting) { $setting -split '=', 2 } else { $null, $null }
    $exe = if ([IO.Path]::IsPathRooted($path)) { $path } else { Join-Path $repo $path }
    $label = (Split-Path (Split-Path $exe) -Leaf) + $(if ($setting) { "@$value" } else { '' })
    $programs += @{ name = $label; key = $j; exe = $exe; args = @((Join-Path $here 'kernels.ww')); variable = $variable; value = $value }
}
"pinned to the fast cores, mask {0:X}; best of $Runs" -f $mask
"{0,-10} {1}" -f 'kernel', (($programs | ForEach-Object { '{0,12}' -f $_.name }) -join '')
foreach ($k in $kernels) {
    $best = @{}
    $checks = @{}
    for ($r = 0; $r -lt $Runs; $r++) {
        foreach ($p in $programs) {
            if ($p.variable) { Set-Item -Path "env:$($p.variable)" -Value $p.value }
            try {
                $line = (Invoke-Pinned $p.exe ($p.args + @($k)) $mask | Where-Object { $_ -match "^$k \d+ ms" } | Select-Object -First 1)
            } finally {
                if ($p.variable) { Remove-Item -Path "env:$($p.variable)" -ErrorAction SilentlyContinue }
            }
            if ($line -notmatch "^$k (\d+) ms \((.*)\)") { throw "$($p.exe) $k gave: $line" }
            $ms = [int]$Matches[1]
            if (-not $best.ContainsKey($p.key) -or $ms -lt $best[$p.key]) { $best[$p.key] = $ms }
            $checks[$p.key] = $Matches[2]
        }
    }
    $same = if (($checks.Values | Select-Object -Unique).Count -eq 1) { 'same' } else { 'DIFF: ' + (($checks.Values) -join ' | ') }
    "{0,-10} {1}  {2}" -f $k, (($programs | ForEach-Object { '{0,12}' -f $best[$_.key] }) -join ''), $same
}
