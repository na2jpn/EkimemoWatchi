param(
  [string]$Codes = "",
  [string]$Output = "",
  [switch]$All
)
$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Speech
$root = Split-Path $PSScriptRoot -Parent
if (-not $Output) { $Output = Join-Path $root "sdcard\ekimemo\audio" }
New-Item -ItemType Directory -Force -Path $Output | Out-Null
$synth = New-Object System.Speech.Synthesis.SpeechSynthesizer
$voices = @($synth.GetInstalledVoices() | Where-Object { $_.Enabled -and $_.VoiceInfo.Culture.Name -eq "ja-JP" })
if ($voices.Count -eq 0) { throw "日本語のSAPI音声がありません。Windowsの日本語音声を追加してください。" }
$synth.SelectVoice($voices[0].VoiceInfo.Name)
$synth.Volume = 80
$synth.Rate = 0
$format = New-Object System.Speech.AudioFormat.SpeechAudioFormatInfo(22050, [System.Speech.AudioFormat.AudioBitsPerSample]::Sixteen, [System.Speech.AudioFormat.AudioChannel]::Mono)
$rows = @(Import-Csv -Encoding UTF8 (Join-Path $root "sdcard\ekimemo\stations.csv"))
if (-not $All) {
  if (-not $Codes) { throw "-Codes 2100216,2100217 のように駅コードを指定。全駅は -All（長時間かかります）。" }
  $selected = @($Codes.Split(',') | ForEach-Object { $_.Trim() })
  $rows = @($rows | Where-Object { $selected -contains $_.code })
  $found = @($rows | ForEach-Object { $_.code })
  $missing = @($selected | Where-Object { $found -notcontains $_ })
  if ($missing.Count) { throw ("存在しない駅コード: " + ($missing -join ',')) }
}
try {
  foreach ($row in $rows) {
    $target = Join-Path $Output ($row.code + ".wav")
    if (Test-Path $target) { Write-Host ("既存: " + $row.name); continue }
    $synth.SetOutputToWaveFile($target, $format)
    $reading = $row.kana
    if (-not $reading) { $reading = $row.name }
    $synth.Speak($reading + "えきのちかくです。")
    $synth.SetOutputToNull()
    Write-Host ($row.code + " " + $row.name)
  }
} finally { $synth.Dispose() }
