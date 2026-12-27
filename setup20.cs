using System;
using System.IO;
using System.IO.Compression;
using System.Reflection;
using System.Diagnostics;
using System.Drawing;
using System.Windows.Forms;
using System.Threading.Tasks;
using System.Security.Cryptography;
using System.Runtime.InteropServices;
class Setup:Form {
 const string edition="EDITION", exe="Sonic Java Collection.exe", name="Sonic Java Collection - "+edition;
 TextBox path=new TextBox();
 CheckBox desktop=new CheckBox(),menu=new CheckBox(),play=new CheckBox();
 Button go=new Button(),browse=new Button();
 ProgressBar bar=new ProgressBar();
 Label status=new Label();
 bool busy;
 static string Install(string path,Action<int> update){
  var dir=Path.GetFullPath(path.Trim());
  if(!Path.IsPathRooted(path)||String.IsNullOrEmpty(Path.GetFileName(dir)))throw new IOException("Choose a new installation folder.");
  if(Directory.Exists(dir)&&Directory.GetFileSystemEntries(dir).Length!=0)throw new IOException("Choose an empty folder to keep your existing games and saves intact.");
  var parent=Directory.CreateDirectory(Path.GetDirectoryName(dir));
  var stage=Path.Combine(parent.FullName,"SJC-Setup-"+Guid.NewGuid().ToString("N"));
  Directory.CreateDirectory(stage);
  try{
   using(var input=Assembly.GetExecutingAssembly().GetManifestResourceStream("payload.zip")){
    using(var sha=SHA256.Create())if(BitConverter.ToString(sha.ComputeHash(input)).Replace("-","")!="HASHVALUE")throw new InvalidDataException("The setup file is damaged.");
    input.Position=0;
    using(var zip=new ZipArchive(input,ZipArchiveMode.Read)){
     int done=0,last=-1;
     foreach(var item in zip.Entries){
      string f=Path.GetFullPath(Path.Combine(stage,item.FullName));
      if(!f.StartsWith(stage+Path.DirectorySeparatorChar,StringComparison.OrdinalIgnoreCase))throw new InvalidDataException();
      Directory.CreateDirectory(Path.GetDirectoryName(f));
      using(var src=item.Open())using(var target=File.Create(f)){src.CopyTo(target);if(target.Length!=item.Length)throw new InvalidDataException();}
      int progress=++done*100/zip.Entries.Count;if(progress!=last){update(progress);last=progress;}
     }
    }
   }
   if(!File.Exists(Path.Combine(stage,exe)))throw new InvalidDataException();
   if(Directory.Exists(dir))Directory.Delete(dir,false);
   Directory.Move(stage,dir);return Path.Combine(dir,exe);
  }finally{if(Directory.Exists(stage))Directory.Delete(stage,true);}
 }
 static void Link(string folder,string file){
  Directory.CreateDirectory(folder);
  string n=Path.Combine(folder,name+".lnk");
  for(int i=2;File.Exists(n);i++)n=Path.Combine(folder,name+" ("+i+").lnk");
  dynamic shell=Activator.CreateInstance(Type.GetTypeFromProgID("WScript.Shell"));
  dynamic link=shell.CreateShortcut(n);link.TargetPath=file;link.WorkingDirectory=Path.GetDirectoryName(file);link.IconLocation=file+",0";link.Save();
 }
 void Place(Control c,string t,int x,int y,int w,int h){c.Text=t;c.SetBounds(x,y,w,h);Controls.Add(c);}
 public Setup(){
  Text=name+" Setup";Font=new Font("Segoe UI",10);AutoScaleMode=AutoScaleMode.Dpi;ClientSize=new Size(616,388);
  Icon=Icon.ExtractAssociatedIcon(Application.ExecutablePath);BackColor=Color.White;StartPosition=FormStartPosition.CenterScreen;
  FormBorderStyle=FormBorderStyle.FixedDialog;MaximizeBox=false;
  var header=new Label{BackColor=Color.FromArgb(15,31,68),ForeColor=Color.White,Font=new Font("Segoe UI",19,FontStyle.Bold),TextAlign=ContentAlignment.MiddleLeft};
  Place(header,"   Sonic Java Collection     /     "+edition,0,0,616,72);
  Place(new Label(),edition=="Complete"?"All 15 games included. No Java installation or game files required.":"Import your original JAR once for each game. No Java installation needed.",24,88,584,28);
  Place(new Label(),"Install location",24,127,550,23);
  Place(path,Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"Programs",name),24,155,461,29);
  Place(browse,"Browse...",492,152,100,30);
  browse.Click+=(s,e)=>{using(var f=new FolderBrowserDialog()){f.Description="Choose the parent folder for "+name;if(f.ShowDialog()==DialogResult.OK)path.Text=Path.Combine(f.SelectedPath,name);}};
  Place(desktop,"Desktop shortcut",24,201,260,24);Place(menu,"Start menu shortcut",303,201,272,24);menu.Checked=true;
  Place(play,"Open the collection after installation",24,236,488,26);play.Checked=true;
  Place(bar,"",24,277,568,10);Place(status,"Windows x64   /   Offline setup",24,312,407,64);
  Place(go,"Install",450,307,142,44);go.BackColor=Color.FromArgb(19,81,183);go.ForeColor=Color.White;go.FlatStyle=FlatStyle.Flat;
  go.Click+=Run;AcceptButton=go;FormClosing+=(s,e)=>{if(busy)e.Cancel=true;};
 }
 async void Run(object sender,EventArgs args){
  string folder=path.Text.TrimEnd('\\','/');busy=true;go.Enabled=path.Enabled=browse.Enabled=desktop.Enabled=menu.Enabled=play.Enabled=false;
  status.Text="Installing game files and runtimes...";
  try{
   string file=await Task.Run(()=>Install(folder,n=>BeginInvoke(new Action(()=>bar.Value=n))));
   busy=false;
   try{
    if(desktop.Checked)Link(Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory),file);
    if(menu.Checked)Link(Environment.GetFolderPath(Environment.SpecialFolder.Programs),file);
    if(play.Checked)Process.Start(new ProcessStartInfo(file){WorkingDirectory=Path.GetDirectoryName(file),UseShellExecute=true});
   }catch(Exception x){MessageBox.Show("Installation finished. Open the collection from "+folder+Environment.NewLine+x.Message);}
   if(!play.Checked)MessageBox.Show("Installed to "+folder,name);
   Close();
  }catch(Exception x){busy=false;status.Text=x.Message;go.Enabled=path.Enabled=browse.Enabled=desktop.Enabled=menu.Enabled=play.Enabled=true;}
 }
 [DllImport("user32.dll")]static extern bool SetProcessDPIAware();
 [STAThread]static int Main(string[] a){
  if(a.Length==2&&a[0]=="--extract"){try{Install(a[1],n=>{});return 0;}catch{return 2;}}
  SetProcessDPIAware();Application.EnableVisualStyles();Application.Run(new Setup());return 0;
 }
}
