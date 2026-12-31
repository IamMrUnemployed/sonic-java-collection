$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$compiler="$env:windir/Microsoft.NET/Framework64/v4.0.30319/csc.exe"
$wpf="$env:windir/Microsoft.NET/Framework64/v4.0.30319/WPF"
$old=Get-Content setup20.cs -Raw
$methods=$old.Substring($old.IndexOf(' static string Install'),$old.IndexOf(' void Place(')-$old.IndexOf(' static string Install'))
$src=(Get-Content Wizard.cs -Raw -Encoding utf8).Replace(' METHODS',$methods).Replace('UniformGridProxy','System.Windows.Controls.Primitives.UniformGrid').Replace('BitmapFrame.Create(new Uri(Assembly.GetExecutingAssembly().Location,UriKind.Absolute))','System.Windows.Interop.Imaging.CreateBitmapSourceFromHIcon(System.Drawing.Icon.ExtractAssociatedIcon(Assembly.GetExecutingAssembly().Location).Handle,Int32Rect.Empty,BitmapSizeOptions.FromEmptyOptions())')
foreach($m in 'Complete','Import'){
 $zip="build/Sonic-Java-Collection-$m-Windows-x64.zip"
 if(!(Test-Path $zip)){continue}
 $src.Replace('HASHVALUE',(Get-FileHash $zip).Hash)|Set-Content compile.cs -Encoding utf8
 & $compiler /nologo /target:winexe /platform:x64 /optimize+ /codepage:65001 "/out:build/Sonic-Java-Collection-$m-Setup.exe" /win32icon:assets/collection.ico "/reference:$wpf/PresentationFramework.dll" "/reference:$wpf/PresentationCore.dll" "/reference:$wpf/WindowsBase.dll" /reference:System.IO.Compression.dll /reference:System.Xaml.dll /reference:System.Drawing.dll /reference:System.Web.Extensions.dll /reference:System.Windows.Forms.dll /reference:Microsoft.CSharp.dll "/resource:$zip,payload.zip" /resource:Wizard.xaml,Wizard.xaml compile.cs
 if($LASTEXITCODE){throw 'compile'}
}
