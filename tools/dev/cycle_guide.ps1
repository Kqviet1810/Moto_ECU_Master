# cycle_guide.ps1 - đọc từng bước của chu trình đo qua loa (tiếng Việt) và ghi mốc thời gian.
# Chạy cùng lúc với: node tools/dev/devlink.mjs trace --seconds 190 --show tx,rx,link
# Rồi phân tích:     py -X utf8 tools/dev/trace_cycle.py <vết>.jsonl <file mốc>
# Mốc ghi ra thư mục tạm (ngoài repo). Chỉ đọc loa + ghi file, không nói chuyện với xe.
param([string]$Marks = (Join-Path $env:TEMP 'cycle_marks.txt'), [int]$From = 0)
Add-Type -AssemblyName System.Speech
$s = New-Object System.Speech.Synthesis.SpeechSynthesizer
$s.SelectVoiceByHints('NotSet',[System.Speech.Synthesis.VoiceGender]::NotSet,0,[Globalization.CultureInfo]'en-US')
Set-Content -Path $Marks -Value 'start' -Encoding utf8
$t0 = (Get-Date).AddSeconds(-$From)   # -From: bắt đầu từ bước có mốc giây >= From
# (giây bắt đầu, mã bước, câu nói)
$steps = @(
  @(0,   'tat_may',   'one'),
  @(20,  'de_may',    'two'),
  @(45,  'cam_chung', 'three'),
  @(78,  'ga_25',     'four'),
  @(88,  'nha_1',     'five'),
  @(96,  'ga_50',     'six'),
  @(106, 'nha_2',     'seven'),
  @(114, 'ga_75',     'eight'),
  @(124, 'nha_3',     'nine'),
  @(132, 'gap_ga',    'ten'),
  @(148, 'cam_chung2','eleven'),
  @(160, 'tat_may2',  'twelve'),
  @(178, 'xong',      'finished')
)
foreach ($st in $steps) {
  if ($st[0] -lt $From) { continue }
  $wait = $st[0] - ((Get-Date) - $t0).TotalSeconds
  if ($wait -gt 0) { Start-Sleep -Milliseconds ([int]($wait * 1000)) }
  $ms = [int64]([DateTimeOffset]::UtcNow.ToUnixTimeMilliseconds())
  Add-Content -Path $Marks -Value ("{0}`t{1}`t{2}" -f $ms, $st[1], $st[2]) -Encoding utf8
  [console]::Beep(1000, 150)
  $s.Speak($st[2])
}
