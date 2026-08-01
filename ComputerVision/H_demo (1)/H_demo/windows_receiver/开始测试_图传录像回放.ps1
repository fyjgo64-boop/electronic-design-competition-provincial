param(
    [string]$RtspUrl = "rtsp://10.211.208.114:8554/live"
)

$ErrorActionPreference = "Stop"
$recordDir = Join-Path $PSScriptRoot "recordings"
New-Item -ItemType Directory -Force -Path $recordDir | Out-Null

$ffmpeg = (Get-Command ffmpeg.exe -ErrorAction Stop).Source
$ffplay = (Get-Command ffplay.exe -ErrorAction Stop).Source
$ffprobe = (Get-Command ffprobe.exe -ErrorAction Stop).Source
$stamp = Get-Date -Format "yyyyMMdd_HHmmss"
$output = Join-Path $recordDir "H_TEST_$stamp.ts"

Write-Host "RTSP: $RtspUrl" -ForegroundColor Cyan
Write-Host "REC : $output" -ForegroundColor Red
Write-Host "正在打开实时画面并开始录像……" -ForegroundColor Yellow

$previewArgs = @(
    "-fflags", "nobuffer",
    "-flags", "low_delay",
    "-rtsp_transport", "tcp",
    "-window_title", "H题钢球实时画面 - 正在录像",
    $RtspUrl
)
$preview = Start-Process -FilePath $ffplay -ArgumentList $previewArgs -PassThru

$startInfo = [System.Diagnostics.ProcessStartInfo]::new()
$startInfo.FileName = $ffmpeg
$startInfo.UseShellExecute = $false
$startInfo.RedirectStandardInput = $true
$startInfo.ArgumentList.Add("-hide_banner")
$startInfo.ArgumentList.Add("-loglevel")
$startInfo.ArgumentList.Add("warning")
$startInfo.ArgumentList.Add("-rtsp_transport")
$startInfo.ArgumentList.Add("tcp")
$startInfo.ArgumentList.Add("-i")
$startInfo.ArgumentList.Add($RtspUrl)
$startInfo.ArgumentList.Add("-map")
$startInfo.ArgumentList.Add("0:v:0")
$startInfo.ArgumentList.Add("-c")
$startInfo.ArgumentList.Add("copy")
$startInfo.ArgumentList.Add("-f")
$startInfo.ArgumentList.Add("mpegts")
$startInfo.ArgumentList.Add("-y")
$startInfo.ArgumentList.Add($output)

$recorder = [System.Diagnostics.Process]::new()
$recorder.StartInfo = $startInfo
[void]$recorder.Start()

Write-Host "● REC 已开始。正式测试结束后回到本窗口按 Enter。" -ForegroundColor Red
[void](Read-Host)

if (-not $recorder.HasExited) {
    $recorder.StandardInput.WriteLine("q")
    if (-not $recorder.WaitForExit(5000)) {
        $recorder.Kill()
        throw "ffmpeg 未能正常结束，录像可能不完整。"
    }
}
if (-not $preview.HasExited) {
    $preview.CloseMainWindow() | Out-Null
    if (-not $preview.WaitForExit(1500)) {
        $preview.Kill()
    }
}

if (-not (Test-Path -LiteralPath $output) -or (Get-Item -LiteralPath $output).Length -eq 0) {
    throw "录像文件为空，请检查 MaixCAM2 RTSP。"
}

$probe = & $ffprobe -v error -show_entries "format=duration,size" -of "default=noprint_wrappers=1" $output
Write-Host "录像已保存并通过解码检查：" -ForegroundColor Green
Write-Host $probe
Write-Host $output -ForegroundColor Green

$answer = Read-Host "现在回放吗？输入 R 回放，其他键退出"
if ($answer -match '^[Rr]$') {
    Start-Process -FilePath $ffplay -ArgumentList @("-window_title", "H题录像回放", $output) | Out-Null
}
