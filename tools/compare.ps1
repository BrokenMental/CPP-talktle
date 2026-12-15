$ErrorActionPreference = 'Stop'
Set-Location "$PSScriptRoot\.."
function Measure-Talktle([string]$exe, [string[]]$arguments) {
    $path = (Resolve-Path $exe).Path
    $name = [IO.Path]::GetFileNameWithoutExtension($path)
    $before = @(Get-Process -Name $name -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Id)
    $app = Start-Process -FilePath $path -ArgumentList $arguments -PassThru -WindowStyle Hidden
    Start-Sleep -Seconds 5
    $watch = [Diagnostics.Stopwatch]::StartNew()
    $samples = foreach ($i in 0..15) {
        if ($i) { Start-Sleep -Seconds 1 }
        $group = @(Get-Process -Name $name | Where-Object { $_.Id -notin $before -and $_.Path -eq $path })
        if ($app.Id -notin $group.Id) { throw "Missing $name" }
        [pscustomobject]@{
            Ids = ($group.Id | Sort-Object) -join ','
            CPU = ($group | Measure-Object CPU -Sum).Sum
            PrivateMiB = ($group | Measure-Object PrivateMemorySize64 -Sum).Sum / 1MB
            WorkingMiB = ($group | Measure-Object WorkingSet64 -Sum).Sum / 1MB
        }
    }
    $seconds = $watch.Elapsed.TotalSeconds
    if (@($samples.Ids | Select-Object -Unique).Count -ne 1) { throw 'Process set changed' }
    [pscustomobject]@{
        Name = $name
        Processes = $group.Count
        Seconds = $seconds
        CpuSeconds = $samples[-1].CPU - $samples[0].CPU
        OneCorePercent = 100 * ($samples[-1].CPU - $samples[0].CPU) / $seconds
        AvgPrivateMiB = ($samples | Measure-Object PrivateMiB -Average).Average
        AvgWorkingMiB = ($samples | Measure-Object WorkingMiB -Average).Average
    } | Format-List
    if (!$app.WaitForExit(12000) -or $app.ExitCode) { throw 'Benchmark shutdown failed' }
}
Measure-Talktle '.build\Talktle\Talktle.exe' @('--bench')
Measure-Talktle 'node_modules\electron\dist\electron.exe' @('.', '--bench')
