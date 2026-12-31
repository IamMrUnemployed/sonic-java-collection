using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.IO.Compression;
using System.Security.Cryptography;
using System.Windows.Shell;
using Microsoft.Win32;
using System.Runtime.InteropServices;
using System.Text;
using System.Web.Script.Serialization;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Markup;
using System.Windows.Media;
using System.Windows.Media.Animation;
using System.Windows.Media.Imaging;
using System.Windows.Threading;
using System.Xml;

[assembly:System.Reflection.AssemblyCompany("MrUnemployed")]
[assembly:System.Reflection.AssemblyProduct("Sonic Java Collection")]
public sealed class Game {
    public string id { get; set; }
    public string title { get; set; }
    public string executable { get; set; }
    public string genre { get; set; }
    public string tagline { get; set; }
}

public sealed class CollectionApp {
    static readonly string Root = AppDomain.CurrentDomain.BaseDirectory;
    Window window;
    List<Game> games;
    ListBox library;
    Dictionary<string, string> settings = new Dictionary<string,string>();
    Dictionary<string,Button> bindingButtons = new Dictionary<string,Button>();
    Dictionary<string,string> bindings = new Dictionary<string,string>();
    readonly string[] bindingIds = {"up","down","left","right","action","secondary","accept","back","attack","pause"};
    readonly string[] bindingNames = {"Move up","Move down","Move left","Move right","Action / jump","Secondary action","Confirm","Back","Attack (Unleashed)","Pause / back"};
    readonly string[] defaultKeys = {"W","S","A","D","Space","Left Shift","Return","E","F","Escape"};
    string capture;
    Process child;
    StreamWriter childLog;
    readonly object logLock = new object();
    DispatcherTimer padTimer;
    ushort previousButtons;
    int previousAxis;
    DateTime repeatAfter = DateTime.MinValue;
    string selectedId;
    bool importing;
    bool importMode { get { return File.Exists(Path.Combine(Root,"import-catalog.json")); } }
    Dictionary<string,ImportSpec> importSpecs;
    public sealed class ImportSpec {
        public string sha256 { get; set; }
        public string alternate { get; set; }
        public string file { get; set; }
        public Dictionary<string,string> entries { get; set; }
        public List<TextEdit> texts { get; set; }
        public CompanionFile companion { get; set; }
    }
    public sealed class TextEdit {
        public string game { get; set; }
        public string source { get; set; }
        public List<string> targets { get; set; }
        public object[] ops { get; set; }
    }
    public sealed class CompanionFile {
        public string extension { get; set; }
        public string sha256 { get; set; }
        public string target { get; set; }
        public int skip { get; set; }
    }
    bool Installed(Game g) {
        return File.Exists(Path.Combine(GamePath(g),g.executable)) &&
               (!importMode || File.Exists(Path.Combine(GamePath(g),".imported")));
    }
    static string Sha256(Stream stream) {
        using(var sha=SHA256.Create()) return BitConverter.ToString(sha.ComputeHash(stream)).Replace("-","").ToLowerInvariant();
    }
    static string Within(string root,string relative) {
        string full=Path.GetFullPath(Path.Combine(root,relative.Replace('/','\\')));
        if(!full.StartsWith(Path.GetFullPath(root).TrimEnd('\\')+"\\",StringComparison.OrdinalIgnoreCase))
            throw new InvalidDataException("Invalid installation path.");
        return full;
    }
    static void GolfData(ZipArchive jar,string target){
        Action<string,string> pack=(dest,names)=>{
            using(var output=new BinaryWriter(File.Create(Path.Combine(target,dest))))foreach(var name in names.Split(' ')){
                using(var input=jar.GetEntry(name+".gif").Open())
                using(var data=new MemoryStream()){
                    input.CopyTo(data);data.Position=0;
                    using(var bmp=new System.Drawing.Bitmap(data)){
                        var bits=bmp.LockBits(new System.Drawing.Rectangle(0,0,bmp.Width,bmp.Height),System.Drawing.Imaging.ImageLockMode.ReadOnly,System.Drawing.Imaging.PixelFormat.Format32bppArgb);
                        try{
                            byte[] bytes=new byte[bits.Stride*bmp.Height];Marshal.Copy(bits.Scan0,bytes,0,bytes.Length);
                            output.Write(bmp.Width);output.Write(bmp.Height);output.Write(bytes);
                        }finally{bmp.UnlockBits(bits);}
                    }
                }
            }
        };
        pack("sprites.dat","SS_Chara_SONIC SS_Chara_TAILS SS_Chara_NACKLES SS_Chara_AMY title_logo sonic 160x160 SG_a00 SG_a01");
        pack("hud.dat","SG_temp1 SG_temp2 SG_temp3 SG_a02 touch/shot_ring touch/shot_moji touch/shot_kouka result_item menu_chara touch/arr_l touch/arr_r 96x96");
        string[] holes;
        using(var r=new StreamReader(jar.GetEntry("course1/hole.txt").Open()))holes=r.ReadToEnd().Split(new[]{"HOLE"},StringSplitOptions.None);
        string course=Path.Combine(target,"2D.dat");
        using(var output=new BinaryWriter(File.Create(course)))for(int i=1;i<=9;i++){
            Func<string,string> read=k=>System.Text.RegularExpressions.Regex.Match(holes[i],k+"=([-0-9,]+)").Groups[1].Value;
            foreach(var k in new[]{"PAR","TEE_X","TEE_Z","CUP_X","CUP_Z","TREE_NUM"})output.Write(int.Parse(read(k)));
            var xs=read("TREE_X").Split(',');var zs=read("TREE_Z").Split(',');
            for(int j=0;j<int.Parse(read("TREE_NUM"));j++){output.Write(int.Parse(xs[j]));output.Write(int.Parse(zs[j]));}
            using(var f=jar.GetEntry("course1/hole"+i.ToString("00")+".bin").Open())
            using(var mem=new MemoryStream()){
                f.CopyTo(mem);byte[] a=mem.ToArray();int border=a[0],size=300-2*border;
                var terrain=Enumerable.Repeat((byte)6,90000).ToArray();var height=Enumerable.Repeat((byte)156,90000).ToArray();
                for(int j=0;j<size*size;j++){
                    int t=(border+j/size)*300+border+j%size;
                    terrain[t]=(byte)((a[4+j/2]>>(j%2==0?3:0))&7);
                    height[t]=a[4+size*size/2+j];
                }
                output.Write(terrain);output.Write(height);
            }
        }
        File.Copy(course,Path.Combine(target,"3D.dat"));
    }

    static void WriteTexts(TextEdit edit,byte[] source,string folder) {
        byte[] text=GameData.Rebuild(source,edit.ops);
        foreach(string name in edit.targets) {
            string path=Within(folder,name);
            Directory.CreateDirectory(Path.GetDirectoryName(path));
            File.WriteAllBytes(path,text);
        }
    }
    // Jump 2 only shipped in Portuguese and Spanish; its English text comes from the player's own Sonic Jump.
    void ShareTexts() {
        foreach(Game g in games.Where(Installed))
            foreach(TextEdit edit in (importSpecs[g.id].texts??new List<TextEdit>()).Where(t=>t.game!=null)) {
                string source=Path.Combine(Root,"games",edit.game,edit.source);
                if(File.Exists(source))WriteTexts(edit,File.ReadAllBytes(source),GamePath(g));
            }
    }
    static bool Matches(CompanionFile want,string path) {
        using(var file=File.OpenRead(path))return Sha256(file)==want.sha256;
    }
    string FindCompanion(Game g,string jar) {
        CompanionFile want=importSpecs[g.id].companion;
        if(want==null)return null;
        foreach(string path in Directory.GetFiles(Path.GetDirectoryName(Path.GetFullPath(jar)),"*"+want.extension))
            if(Matches(want,path))return path;
        var dialog=new OpenFileDialog{Title="Choose the "+want.extension+" file that belongs to "+g.title,Filter="Game data (*"+want.extension+")|*"+want.extension,CheckFileExists=true};
        if(dialog.ShowDialog(window)!=true)throw new InvalidDataException(g.title+" also needs its "+want.extension+" file.");
        if(!Matches(want,dialog.FileName))throw new InvalidDataException("This is not the supported "+want.extension+" file of "+g.title+".");
        return dialog.FileName;
    }

    void InstallGame(Game g,string jar,string companion) {
        ImportSpec spec=importSpecs[g.id];
        using(var file=File.OpenRead(jar)) {
            string actual=Sha256(file);
            if(actual!=spec.sha256&&actual!=spec.alternate) {
                var match=importSpecs.FirstOrDefault(x=>x.Value.sha256==actual||x.Value.alternate==actual);
                if(match.Key!=null) throw new InvalidDataException("This file is for "+games.First(x=>x.id==match.Key).title+". Select the proper game in the library.");
                throw new InvalidDataException("This is not the supported original version of "+g.title+". Expected "+spec.file+". Other editions or modified JARs are not supported.");
            }
            file.Position=0;
            Directory.CreateDirectory(Path.Combine(Root,"games"));
            string target=GamePath(g);
            string stage=target+".import-"+Guid.NewGuid().ToString("N");
            Directory.CreateDirectory(stage);
            try {
                using(var archive=new ZipArchive(file,ZipArchiveMode.Read,true)) {
                    if(g.id=="golfdx")GolfData(archive,stage);
                    GameData.Convert(g.id,archive,stage,Path.Combine(Root,"installers",g.id));
                    foreach(TextEdit edit in (spec.texts??new List<TextEdit>()).Where(t=>t.game==null))
                        WriteTexts(edit,GameData.Read(archive,edit.source),stage);
                    foreach(var item in spec.entries) {
                        if(spec.texts!=null&&spec.texts.Any(t=>t.targets.Contains(item.Key)))continue;
                        var entry=archive.GetEntry(item.Value);
                        if(entry==null)throw new InvalidDataException("Missing resource "+item.Value);
                        string path=Within(stage,item.Key);
                        Directory.CreateDirectory(Path.GetDirectoryName(path));
                        using(var input=entry.Open())using(var output=File.Create(path))input.CopyTo(output);
                    }
                }
                if(companion!=null)File.WriteAllBytes(Within(stage,spec.companion.target),File.ReadAllBytes(companion).Skip(spec.companion.skip).ToArray());
                string runtime=Path.Combine(Root,"installers",g.id);
                foreach(string path in Directory.GetFiles(runtime,"*",SearchOption.AllDirectories)) {
                    string dest=Within(stage,path.Substring(runtime.Length+1));
                    Directory.CreateDirectory(Path.GetDirectoryName(dest));
                    File.Copy(path,dest,true);
                }
                if(!File.Exists(Path.Combine(stage,g.executable))||!File.Exists(Path.Combine(stage,"SDL3.dll")))
                    throw new InvalidDataException("The native runtime is incomplete.");
                File.WriteAllText(Path.Combine(stage,".imported"),actual);
                if(Directory.Exists(target)) {
                    if(Directory.EnumerateFileSystemEntries(target).Any())throw new IOException("The game folder already contains files. Move it aside before importing.");
                    Directory.Delete(target);
                }
                Directory.Move(stage,target);
            } finally {if(Directory.Exists(stage))Directory.Delete(stage,true);}
        }
    }
    void Import(Game g) {
        if(importing)return;
        var dialog=new OpenFileDialog{Title="Import "+g.title,Filter="Java game (*.jar)|*.jar",CheckFileExists=true,Multiselect=false};
        if(dialog.ShowDialog(window)!=true)return;
        importing=true;Find<Button>("Play").IsEnabled=false;
        try{
            InstallGame(g,dialog.FileName,FindCompanion(g,dialog.FileName));
            ShareTexts();
            RefreshSelection();SetStatus(g.id=="jump2"&&!File.Exists(Path.Combine(GamePath(g),"mods","lang.dat"))?"Ready to play. Import Sonic Jump too for English text.":"Ready to play.");
        }catch(Exception e){SetStatus(e.Message);}
        finally{importing=false;Find<Button>("Play").IsEnabled=child==null;}
    }

    [StructLayout(LayoutKind.Sequential)] struct Pad {
        public ushort buttons; public byte leftTrigger, rightTrigger;
        public short lx,ly,rx,ry;
    }
    [StructLayout(LayoutKind.Sequential)] struct PadState { public uint packet; public Pad gamepad; }
    [DllImport("xinput1_4.dll")] static extern uint XInputGetState(uint index, out PadState state);
    [DllImport("user32.dll")] static extern bool SetProcessDPIAware();

    T Find<T>(string name) where T : FrameworkElement { return (T)window.FindName(name); }
    string Value(string key, string fallback) { string v; return settings.TryGetValue(key,out v) ? v : fallback; }
    string GamePath(Game g) { return Path.Combine(Root,"games",g.id); }

    void LoadSettings() {
        settings.Clear();
        string path=Path.Combine(Root,"settings.ini");
        if(File.Exists(path)) foreach(string line in File.ReadAllLines(path)) {
            int eq=line.IndexOf('=');
            if(eq>0) settings[line.Substring(0,eq)]=line.Substring(eq+1);
        }
    }

    void SetCombo(string name,string value) {
        ComboBox box=Find<ComboBox>(name);
        box.SelectedItem=box.Items.Cast<ComboBoxItem>().FirstOrDefault(i=>(string)i.Tag==value) ?? box.Items[0];
    }
    string Combo(string name) { return (string)((ComboBoxItem)Find<ComboBox>(name).SelectedItem).Tag; }

    void RefreshSettings() {
        SetCombo("Resolution",Value("resolution","1280x720"));
        SetCombo("Presentation",Value("presentation","adaptive"));
        SetCombo("Filter",Value("filter","hd"));
        Find<CheckBox>("TitleStats").IsChecked=Value("title_stats","1")=="1";
        SetCombo("FrameRate",Value("frame_rate","display"));
        SetCombo("Speed",Value("speed","auto"));
        SetCombo("WindowMode",Value("fullscreen","1"));SetCombo("GolfLanguage",Value("golf_language","en"));
        for(int i=0;i<bindingIds.Length;i++) { bindings[bindingIds[i]]=Value(bindingIds[i],defaultKeys[i]); bindingButtons[bindingIds[i]].Content=bindings[bindingIds[i]].Replace("Return","Enter"); }
    }

    void SaveSettings() {
        settings["resolution"]=Combo("Resolution");
        settings["presentation"]=Combo("Presentation");
        settings["filter"]=Combo("Filter");
        settings["title_stats"]=Find<CheckBox>("TitleStats").IsChecked==true?"1":"0";
        settings["frame_rate"]=Combo("FrameRate");
        settings["speed"]=Combo("Speed");
        settings["fullscreen"]=Combo("WindowMode");settings["golf_language"]=Combo("GolfLanguage");
        CancelCapture();
        foreach(string id in bindingIds) settings[id]=bindings[id];
        try {
            string target=Path.Combine(Root,"settings.ini");
            string temp=target+".tmp";
            File.WriteAllLines(temp,settings.Select(k=>k.Key+"="+k.Value).ToArray());
            if(File.Exists(target)) File.Replace(temp,target,null); else File.Move(temp,target);
            Find<TextBlock>("SettingsMessage").Text="Saved. Display changes apply at next launch. Controls update on return.";
            RefreshSelection();
        } catch(Exception ex) { Find<TextBlock>("SettingsMessage").Text="Could not save settings. "+ex.Message; }
    }

    void CancelCapture() {
        if(capture!=null) bindingButtons[capture].Content=bindings[capture];
        capture=null;
    }

    void ShowSettings(bool show) {
        CancelCapture();
        Find<Grid>("LibraryView").Visibility=show?Visibility.Collapsed:Visibility.Visible;
        Find<ScrollViewer>("SettingsView").Visibility=show?Visibility.Visible:Visibility.Collapsed;
        Find<Button>("LibraryTab").Background=new SolidColorBrush((Color)ColorConverter.ConvertFromString(show?"#202A3B":"#244D8C"));
        Find<Button>("SettingsTab").Background=new SolidColorBrush((Color)ColorConverter.ConvertFromString(show?"#244D8C":"#202A3B"));
    }

    readonly Dictionary<string,BitmapSource> sheets=new Dictionary<string,BitmapSource>();
    ImageSource Artwork(string id, bool logo) {
        string[] order={"allstars","golf","hopping","jump","jump2","kart","runners","shadow","tennis","unleashed"};
        int index=Array.IndexOf(order,id);
        if(index<0)return Picture("assets/"+id+(logo?"-logo.png":"-hero.png"));
        string name="assets/"+(logo?"sheet":"hero")+(index<5?"0":"5")+".png";
        BitmapSource source;
        if(!sheets.TryGetValue(name,out source)){
            source=Picture(name) as BitmapSource;
            if(source==null)return Picture("assets/"+id+(logo?"-logo.png":"-hero.png"));
            sheets[name]=source;
        }
        int slot=index%5, w=source.PixelWidth,h=source.PixelHeight;
        Int32Rect box;
        if(logo) {
            int y=slot/2;
            box=new Int32Rect(slot%2*w/2,y*h/3+8,w/2,h/3-16);
        } else {
            int y=slot*h/5;
            box=new Int32Rect(0,y+3,w,h/5-6);
        }
        var crop=new CroppedBitmap(source,box);crop.Freeze();return crop;
    }
    ImageSource Picture(string relative) {
        string path=Path.Combine(Root,relative);
        if(!File.Exists(path)) return null;
        try {
            BitmapImage image=new BitmapImage(); image.BeginInit(); image.CacheOption=BitmapCacheOption.OnLoad;
            image.UriSource=new Uri(path); image.EndInit(); image.Freeze(); return image;
        } catch { return null; }
    }

    static readonly Dictionary<string,string> colors=new Dictionary<string,string> {
{"unleashed","#357FE5"}, {"runners","#0C9F8C"}, {"jump","#3867DF"}, {"jump2","#9A4DCC"}, {"allstars","#CB492E"}, {"kart","#BC7419"}, {"tennis","#438C38"}, {"golf","#008584"}, {"hopping","#629127"}, {"golfdx","#00745A"},{"advance","#1263CE"},{"olympic","#E75418"},{"hopping2","#396F28"},{"cricket","#B32718"},{"shadow","#A63253"}};
    Color Accent(Game g) { return (Color)ColorConverter.ConvertFromString(colors[g.id]); }
    Image GameIcon(Game g,int size) {
        return new Image{Source=Picture("assets/"+g.id+"-app.png"),Width=size,Height=size,Stretch=Stretch.Uniform};
    }
    void GuideRow(Grid grid,string action,string key,string pad,bool heading=false) {
        int row=grid.RowDefinitions.Count;
        grid.RowDefinitions.Add(new RowDefinition{Height=GridLength.Auto});
        string[] cells={action,key,pad};
        for(int i=0;i<cells.Length;i++) {
            var text=new TextBlock{Text=cells[i],FontSize=heading?11:13,FontWeight=heading||i==0?FontWeights.SemiBold:FontWeights.Normal,
                Foreground=heading?Brushes.LightSteelBlue:Brushes.White,Margin=new Thickness(12,6,6,6)};
            FrameworkElement cell=text;
            if(!heading && i>0) {
                text.Margin=new Thickness(7,2,7,2);
                cell=new Border{Child=text,CornerRadius=new CornerRadius(3),Margin=new Thickness(12,3,4,3),
                    HorizontalAlignment=HorizontalAlignment.Left,BorderThickness=new Thickness(1),
                    BorderBrush=new SolidColorBrush(Color.FromRgb(66,80,103)),Background=new SolidColorBrush(Color.FromRgb(33,43,60))};
            }
            Grid.SetRow(cell,row); Grid.SetColumn(cell,i);grid.Children.Add(cell);
        }
    }
    void DrawGuide(Game g) {
        Find<StackPanel>("Guide").Visibility=Visibility.Visible;
        Grid grid=Find<Grid>("GuideRows");grid.Children.Clear();grid.RowDefinitions.Clear();
        GuideRow(grid,"ACTION","KEYBOARD","CONTROLLER",true);
        string horizontal=Value("left","A")+" / "+Value("right","D")+" or ← / →";
        string vertical=Value("up","W")+" / "+Value("down","S")+" or ↑ / ↓";
        string move=Value("up","W")+" / "+Value("left","A")+" / "+Value("down","S")+" / "+Value("right","D")+" or arrows";
        string fire=Value("action","Space"), secondary=Value("secondary","X");
        const string directions="D-pad / left stick",south="A / Cross",west="X / Square";
        switch(g.id) {
            case "allstars":
                GuideRow(grid,"Steer",horizontal,directions);GuideRow(grid,"Boost",Value("up","W")+" or ↑","D-pad / stick up");
                GuideRow(grid,"Brake",Value("down","S")+" or ↓","D-pad / stick down");GuideRow(grid,"Use item",fire,south);GuideRow(grid,"Jump",secondary,west);break;
            case "unleashed":
                GuideRow(grid,"Move",move,directions);GuideRow(grid,"Jump",fire,south);GuideRow(grid,"Boost",secondary,west);GuideRow(grid,"Attack",Value("attack","C"),"Y / Triangle");break;
            case "runners":
                GuideRow(grid,"Jump / confirm",fire,south);GuideRow(grid,"Choose level",horizontal,directions);GuideRow(grid,"Retry",fire,south);break;
            case "jump": case "jump2":
                GuideRow(grid,"Steer in air",horizontal,directions);GuideRow(grid,"Navigate menus",vertical,directions);break;
            case "kart": GuideRow(grid,"Steer",horizontal,directions);GuideRow(grid,"Navigate / drive",vertical,directions);GuideRow(grid,"Action / confirm",fire,south);break;
            case "tennis": GuideRow(grid,"Move on court",move,directions);GuideRow(grid,"Serve / return",fire,south);break;
            case "golf": GuideRow(grid,"Aim / select",move,directions);GuideRow(grid,"Set swing",fire,south);break;
            case "golfdx": GuideRow(grid,"Aim / club",move,directions);GuideRow(grid,"Power / impact",fire,south);GuideRow(grid,"2D / 3D",secondary,west);break;
            case "advance": GuideRow(grid,"Move / select",move,directions);GuideRow(grid,"Jump",fire,south);break;
            case "cricket": GuideRow(grid,"Aim",move,directions);GuideRow(grid,"Play shot",fire,south);GuideRow(grid,"Star / hash",secondary+" / "+Value("attack","C"),"X / Y or Square / Triangle");break;
            case "olympic": GuideRow(grid,"Select / steer",move,directions);GuideRow(grid,"Event action",fire,south);break;
            case "hopping2": GuideRow(grid,"Move",move,directions);GuideRow(grid,"Volume in pause",horizontal,directions);GuideRow(grid,"Mute in pause",fire+" / M",south);break;
            case "shadow": GuideRow(grid,"Aim",move,directions);GuideRow(grid,"Fire",fire,south);break;
            case "hopping": GuideRow(grid,"Move",move,directions);GuideRow(grid,"Start / resume",Value("accept","Return").Replace("Return","Enter"),"LB / L1");break;
        }
        GuideRow(grid,"Confirm",Value("accept","Return").Replace("Return","Enter"),(g.id=="cricket"||g.id=="olympic")?"LB / L1":"A / Cross");
        GuideRow(grid,"Pause / back",Value("pause","Escape"),"Start / Options");
    }

    void FillLibrary(string filter) {
        library.Items.Clear();
        foreach(Game g in games.Where(g=>g.title.IndexOf(filter,StringComparison.OrdinalIgnoreCase)>=0 || g.genre.IndexOf(filter,StringComparison.OrdinalIgnoreCase)>=0)) {
            Grid row=new Grid(); row.ColumnDefinitions.Add(new ColumnDefinition{Width=new GridLength(38)}); row.ColumnDefinitions.Add(new ColumnDefinition());
            row.Children.Add(GameIcon(g,34));
            StackPanel words=new StackPanel{Margin=new Thickness(6,0,0,0)};
            words.Children.Add(new TextBlock{Text=g.title,FontSize=13,FontWeight=FontWeights.SemiBold,TextWrapping=TextWrapping.Wrap});
            words.Children.Add(new TextBlock{Text=g.genre,FontSize=11,Foreground=new SolidColorBrush(Color.FromRgb(174,192,219)),Margin=new Thickness(0,3,0,0)});
            Grid.SetColumn(words,1); row.Children.Add(words);
            ListBoxItem item=new ListBoxItem{Content=row,Tag=g,ToolTip=g.title};
            library.Items.Add(item);
            if(g.id==selectedId) library.SelectedItem=item;
        }
        if(library.SelectedIndex<0 && library.Items.Count>0) library.SelectedIndex=0;
        Find<TextBlock>("LibraryCount").Text=games.Count.ToString();
        Find<TextBlock>("Footer").Text=library.Items.Count+" of "+games.Count+" games";
    }

    Game Selected() { return library.SelectedItem==null?null:((ListBoxItem)library.SelectedItem).Tag as Game; }

    void RefreshSelection() {
        Game g=Selected(); if(g==null) {
            Find<TextBlock>("GameTitle").Text="No games found";
            Find<TextBlock>("Genre").Text="Try a game title or genre.";
            Find<Image>("HeroArt").Source=null;
            Find<ContentControl>("HeroIcon").Content=null;
            Find<StackPanel>("Guide").Visibility=Visibility.Collapsed;
            Find<StackPanel>("GameplayScreens").Visibility=Visibility.Collapsed;
            Find<Button>("Play").IsEnabled=false;
            Find<Button>("GameFolder").IsEnabled=false;
            SetStatus("Clear the search field to return to the library.");
            return;
        }
        Find<Button>("GameFolder").IsEnabled=true;
        selectedId=g.id;
        Find<TextBlock>("GameTitle").Text=g.title;
        Find<TextBlock>("Genre").Text=g.genre;
        Find<Image>("HeroArt").Source=Artwork(g.id,false);
        Color tint=Accent(g);
        Color ink=Color.FromRgb((byte)(tint.R/5),(byte)(tint.G/5),(byte)(tint.B/5));
        var shade=new LinearGradientBrush{StartPoint=new Point(0,0.8),EndPoint=new Point(1,0.22)};
        shade.GradientStops.Add(new GradientStop(ink,0));
        shade.GradientStops.Add(new GradientStop(Color.FromArgb(244,ink.R,ink.G,ink.B),0.30));
        shade.GradientStops.Add(new GradientStop(Color.FromArgb(8,ink.R,ink.G,ink.B),0.64));
        shade.GradientStops.Add(new GradientStop(Color.FromArgb(0,ink.R,ink.G,ink.B),1));
        Find<System.Windows.Shapes.Rectangle>("HeroShade").Fill=shade;
        Find<ContentControl>("HeroIcon").Content=new Image{Source=Artwork(g.id,true),Height=119,MaxWidth=250,Stretch=Stretch.Uniform,HorizontalAlignment=HorizontalAlignment.Left};
        DrawGuide(g);
        bool hasScreenshots=false;
        for(int i=1;i<=3;i++) {
            Image shot=Find<Image>("Shot"+i);
            shot.Source=Picture("assets/"+g.id+"-shot"+i+".png");
            ((Border)shot.Parent).Visibility=shot.Source==null?Visibility.Collapsed:Visibility.Visible;
            hasScreenshots |= shot.Source!=null;
        }
        Find<StackPanel>("GameplayScreens").Visibility=hasScreenshots?Visibility.Visible:Visibility.Collapsed;
        bool installed=Installed(g);
        SetStatus(installed||importMode?"":"Game executable is missing. Open the game folder to check the installation.");
        Find<Button>("Play").Content=child!=null?"Game running":installed?"Play game":importMode?"Import":"Play game";
        Find<Button>("GameFolder").Visibility=installed||!importMode?Visibility.Visible:Visibility.Collapsed;
        Find<Button>("Play").IsEnabled=child==null && (installed||importMode);
        if(SystemParameters.ClientAreaAnimation) {
            var art=Find<Image>("HeroArt");
            art.RenderTransformOrigin=new Point(.5,.5);
            var scale=new ScaleTransform();art.RenderTransform=scale;
            var zoom=new DoubleAnimation(1.035,1,TimeSpan.FromMilliseconds(420)){EasingFunction=new CubicEase{EasingMode=EasingMode.EaseOut}};
            scale.BeginAnimation(ScaleTransform.ScaleXProperty,zoom);scale.BeginAnimation(ScaleTransform.ScaleYProperty,zoom);
            DoubleAnimation fade=new DoubleAnimation(0.25,1,TimeSpan.FromMilliseconds(180));
            Find<Image>("HeroArt").BeginAnimation(UIElement.OpacityProperty,fade);
        }
    }

    void SetStatus(string message) {
        Find<TextBlock>("StatusText").Text=message;
        Find<Border>("GameStatus").Visibility=String.IsNullOrEmpty(message)?Visibility.Collapsed:Visibility.Visible;
    }

    void OpenFolder(string path) {
        try { Directory.CreateDirectory(path); Process.Start(new ProcessStartInfo(path){UseShellExecute=true}); }
        catch(Exception e) { MessageBox.Show(window,e.Message,"Could not open folder",MessageBoxButton.OK,MessageBoxImage.Error); }
    }

    bool checkingGames = Environment.GetCommandLineArgs().Contains("--check-launches");
    int checkIndex=0;
    void CheckNextGame() {
        if(checkIndex>=games.Count){Environment.Exit(0);return;}
        selectedId=games[checkIndex].id; FillLibrary("");RefreshSelection();
        if(Selected()!=games[checkIndex] || !Installed(Selected()))Environment.Exit(2);
        Launch();
    }
    void UpdateInputLabels(Game game) {
        if(game.id=="advance"){
            string help=Path.Combine(GamePath(game),"extracted_assets","help");
            string content=File.ReadAllText(help);
            string updated=System.Text.RegularExpressions.Regex.Replace(content,@"JUMP: [^|]*\|","JUMP: "+Value("action","Space").ToUpperInvariant()+" OR UP|");
            if(content!=updated)File.WriteAllText(help,updated,new UTF8Encoding(false));
            return;
        }
        if(game.id!="cricket" && game.id!="olympic")return;
        bool cricket=game.id=="cricket";
        string dir=GamePath(game),path=Path.Combine(dir,"extracted_assets",cricket?"RP21.rp":"1.lng");
        byte[] raw=File.ReadAllBytes(Path.Combine(dir,"input-labels.bin"));
        int pos=cricket?14:2;
        using(var buf=new MemoryStream()){
            buf.Write(raw,0,pos);
            while(pos<raw.Length){
                int size=raw[pos]*256+raw[pos+1];pos+=2;
                string text=Encoding.GetEncoding(28591).GetString(raw,pos,size);pos+=size;
                if(cricket) text=text.Replace("Press F ","Press "+Value("attack","C")+" ").Replace("press F ","press "+Value("attack","C")+" ").Replace("Press X ","Press "+Value("secondary","X")+" ").Replace("X - Lofted",Value("secondary","X")+" - Lofted");
                text=text.Replace("Space",Value("action","Space").Replace("Return","Enter"));
                byte[] b=Encoding.GetEncoding(28591).GetBytes(text);
                buf.WriteByte((byte)(b.Length>>8));buf.WriteByte((byte)b.Length);buf.Write(b,0,b.Length);
            }
            byte[] result=buf.ToArray();
            if(cricket){int size=result.Length-10;result[3]=result[8]=(byte)(size>>8);result[4]=result[9]=(byte)size;}
            if(!result.SequenceEqual(File.ReadAllBytes(path))){
                string tmp=path+".new";File.WriteAllBytes(tmp,result);File.Replace(tmp,path,null);
            }
        }
    }
    void Launch() {
        Game g=Selected(); if(g==null || child!=null) return;
        string exe=Path.Combine(GamePath(g),g.executable);
        if(!Installed(g)) { if(importMode)Import(g);else RefreshSelection(); return; }
        try {
            UpdateInputLabels(g);
            Directory.CreateDirectory(Path.Combine(Root,"logs"));
            childLog=new StreamWriter(Path.Combine(Root,"logs",g.id+"-"+DateTime.Now.ToString("yyyyMMdd-HHmmss")+".log"),false,Encoding.UTF8){AutoFlush=true};
            ProcessStartInfo info=new ProcessStartInfo(exe){WorkingDirectory=GamePath(g),UseShellExecute=false,CreateNoWindow=true,RedirectStandardOutput=true,RedirectStandardError=true};
            info.EnvironmentVariables["SJC_ROOT"]=Root;
            if(checkingGames){info.EnvironmentVariables["SJC_PROBE"]="1";info.Arguments="--frames 120";}
            Process p=new Process{StartInfo=info,EnableRaisingEvents=true};
            p.OutputDataReceived+=(s,e)=>{if(e.Data!=null) lock(logLock) if(childLog!=null) childLog.WriteLine(e.Data);};
            p.ErrorDataReceived+=(s,e)=>{if(e.Data!=null) lock(logLock) if(childLog!=null) childLog.WriteLine(e.Data);};
            p.Exited+=(s,e)=>window.Dispatcher.BeginInvoke(new Action(()=>{
                int code=p.ExitCode;
                lock(logLock){if(childLog!=null){childLog.Dispose();childLog=null;}}
                child=null; p.Dispose();
                if(checkingGames){
                    File.AppendAllText(Path.Combine(Root,"launch-check.txt"),g.id+" exit "+code+Environment.NewLine);
                    if(code!=0)Environment.Exit(3);
                    checkIndex++;CheckNextGame();return;
                }
                window.WindowState=WindowState.Normal; window.Activate();
                Find<Button>("Play").Content="Play game"; RefreshSelection();
                if(code!=0) SetStatus(g.title+" closed unexpectedly. The launch log is saved in the collection's logs folder.");
            }));
            child=p;
            p.Start(); p.BeginOutputReadLine(); p.BeginErrorReadLine();
            Find<Button>("Play").IsEnabled=false;
            Find<Button>("Play").Content="Game running";
            window.WindowState=WindowState.Minimized;
        } catch(Exception ex) {
            child=null;
            lock(logLock){if(childLog!=null){childLog.Dispose();childLog=null;}}
            if(checkingGames)Environment.Exit(4);SetStatus("Could not launch "+g.title+". "+ex.Message);
            Find<Button>("Play").IsEnabled=true;
        }
    }

    void Keyboard(object sender,KeyEventArgs e) {
        if(capture!=null) {
            e.Handled=true;
            Key key=e.Key==Key.System?e.SystemKey:e.Key;
            if(key==Key.Escape){CancelCapture();return;}
            if(key>=Key.F1 && key<=Key.F24){Find<TextBlock>("SettingsMessage").Text="Function keys are reserved for display shortcuts.";return;}
            string name=key==Key.Return?"Return":key==Key.LeftShift?"Left Shift":key==Key.RightShift?"Right Shift":key.ToString();
            bool valid=(key>=Key.A && key<=Key.Z)||(key>=Key.D0 && key<=Key.D9)||new[]{Key.Space,Key.Return,Key.Tab,Key.Back,Key.LeftShift,Key.RightShift}.Contains(key);
            if(!valid){Find<TextBlock>("SettingsMessage").Text="Choose a letter, number, Space, Return, Tab, Backspace or Shift.";return;}
            if(key>=Key.D0 && key<=Key.D9) name=((int)(key-Key.D0)).ToString();
            if(key==Key.Back) name="Backspace";
            if(bindings.Any(k=>k.Key!=capture && k.Value==name)){Find<TextBlock>("SettingsMessage").Text="That key already has a binding. Choose another key.";return;}
            bindings[capture]=name; bindingButtons[capture].Content=name; capture=null; Find<TextBlock>("SettingsMessage").Text="Binding updated. Save settings to apply.";return;
        }
        if(Find<Grid>("LibraryView").Visibility!=Visibility.Visible) {
            if(e.Key==Key.Escape){ShowSettings(false);e.Handled=true;}
            return;
        }
        if(e.OriginalSource is TextBox) return;
        if(e.Key==Key.Enter && library.IsKeyboardFocusWithin){Launch();e.Handled=true;}
    }

    void PollController(object sender,EventArgs e) {
        if(child!=null || !window.IsActive) return;
        PadState state=new PadState(); bool found=false;
        try {for(uint i=0;i<4;i++)if(XInputGetState(i,out state)==0){found=true;break;}}catch(DllNotFoundException){padTimer.Stop();}
        Find<TextBlock>("InputStatus").Text=found?"Controller connected \u00B7 A to play \u00B7 D-pad to browse":"Keyboard ready \u00B7 Enter to play";
        if(!found){previousButtons=0;previousAxis=0;return;}
        ushort buttons=state.gamepad.buttons;
        ushort pressed=(ushort)(buttons & ~previousButtons);
        int axis=state.gamepad.ly>16000?-1:state.gamepad.ly< -16000?1:0;
        int step=(buttons&1)!=0?-1:(buttons&2)!=0?1:axis;
        if(Find<Grid>("LibraryView").Visibility==Visibility.Visible) {
            if(step!=0 && (step!=previousAxis || DateTime.UtcNow>=repeatAfter)) {
                int next=Math.Max(0,Math.Min(library.Items.Count-1,library.SelectedIndex+step));
                library.SelectedIndex=next;
                if(next>=0) library.ScrollIntoView(library.Items[next]);
                repeatAfter=DateTime.UtcNow.AddMilliseconds(step==previousAxis?160:350);
            }
            if((pressed&0x1000)!=0) Launch();
        }
        if((pressed&0x20)!=0) ShowSettings(Find<Grid>("LibraryView").Visibility==Visibility.Visible);
        previousButtons=buttons;previousAxis=step;
    }

    void Start() {
        string source=File.ReadAllText(Path.Combine(Root,"src","Launcher.xaml"));
        using(XmlReader xml=XmlReader.Create(new StringReader(source))) window=(Window)XamlReader.Load(xml);
        RenderOptions.SetBitmapScalingMode(window,BitmapScalingMode.HighQuality);
        WindowChrome.SetWindowChrome(window,new WindowChrome{CaptionHeight=36,ResizeBorderThickness=new Thickness(6),CornerRadius=new CornerRadius(0),GlassFrameThickness=new Thickness(0),UseAeroCaptionButtons=false});
        foreach(string name in new[]{"MinimizeButton","MaximizeButton","CloseButton"})WindowChrome.SetIsHitTestVisibleInChrome(Find<Button>(name),true);
        Find<Button>("MinimizeButton").Click+=(s,e)=>window.WindowState=WindowState.Minimized;
        Find<Button>("MaximizeButton").Click+=(s,e)=>window.WindowState=window.WindowState==WindowState.Maximized?WindowState.Normal:WindowState.Maximized;
        Find<Button>("CloseButton").Click+=(s,e)=>window.Close();
        window.StateChanged+=(s,e)=>{
            bool max=window.WindowState==WindowState.Maximized;
            Find<System.Windows.Shapes.Path>("MaximizeGlyph").Data=Geometry.Parse(max?"M 3,0 L 12,0 12,8 9,8 M 0,3 L 9,3 9,11 0,11 Z":"M 0,0 L 12,0 12,10 0,10 Z");
            Find<Button>("MaximizeButton").ToolTip=max?"Restore":"Maximize";
        };
        if(importMode)importSpecs=new JavaScriptSerializer().Deserialize<Dictionary<string,ImportSpec>>(File.ReadAllText(Path.Combine(Root,"import-catalog.json")));
        // Use the high-resolution original ring and give its artwork the whole taskbar slot.
        using(var input=File.OpenRead(Path.Combine(Root,"assets/collection.ico"))){
            var frames=new IconBitmapDecoder(input,BitmapCreateOptions.PreservePixelFormat,BitmapCacheOption.OnLoad).Frames;
            var full=frames.OrderByDescending(f=>f.PixelWidth).First();
            var ring=full.PixelWidth==256 ? (BitmapSource)new CroppedBitmap(full,new Int32Rect(13,14,230,230)) : full;
            ring.Freeze();window.Icon=ring;
        }
        games=new JavaScriptSerializer().Deserialize<List<Game>>(File.ReadAllText(Path.Combine(Root,"catalog.json")));
        FontFamily face=new FontFamily(new Uri(Path.Combine(Root,"assets")+Path.DirectorySeparatorChar),"./#Barlow Condensed");
        Find<TextBlock>("Brand").FontFamily=face; Find<TextBlock>("GameTitle").FontFamily=face; Find<TextBlock>("SettingsTitle").FontFamily=face;
        LoadSettings(); library=Find<ListBox>("GameList");
        for(int i=0;i<bindingIds.Length;i++) {
            string id=bindingIds[i];
            Grid row=new Grid{Margin=new Thickness(0,0,0,6)};
            row.ColumnDefinitions.Add(new ColumnDefinition{Width=new GridLength(1,GridUnitType.Star)});
            row.ColumnDefinitions.Add(new ColumnDefinition{Width=new GridLength(128)});
            row.Children.Add(new TextBlock{Text=bindingNames[i],VerticalAlignment=VerticalAlignment.Center,FontSize=14});
            Button button=new Button{Content=defaultKeys[i],Padding=new Thickness(10,6,10,6),Tag=id};
            button.Click+=(s,e)=>{CancelCapture();capture=(string)((Button)s).Tag;((Button)s).Content="Press a key\u2026";};
            bindingButtons[id]=button; Grid.SetColumn(button,1);row.Children.Add(button);Find<StackPanel>("Bindings").Children.Add(row);
        }
        RefreshSettings();
        library.SelectionChanged+=(s,e)=>RefreshSelection();
        library.MouseDoubleClick+=(s,e)=>Launch();
        Find<TextBox>("Search").TextChanged+=(s,e)=>FillLibrary(Find<TextBox>("Search").Text);
        Find<Button>("Play").Click+=(s,e)=>Launch();
        Find<Button>("EditControls").Click+=(s,e)=>{ShowSettings(true);var first=bindingButtons["up"];first.BringIntoView();first.Focus();};
        Find<Button>("LibraryTab").Click+=(s,e)=>ShowSettings(false);
        Find<Button>("SettingsTab").Click+=(s,e)=>ShowSettings(true);
        Find<Button>("FolderButton").Click+=(s,e)=>OpenFolder(Root);
        Find<Button>("GameFolder").Click+=(s,e)=>{Game g=Selected();if(g!=null)OpenFolder(GamePath(g));};
        Find<Button>("SaveSettings").Click+=(s,e)=>SaveSettings();
        Find<Button>("ResetSettings").Click+=(s,e)=>{settings.Clear();RefreshSettings();Find<TextBlock>("SettingsMessage").Text="Defaults restored. Save to apply.";};
        window.PreviewKeyDown+=Keyboard;
        window.Closing+=(s,e)=>{if(child!=null && MessageBox.Show(window,"A game is still running. Close the collection and leave the game running?","Game running",MessageBoxButton.YesNo,MessageBoxImage.Question)==MessageBoxResult.No)e.Cancel=true;};
        window.Closed+=(s,e)=>{if(padTimer!=null)padTimer.Stop();};
        padTimer=new DispatcherTimer{Interval=TimeSpan.FromMilliseconds(50)};padTimer.Tick+=PollController;padTimer.Start();
        selectedId="unleashed"; FillLibrary("");
        window.Width=Math.Min(window.Width,SystemParameters.WorkArea.Width-24);
        window.Height=Math.Min(window.Height,SystemParameters.WorkArea.Height-24);
        if(Environment.GetCommandLineArgs().Contains("--check-preview")){
            ShowSettings(true);if(Find<ScrollViewer>("SettingsView").Visibility!=Visibility.Visible)throw new Exception("Settings unavailable");ShowSettings(false);foreach(Game item in games){
                selectedId=item.id;FillLibrary("");RefreshSelection();
                if(Find<TextBlock>("LibraryCount").Text!=games.Count.ToString()||Selected()!=item||!Installed(item)||Find<Image>("HeroArt").Source==null||Find<Image>("Shot1").Source==null||Artwork(item.id,true)==null||GameIcon(item,32).Source==null)throw new Exception(item.title+" failed launcher checks.");
            }
            File.WriteAllText(Path.Combine(Root,"preview-check.txt"),"Verified "+games.Count+" games");
            Environment.Exit(0);
        }
        if(checkingGames){padTimer.Stop();CheckNextGame();return;}
        window.Show();
    }

    [STAThread] public static void Main() {
        try {
            SetProcessDPIAware();
            Application app=new Application();
            app.DispatcherUnhandledException+=(s,e)=>{MessageBox.Show(e.Exception.Message,"Sonic Java Collection",MessageBoxButton.OK,MessageBoxImage.Error);e.Handled=true;};
            CollectionApp collection=new CollectionApp();collection.Start();app.Run();
        } catch(Exception e){if(Environment.GetCommandLineArgs().Contains("--check-preview")){File.WriteAllText(Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"preview-check.txt"),e.ToString());Environment.Exit(1);}MessageBox.Show(e.ToString(),"Sonic Java Collection could not start",MessageBoxButton.OK,MessageBoxImage.Error);}
    }
}

