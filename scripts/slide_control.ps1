# Read gestures from the AMB82 serial port and turn slides (Right / Left arrow key).
#   Presenting:  powershell -ExecutionPolicy Bypass -File scripts\slide_control.ps1 -Port COM9
#   Testing:     powershell -ExecutionPolicy Bypass -File scripts\slide_control.ps1 -Port COM9 -Label next_x20 -NoKeys -Seconds 120
# Every gesture is appended to test-data\<Label>_<time>.csv (written line by line, so Ctrl+C is safe).
# Keys go to the window in front, so click the PowerPoint / PDF window after starting this script.
# Keep this file ASCII-only: Windows PowerShell 5.1 reads BOM-less UTF-8 as the ANSI code page.
param(
    [string]$Port = 'COM9',
    [string]$Label = 'session',
    [int]$Seconds = 0,        # 0 = run until Ctrl+C
    [switch]$NoKeys,          # log only, do not press keys
    [switch]$ShowDistance     # also print every distance reading
)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Windows.Forms

$root = Split-Path -Parent $PSScriptRoot
$dataDir = Join-Path $root 'test-data'
New-Item -ItemType Directory -Force $dataDir | Out-Null
$csv = Join-Path $dataDir ("{0}_{1}.csv" -f $Label, (Get-Date -Format 'yyyyMMdd-HHmmss'))
Set-Content -Path $csv -Value 'pc_time,board_ms,type,gesture,held_ms' -Encoding UTF8

$sp = New-Object System.IO.Ports.SerialPort $Port, 115200, 'None', 8, 'One'
$sp.ReadTimeout = 500
$sp.NewLine = "`n"
$counts = @{ NEXT = 0; PREV = 0; IGNORED = 0 }
$end = if ($Seconds -gt 0) { (Get-Date).AddSeconds($Seconds) } else { [datetime]::MaxValue }
try {
    $sp.Open()
    $sp.DiscardInBuffer()
    $mode = if ($NoKeys) { 'log only' } else { 'sending keys' }
    Write-Host "Listening on $Port ($mode). Hand down = next, hand up = previous. Ctrl+C to stop."
    while ((Get-Date) -lt $end) {
        try { $line = $sp.ReadLine().Trim() } catch [System.TimeoutException] { continue }
        $now = Get-Date -Format 'HH:mm:ss.fff'
        $f = $line.Split(',')
        if ($line.StartsWith('EVENT,GESTURE,')) {
            $g = $f[2]
            $counts[$g]++
            Add-Content -Path $csv -Value "$now,$($f[3]),GESTURE,$g,$($f[4])" -Encoding UTF8
            $color = if ($g -eq 'NEXT') { 'Green' } else { 'Cyan' }
            Write-Host ("{0}  {1}  (hand {2} ms)" -f $now, $g, $f[4]) -ForegroundColor $color
            if (-not $NoKeys) {
                $key = if ($g -eq 'NEXT') { '{RIGHT}' } else { '{LEFT}' }
                [System.Windows.Forms.SendKeys]::SendWait($key)
            }
        } elseif ($line.StartsWith('EVENT,IGNORED,')) {
            $counts['IGNORED']++
            Add-Content -Path $csv -Value "$now,$($f[2]),IGNORED,,$($f[3])" -Encoding UTF8
            Write-Host ("{0}  ignored (hand {1} ms)" -f $now, $f[3]) -ForegroundColor DarkGray
        } elseif ($ShowDistance -and $line.StartsWith('D,')) {
            Write-Host ("{0}  {1} cm  {2}" -f $now, $f[2], $f[3]) -ForegroundColor DarkGray
        }
    }
} finally {
    if ($sp.IsOpen) { $sp.Close() }
    Write-Host ("NEXT={0} PREV={1} IGNORED={2}  saved {3}" -f $counts.NEXT, $counts.PREV, $counts.IGNORED, $csv) -ForegroundColor Yellow
}
