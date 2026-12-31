using System;
using System.IO;
using System.IO.Compression;
using System.Reflection;
using System.Diagnostics;
using System.Threading.Tasks;
using System.Security.Cryptography;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Animation;
using System.Windows.Media.Imaging;
using System.Windows.Threading;
using System.Windows.Markup;
using System.Collections.Generic;
using System.Web.Script.Serialization;
[assembly:AssemblyCompany("MrUnemployed")]
[assembly:AssemblyProduct("Sonic Java Collection")]
[assembly:AssemblyTitle("Sonic Java Collection")]
class Setup{
 const string name="Sonic Java Collection",exe=name+".exe";
 METHODS
 Window w;
 bool busy;
 string file;
 T F<T>(string key) where T:class{return (T)w.FindName(key);}
 static Stream Resource(string n){return Assembly.GetExecutingAssembly().GetManifestResourceStream(n);}
 public class Game{public string id{get;set;}public string title{get;set;}}
 Game[] games;
 List<BitmapSource> banners=new List<BitmapSource>();
 DispatcherTimer timer=new DispatcherTimer();
 int current=-1;
 static BitmapSource Read(ZipArchive z,string n){
  using(var src=(z.GetEntry("assets/"+n)??z.GetEntry("assets/collection.ico")).Open())using(var s=new MemoryStream()){src.CopyTo(s);s.Position=0;
   var b=new BitmapImage();b.BeginInit();b.CacheOption=BitmapCacheOption.OnLoad;b.StreamSource=s;b.EndInit();b.Freeze();return b;
  }
 }
 void Select(int i){
  var tiles=F<UniformGridProxy>("Strip").Children;
  if(current>=0)((Button)tiles[current]).BorderBrush=Brushes.Transparent;
  current=i;((Button)tiles[i]).BorderBrush=Brushes.Gold;
  F<TextBlock>("Number").Text=(i+1).ToString("00")+"  /  "+games.Length;
  F<TextBlock>("Game").Text=games[i].title;
  var art=F<Image>("Art");var old=F<Image>("Old");old.Source=art.Source;art.Source=banners[i];
  if(old.Source!=null&&SystemParameters.ClientAreaAnimation)art.BeginAnimation(UIElement.OpacityProperty,new DoubleAnimation(0,1,TimeSpan.FromMilliseconds(330)));
 }
 void Start(){
  using(var xml=Resource("Wizard.xaml"))w=(Window)XamlReader.Load(xml);
  double scale=Math.Min(1,Math.Min(SystemParameters.WorkArea.Width/920,SystemParameters.WorkArea.Height/592));
  w.Width=920*scale;w.Height=592*scale;
  w.Icon=BitmapFrame.Create(new Uri(Assembly.GetExecutingAssembly().Location,UriKind.Absolute));
  F<Image>("Ring").Source=w.Icon;
  using(var input=Resource("payload.zip"))using(var z=new ZipArchive(input,ZipArchiveMode.Read)){
   using(var r=new StreamReader(z.GetEntry("catalog.json").Open()))games=new JavaScriptSerializer().Deserialize<Game[]>(r.ReadToEnd());
   string[] order={"allstars","golf","hopping","jump","jump2","kart","runners","shadow","tennis","unleashed"};
   var sheets=new[]{Read(z,"hero0.png"),Read(z,"hero5.png")};
   for(int i=0;i<games.Length;i++){
    int pos=i;var g=games[i];int j=Array.IndexOf(order,g.id);
    if(j<0)banners.Add(Read(z,g.id+"-hero.png"));else{
     var b=sheets[j/5];int h=b.PixelHeight/5;
     banners.Add(new CroppedBitmap(b,new Int32Rect(0,j%5*h+3,b.PixelWidth,h-6)));
    }
    var icon=new Image{Source=Read(z,g.id+"-app.png"),Width=44,Height=44};
    RenderOptions.SetBitmapScalingMode(icon,BitmapScalingMode.HighQuality);
    var tile=new Button{Content=icon,Padding=new Thickness(1),Margin=new Thickness(2),ToolTip=g.title};
    System.Windows.Automation.AutomationProperties.SetName(tile,g.title);
    tile.Click+=delegate{timer.Stop();Select(pos);};F<UniformGridProxy>("Strip").Children.Add(tile);
   }
  }
  Select(0);timer.Interval=TimeSpan.FromSeconds(4);timer.Tick+=delegate{Select((current+1)%games.Length);};
  if(SystemParameters.ClientAreaAnimation)timer.Start();
  F<Grid>("Bar").MouseLeftButtonDown+=(s,e)=>{if(e.LeftButton==System.Windows.Input.MouseButtonState.Pressed)w.DragMove();};
  F<Button>("Mini").Click+=delegate{w.WindowState=WindowState.Minimized;};
  F<Button>("Quit").Click+=delegate{w.Close();};w.Closing+=(s,e)=>e.Cancel=busy;
  var folder=F<TextBox>("Folder");folder.Text=@"C:\Games\"+name;
  F<Button>("Browse").Click+=delegate{
   using(var d=new System.Windows.Forms.FolderBrowserDialog{Description="Choose a location for "+name}){
    if(d.ShowDialog()==System.Windows.Forms.DialogResult.OK)
     folder.Text=String.Equals(Path.GetFileName(d.SelectedPath),name,StringComparison.OrdinalIgnoreCase)?d.SelectedPath:Path.Combine(d.SelectedPath,name);
   }
  };
  F<Button>("Go").Click+=delegate{Run();};
 }
 async void Run(){
  if(busy)return;
  if(file!=null){
   try{Process.Start(new ProcessStartInfo(file){WorkingDirectory=Path.GetDirectoryName(file)});w.Close();}catch(Exception ex){MessageBox.Show(w,ex.Message,name);}return;
  }
  busy=true;var go=F<Button>("Go");var opt=F<StackPanel>("Options");var p=F<StackPanel>("Progress");
  var status=F<TextBlock>("Status");var meter=F<ProgressBar>("Meter");
  opt.Visibility=go.Visibility=Visibility.Collapsed;p.Visibility=Visibility.Visible;
  F<Button>("Quit").IsEnabled=false;meter.Value=0;status.Text="Installing…";
  string path=F<TextBox>("Folder").Text.Trim();
  try{
   file=await Task.Run(()=>Install(path,v=>w.Dispatcher.Invoke(new Action(()=>{meter.Value=v;status.Text="Installing   "+v+"%";}))));
   status.Text="Ready to play";F<TextBlock>("Location").Text=Path.GetDirectoryName(file);go.Content="Launch     →";
   try{
    if(F<CheckBox>("Desk").IsChecked==true)Link(Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory),file);
    if(F<CheckBox>("Menu").IsChecked==true)Link(Environment.GetFolderPath(Environment.SpecialFolder.Programs),file);
   }catch(Exception e){MessageBox.Show(w,"Shortcut creation failed. "+e.Message,name);}
  }catch(Exception e){p.Visibility=Visibility.Collapsed;opt.Visibility=Visibility.Visible;MessageBox.Show(w,e.Message+"\nChoose an empty folder where you can save files.",name);}
  finally{busy=false;go.Visibility=Visibility.Visible;F<Button>("Quit").IsEnabled=true;}
 }
 [STAThread]static int Main(string[] args){
  try{
   if(args.Length==2&&args[0]=="--extract"){Install(args[1],v=>{});return 0;}
   var app=new Application();var setup=new Setup();setup.Start();
   if(args.Length==2&&args[0]=="--preview"){
    var window=setup.w;window.Show();window.UpdateLayout();
    var b=new RenderTargetBitmap(920,592,96,96,PixelFormats.Pbgra32);b.Render(window.Content as Visual);
    var png=new PngBitmapEncoder();png.Frames.Add(BitmapFrame.Create(b));using(var f=File.Create(args[1]))png.Save(f);
    window.Close();return 0;
   }
   return app.Run(setup.w);
  }catch(Exception e){if(args.Length==0)MessageBox.Show(e.Message,name);else Console.Error.WriteLine(e);return 2;}
 }
}

