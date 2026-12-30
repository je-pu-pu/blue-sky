# 遊ぶ用の写しを作って、そこで起動する。遊んでいる間も、元の場所でのビルド・素材の作り直し・自動の確認を進められる
#   pwsh tools/play/play.ps1                                          追いかけっこ（100m）を Debug 版で
#   pwsh tools/play/play.ps1 -Configuration Release -Scene title      版と、始めるシーンを選ぶ
#   pwsh tools/play/play.ps1 -Background                              このスクリプト自体の確かめ用（前面に出さず、音も出さない）
#   pwsh tools/play/play.ps1 -Volume 10                               今回だけ音量を 10% にする（いつもの設定は変えない）
# 写しの場所 : source\.build\play\<版>（git の管理外）。セーブは元の save を、そのまま使う
param( [ValidateSet( "Debug", "Release" )] [string]$Configuration = "Debug", [string]$Scene = "enemy_ai_test_chase_large", [string]$Stage = "", [string]$Style = "", [int]$Volume = -1, [switch]$Background )

$source = [IO.Path]::GetFullPath( "$PSScriptRoot\..\..\source" )
$build = "$source\.build\x64\$Configuration"
$play = "$source\.build\play\$Configuration"

if ( Get-Process "blue-sky-exe*" -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "$source\.build\play\*" } ) { "もう遊んでいる窓があります。閉じてから、もう一度起動してください"; exit 1 }
if ( -not ( Test-Path "$build\blue-sky-exe.exe" ) ) { "$Configuration 版の exe がありません。先にビルドしてください"; exit 1 }

New-Item -ItemType Directory -Force $play, "$play\log" | Out-Null
robocopy $build $play blue-sky-exe.exe blue-sky-exe.pdb *.dll /NJH /NJS /NDL /NFL /NP | Out-Null
robocopy "$source\media" "$play\media" /MIR /MT:8 /NJH /NJS /NDL /NFL /NP | Out-Null    # 2 回目からは、変わった物だけ
if ( $LASTEXITCODE -ge 8 ) { "素材の写しに失敗しました（robocopy $LASTEXITCODE）"; exit 1 }
foreach ( $f in "blue-sky.config", "settings.config", "imgui.ini" ) { if ( ( Test-Path "$source\$f" ) -and -not ( Test-Path "$play\$f" ) ) { Copy-Item "$source\$f" $play } }
if ( -not ( Test-Path "$play\save" ) ) { New-Item -ItemType Junction -Path "$play\save" -Target "$source\save" | Out-Null }

Get-ChildItem Env:BLUE_SKY_* | Remove-Item
$env:BLUE_SKY_LAB_DIRECTORY = "$source\media\lab"    # 表現の実験室は、写しでなく元のファイルを見張る（保存すると、すぐ反映される）
$env:BLUE_SKY_DEBUG_D3D = "off"    # 遊ぶときは、Direct3D の検査機能を切る（Debug 版が速くなる）
if ( $Scene ) { $env:BLUE_SKY_START_SCENE = $Scene }
if ( $Stage ) { $env:BLUE_SKY_START_STAGE = $Stage }
if ( $Style ) { $env:BLUE_SKY_STYLE = $Style }
if ( $Background ) { $env:BLUE_SKY_BACKGROUND = "1" }
if ( $Volume -ge 0 )
{
	# いつもの設定を写し、音量だけを替えた物を読ませる（遊んでいる間に変えた設定も、写しの方に残る）
	$usual = "$env:LOCALAPPDATA\blue-sky\settings.config"
	$lines = @( if ( Test-Path $usual ) { Get-Content $usual | Where-Object { $_ -notlike "audio.volume *" } } )
	New-Item -ItemType Directory -Force "$play\settings" | Out-Null
	$volume_line = "audio.volume " + ( $Volume / 100 ).ToString( [cultureinfo]::InvariantCulture )
	[IO.File]::WriteAllLines( "$play\settings\settings.config", [string[]]( @( $volume_line ) + $lines ) )
	$env:BLUE_SKY_SETTINGS_DIR = "$play\settings"
}
$game = Start-Process "$play\blue-sky-exe.exe" -WorkingDirectory $play -PassThru
Get-ChildItem Env:BLUE_SKY_* | Remove-Item
"起動しました（$Configuration 版・PID $($game.Id)）。写しの場所 : $play"
