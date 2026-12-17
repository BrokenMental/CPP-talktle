# PowerShell 7, Windows. Samples only the newly launched process.
param(
    [ValidateSet(1200, 20)][int]$Period = 1200,
    [ValidateRange(1, 4320)][int]$Cycles = 3
)
$ErrorActionPreference = 'Stop'
if ($Period * $Cycles -gt 86400) { throw 'Requested timer duration exceeds 24 hours.' }
$exe = (Resolve-Path "$PSScriptRoot/../.build/Talktle/Talktle.exe").Path
if (!('TalktleResources' -as [type])) {
    Add-Type @'
using System;
using System.Runtime.InteropServices;
public static class TalktleResources {
    [DllImport("user32.dll")]
    public static extern uint GetGuiResources(IntPtr process, uint flags);
}
'@
}
$expected = ($Period + 7) * $Cycles
$csv = "$PSScriptRoot/../.build/soak-$(Get-Date -Format yyyyMMdd-HHmmss)-$PID.csv"
$app = Start-Process $exe -ArgumentList "--soak $Period $Cycles" -WindowStyle Hidden -PassThru
$watch = [Diagnostics.Stopwatch]::StartNew()
try {
    Write-Output "PID $($app.Id), expected $expected seconds, samples $csv"
    while (!$app.WaitForExit(1000)) {
        $app.Refresh()
        if ($app.HasExited) { break }
        $time = $watch.Elapsed.TotalSeconds
        if ($time -gt $expected + 90) { throw 'Timer did not complete in time.' }
        if ($time -ge $expected) { continue }
        [pscustomobject]@{
            Seconds = [math]::Round($time, 3)
            PrivateMiB = $app.PrivateMemorySize64 / 1MB
            WorkingMiB = $app.WorkingSet64 / 1MB
            PeakWorkingMiB = $app.PeakWorkingSet64 / 1MB
            CpuSeconds = $app.TotalProcessorTime.TotalSeconds
            Handles = $app.HandleCount
            Gdi = [TalktleResources]::GetGuiResources($app.Handle, 0)
            User = [TalktleResources]::GetGuiResources($app.Handle, 1)
        } | Export-Csv $csv -Append -NoTypeInformation
    }
    if ($app.ExitCode -ne 0 -or $watch.Elapsed.TotalSeconds -lt $expected - 1) {
        throw "Incomplete run, exit $($app.ExitCode) after $($watch.Elapsed.TotalSeconds) seconds."
    }
} finally {
    if (!$app.HasExited) { $app.Kill(); $app.WaitForExit() }
    $app.Dispose()
}

# The window may already be releasing resources during the last reset.
$rows = @(Import-Csv $csv | Where-Object {
    [double]$_.Seconds -ge 5 -and [double]$_.Seconds -lt $expected
})
if ($rows.Count -lt 0.9 * ($expected - 5)) { throw 'Insufficient samples after warmup.' }
$first = $rows[0]
$last = $rows[-1]
$failed = @()
foreach ($field in 'PrivateMiB','WorkingMiB','PeakWorkingMiB','Handles','Gdi','User') {
    $stats = $rows | ForEach-Object { [double]$_.$field } | Measure-Object -Minimum -Maximum -Average
    '{0}: first {1}, last {2}, min {3:N3}, avg {4:N3}, max {5:N3}' -f $field,
        $first.$field, $last.$field, $stats.Minimum, $stats.Average, $stats.Maximum
    if (($field -eq 'PrivateMiB' -and $stats.Maximum -gt 5) -or
        ($field -eq 'PeakWorkingMiB' -and $stats.Maximum -gt 20)) { $failed += $field }
    if ($field -in 'Gdi','User' -and $stats.Minimum -eq 0) { $failed += "Invalid $field sample" }
}
if ($Period -eq 1200) {
    # Exclude startup and the first alert from the idle CPU measurement.
    $idleEnd = $rows | Where-Object { [double]$_.Seconds -lt $Period } | Select-Object -Last 1
    $cpu = 100 * ([double]$idleEnd.CpuSeconds - [double]$first.CpuSeconds) /
        ([double]$idleEnd.Seconds - [double]$first.Seconds)
    'Idle CPU (one core): {0:N5}%' -f $cpu
    if ($cpu -gt 0.1) { $failed += 'Idle CPU' }
}
if ($failed.Count) { throw "Failed: $failed" }
$index = 0
for ($i = 1; $i -le $Cycles; $i++) {
    $end = ($Period + 7) * $i
    while ($index -lt $rows.Count -and [double]$rows[$index].Seconds -lt $end) { $index++ }
    if (!$index -or [double]$rows[$index - 1].Seconds -lt $end - 5) {
        throw "Missing sample near cycle $i end."
    }
    $sample = $rows[$index - 1]
    'Cycle {0}: private {1} MiB, working {2} MiB, handles {3}, GDI {4}, USER {5}' -f $i,
        $sample.PrivateMiB, $sample.WorkingMiB, $sample.Handles, $sample.Gdi, $sample.User
}
"Completed $Cycles cycles in $($watch.Elapsed.TotalSeconds) seconds. Review CSV for growth."
