$ErrorActionPreference = 'Stop'
$compiler = Join-Path $env:WINDIR 'Microsoft.NET/Framework64/v4.0.30319/csc.exe'
$wpf = Join-Path $env:WINDIR 'Microsoft.NET/Framework64/v4.0.30319/WPF'
$args = @('/nologo','/target:winexe','/platform:x64','/optimize+','/codepage:65001',('/out:'+(Join-Path $PSScriptRoot 'build/Sonic Java Collection.exe')),
    ('/win32icon:'+(Join-Path $PSScriptRoot 'assets/collection.ico')),('/reference:'+(Join-Path $wpf 'PresentationFramework.dll')),('/reference:'+(Join-Path $wpf 'PresentationCore.dll')),
    ('/reference:'+(Join-Path $wpf 'WindowsBase.dll')),'/reference:System.IO.Compression.dll','/reference:System.Xaml.dll','/reference:System.Drawing.dll','/reference:System.Web.Extensions.dll',
    (Join-Path $PSScriptRoot 'Launcher.cs'),(Join-Path $PSScriptRoot 'GameData.cs'))
& $compiler @args
if($LASTEXITCODE -ne 0){throw 'Launcher compilation failed.'}
Write-Output 'Built Sonic Java Collection.exe'
