Add-Type -AssemblyName System.Runtime.WindowsRuntime
[Windows.Storage.StorageFile,Windows.Storage,ContentType=WindowsRuntime] | Out-Null
[Windows.Storage.StorageFolder,Windows.Storage,ContentType=WindowsRuntime] | Out-Null
[Windows.Media.Transcoding.MediaTranscoder,Windows.Media,ContentType=WindowsRuntime] | Out-Null
[Windows.Media.MediaProperties.MediaEncodingProfile,Windows.Media,ContentType=WindowsRuntime] | Out-Null
function Await-Result($Operation,[Type]$ResultType) {
 $method=[System.WindowsRuntimeSystemExtensions].GetMethods() | Where-Object {$_.Name -eq 'AsTask' -and $_.IsGenericMethod -and $_.GetGenericArguments().Count -eq 1 -and $_.GetParameters().Count -eq 1 -and $_.GetParameters()[0].ParameterType.Name -eq 'IAsyncOperation`1'} | Select-Object -First 1
 $task=$method.MakeGenericMethod($ResultType).Invoke($null,@($Operation))
 $task.GetAwaiter().GetResult()
}
$src=Await-Result ([Windows.Storage.StorageFile]::GetFileFromPathAsync('C:\Users\21948\Downloads\QQ20261217-211723.mp4')) ([Windows.Storage.StorageFile])
$folder=Await-Result ([Windows.Storage.StorageFolder]::GetFolderFromPathAsync('D:\UE\Quad\SourceAssets\Audio')) ([Windows.Storage.StorageFolder])
$outFile=Await-Result ($folder.CreateFileAsync('TubeTransit.wav',[Windows.Storage.CreationCollisionOption]::ReplaceExisting)) ([Windows.Storage.StorageFile])
$profile=[Windows.Media.MediaProperties.MediaEncodingProfile]::CreateWav([Windows.Media.MediaProperties.AudioEncodingQuality]::High)
$transcoder=New-Object Windows.Media.Transcoding.MediaTranscoder
$ready=Await-Result ($transcoder.PrepareFileTranscodeAsync($src,$outFile,$profile)) ([Windows.Media.Transcoding.PrepareTranscodeResult,Windows.Media,ContentType=WindowsRuntime])
if (-not $ready.CanTranscode) {throw "Audio extraction failed: $($ready.FailureReason)"}
$method=[System.WindowsRuntimeSystemExtensions].GetMethods() | Where-Object {$_.Name -eq 'AsTask' -and $_.IsGenericMethod -and $_.GetGenericArguments().Count -eq 1 -and $_.GetParameters().Count -eq 1 -and $_.GetParameters()[0].ParameterType.Name -eq 'IAsyncActionWithProgress`1'} | Select-Object -First 1
$task=$method.MakeGenericMethod([double]).Invoke($null,@($ready.TranscodeAsync()))
$task.GetAwaiter().GetResult()
Get-Item -LiteralPath $outFile.Path | Select-Object Name,Length
