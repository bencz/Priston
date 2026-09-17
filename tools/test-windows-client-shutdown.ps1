param(
    [ValidateRange(1, 20)][int]$Iterations = 3,
    [ValidateRange(1, 60)][int]$StartupSeconds = 5,
    [ValidateRange(500, 30000)][int]$MaximumExitMilliseconds = 3000
)

$ErrorActionPreference = 'Stop'
$clientDirectory = Join-Path (Split-Path $PSScriptRoot -Parent) 'bin/Client'
$executable = Join-Path $clientDirectory 'PristonClient.exe'
if (Get-Process -Name PristonClient -ErrorAction SilentlyContinue) {
    throw 'Close your client before running this opening-screen shutdown regression.'
}

for ($iteration = 1; $iteration -le $Iterations; ++$iteration) {
    $client = Start-Process -FilePath $executable -WorkingDirectory $clientDirectory -WindowStyle Hidden -PassThru
    try {
        Start-Sleep -Seconds $StartupSeconds
        $client.Refresh()
        if ($client.HasExited) { throw "Client exited during startup: $($client.ExitCode)" }
        $watch = [Diagnostics.Stopwatch]::StartNew()
        if (-not $client.CloseMainWindow()) { throw 'Client has no closable main window.' }
        if (-not $client.WaitForExit($MaximumExitMilliseconds)) {
            throw "Client did not exit within $MaximumExitMilliseconds ms."
        }
        $watch.Stop()
        $result = [pscustomobject]@{
            Iteration = $iteration
            ExitMilliseconds = $watch.ElapsedMilliseconds
            ExitCode = $client.ExitCode
        }
        $result
        if ($client.ExitCode -ne 0) { throw "Client crashed on exit: $($client.ExitCode)" }
    }
    finally {
        # Only this script's fresh, unauthenticated test process may be stopped.
        if (-not $client.HasExited) { $client.Kill(); $client.WaitForExit() }
        $client.Dispose()
    }
}
