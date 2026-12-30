param(
    [Parameter(Mandatory = $true)]
    [ValidateSet("rock", "paper", "scissors", "background")]
    [string]$Label,

    [int]$Count = 30,
    [double]$IntervalSeconds = 2,
    [string]$BaseUrl = "http://192.168.4.1"
)

$ErrorActionPreference = "Stop"

# This script is meant to sit in the rps-edge-ai project root,
# next to the dataset folder.
$datasetDir = Join-Path $PSScriptRoot "dataset\$Label"
New-Item -ItemType Directory -Force -Path $datasetDir | Out-Null

$before = @(Get-ChildItem -Path $datasetDir -Filter "*.jpg" -File).Count
Write-Host ""
Write-Host "Label: $Label"
Write-Host "Save to: $datasetDir"
Write-Host "Existing images: $before"
Write-Host "New images this run: $Count (one every $IntervalSeconds seconds)"
Write-Host ""
Write-Host "Get your hand ready (about 20 cm from the camera)."
Write-Host "Starting in 5 seconds. Press Ctrl+C to stop."
Start-Sleep -Seconds 5

$saved = 0
for ($i = 1; $i -le $Count; $i++) {
    $stamp = Get-Date -Format "yyyyMMdd_HHmmss_fff"
    $file = Join-Path $datasetDir ("{0}_{1}.jpg" -f $Label, $stamp)

    try {
        Invoke-WebRequest -Uri "$BaseUrl/capture" -OutFile $file -TimeoutSec 10 -UseBasicParsing
    }
    catch {
        Write-Host ""
        Write-Host "Capture failed: $($_.Exception.Message)" -ForegroundColor Red
        Write-Host "Check that this PC is connected to Wi-Fi 'AtomS3R-CAM' and that http://192.168.4.1/ opens in a browser."
        if (Test-Path $file) { Remove-Item $file -Force }
        break
    }

    $size = (Get-Item $file).Length
    if ($size -le 0) {
        Remove-Item $file -Force
        Write-Host "Empty image received. Stopping." -ForegroundColor Red
        break
    }

    $saved++
    Write-Host ("[{0}/{1}] saved {2} ({3} bytes)" -f $i, $Count, (Split-Path $file -Leaf), $size)
    [Console]::Beep(880, 80)

    if ($i -lt $Count) {
        if ($i % 10 -eq 0) {
            Write-Host ""
            Write-Host "Pause: change the angle, distance, or hand position a little, then press Enter."
            [void](Read-Host)
            Write-Host "Resuming in 3 seconds..."
            Start-Sleep -Seconds 3
        }
        else {
            Start-Sleep -Milliseconds ([int]($IntervalSeconds * 1000))
        }
    }
}

$after = @(Get-ChildItem -Path $datasetDir -Filter "*.jpg" -File).Count
Write-Host ""
Write-Host "Done. Saved $saved new images. $Label now has $after images."
