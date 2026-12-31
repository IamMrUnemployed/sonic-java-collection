// Turns a player's own game file into the sound, art and text files the ports read.
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Runtime.InteropServices;
using System.Text;

static class GameData {
    public static byte[] Read(ZipArchive jar,string name) {
        var entry=jar.GetEntry(name);
        if(entry==null)throw new InvalidDataException("Missing resource "+name);
        using(var input=entry.Open())using(var data=new MemoryStream()){input.CopyTo(data);return data.ToArray();}
    }
    static void Write(string folder,string name,byte[] data) {
        string path=Path.Combine(folder,name);
        Directory.CreateDirectory(Path.GetDirectoryName(path));
        File.WriteAllBytes(path,data);
    }

    public static void Convert(string game,ZipArchive jar,string target,string runtime) {
        if(game=="hopping2"||game=="golfdx")Sounds(jar,target);
        if(game=="olympic")Stadium(jar,target,runtime);
    }

    // Text edits: [offset,length] copies from the player's file, strings are the port's own wording.
    public static byte[] Rebuild(byte[] source,object[] ops) {
        using(var output=new MemoryStream()) {
            foreach(object op in ops) {
                string text=op as string;
                if(text!=null){byte[] raw=Encoding.GetEncoding(28591).GetBytes(text);output.Write(raw,0,raw.Length);}
                else{var range=(System.Collections.IList)op;output.Write(source,System.Convert.ToInt32(range[0]),System.Convert.ToInt32(range[1]));}
            }
            return output.ToArray();
        }
    }

    // Olympic Games ---------------------------------------------------------
    static byte[] Pixels(Stream png,out int width,out int height) {
        using(var image=new Bitmap(png)) {
            width=image.Width;height=image.Height;
            var bits=image.LockBits(new Rectangle(0,0,width,height),ImageLockMode.ReadOnly,PixelFormat.Format32bppArgb);
            try{var raw=new byte[bits.Stride*height];Marshal.Copy(bits.Scan0,raw,0,raw.Length);return raw;}
            finally{image.UnlockBits(bits);}
        }
    }
    static byte[] Pixels(ZipArchive jar,string name,out int width,out int height) {
        using(var data=new MemoryStream(Read(jar,name+".png")))return Pixels(data,out width,out height);
    }
    static void Stadium(ZipArchive jar,string target,string runtime) {
        int w,h;
        using(var menu=new MemoryStream()) {
            foreach(string name in "Hub MenuBG Ground_Track Discus_Grass S1".Split(' ')){var raw=Pixels(jar,name,out w,out h);menu.Write(raw,0,raw.Length);}
            Write(target,"menu.bin",menu.ToArray());
        }
        using(var data=new MemoryStream())using(var scenery=new BinaryWriter(data)) {
            foreach(string name in "S1 Grass_1 Grass_2 Grass_3 Discus_Grass Ground_Track Ground_Sand Adboard MenuBG S2".Split(' ')) {
                var raw=Pixels(jar,name,out w,out h);scenery.Write(w);scenery.Write(h);scenery.Write(raw);
            }
            Write(target,"scenery.bin",data.ToArray());
        }
        // The port's own stands and backdrop go 164 pixels either side of the game's 240x320 screens.
        byte[] sides;
        using(var file=File.OpenRead(Path.Combine(runtime,"stadium-sides.png")))sides=Pixels(file,out w,out h);
        var wide=new byte[568*640*4];
        byte[][] screens={Pixels(jar,"Hub",out w,out h),Pixels(jar,"MenuBG",out w,out h)};
        for(int y=0;y<640;y++) {
            Buffer.BlockCopy(sides,y*328*4,wide,y*568*4,164*4);
            Buffer.BlockCopy(screens[y/320],y%320*240*4,wide,(y*568+164)*4,240*4);
            Buffer.BlockCopy(sides,(y*328+164)*4,wide,(y*568+404)*4,164*4);
        }
        // Menu backdrop only: shift the sides towards the screen's colour near the seam, fading out over 80 pixels.
        var source=(byte[])wide.Clone();
        for(int y=320;y<640;y++)for(int c=0;c<3;c++) {
            int left=0,right=0,count=0;
            for(int r=Math.Max(320,y-6);r<=Math.Min(639,y+6);r++)for(int x=0;x<6;x++,count++) {
                Func<int,int> at=col=>source[(r*568+col)*4+c];
                left+=at(164+x)-at(163-x);right+=at(403-x)-at(404+x);
            }
            for(int x=0;x<80;x++) {
                int l=(y*568+163-x)*4+c,q=(y*568+404+x)*4+c;
                wide[l]=(byte)Math.Max(0,Math.Min(255,source[l]+left*(80-x)/(80*count)));
                wide[q]=(byte)Math.Max(0,Math.Min(255,source[q]+right*(80-x)/(80*count)));
            }
        }
        Write(target,"stadium-wide.bin",wide);
    }

    // i-mode melodies (.mld): notes become MIDI, sampled effects become WAV -----
    static void Sounds(ZipArchive jar,string target) {
        foreach(var entry in jar.Entries.Where(e=>e.FullName.EndsWith(".mld"))) {
            byte[] raw=Read(jar,entry.FullName);
            string name="sound/"+Path.GetFileNameWithoutExtension(entry.FullName);
            int samples=Find(raw,"adat");
            if(samples<0)Write(target,name+".mid",Midi(raw));
            else Write(target,name+".wav",Wave(raw,samples+21,samples+8+Big(raw,samples+4,4)));
        }
    }
    static int Big(byte[] a,int at,int count) { int v=0;while(count-->0)v=v<<8|a[at++];return v; }
    static int Find(byte[] a,string tag) {
        for(int i=0;i+4<=a.Length;i++)if(a[i]==tag[0]&&a[i+1]==tag[1]&&a[i+2]==tag[2]&&a[i+3]==tag[3])return i;
        return -1;
    }
    struct Event { public int time,order;public byte[] data; }
    static byte[] Bytes(params int[] v) { return v.Select(x=>(byte)x).ToArray(); }
    static void Length(List<byte> output,int v) {
        for(int shift=21;shift>0;shift-=7)if(v>>shift!=0)output.Add((byte)(v>>shift&127|128));
        output.Add((byte)(v&127));
    }
    static byte[] Midi(byte[] a) {
        var events=new List<Event>();int pos=Find(a,"trac"),end=0;int[] octave={0,12,-24,-12};
        Action<int,int,byte[]> add=(time,order,data)=>events.Add(new Event{time=time,order=order,data=data});
        for(int track=0;track<a[12];track++) {
            int p=pos+8,stop=p+Big(a,pos+4,4),t=0;pos=stop;var bank=new int[4];
            while(p<stop) {
                t+=a[p++];int k=a[p++];
                if(k!=255) {
                    int gate=a[p++],attr=a[p++],voice=k>>6,ch=bank[voice]==3?9:track*4+voice,note=(k&63)+45+octave[attr&3];
                    if(gate!=0){add(t,2,Bytes(144+ch,note,Math.Min(127,(attr>>2)*2)));add(t+gate,1,Bytes(128+ch,note,0));}
                    continue;
                }
                int cmd=a[p++];
                if(cmd>=240){p+=2+Big(a,p,2);continue;}
                int v=a[p++],slot=v>>6,channel=track*4+slot,arg=v&63;
                if(cmd==195){int us=(int)(60e6/v);add(t,0,Bytes(255,81,3,us>>16,us>>8,us));}
                else if(cmd==225)bank[slot]=arg;
                else if(cmd==224){if(bank[slot]!=3)add(t,0,Bytes(192+channel,arg+64*(bank[slot]&1)));}
                else if(cmd==226||cmd==227)add(t,0,Bytes(176+channel,cmd==226?7:10,arg*2));
                else if(cmd==228)add(t,0,Bytes(224+channel,0,arg*2));
            }
            end=Math.Max(end,t);
        }
        var body=new List<byte>();int now=0;
        foreach(var e in events.OrderBy(e=>e.time).ThenBy(e=>e.order)){Length(body,e.time-now);body.AddRange(e.data);now=e.time;}
        Length(body,Math.Max(0,end-now));body.AddRange(Bytes(255,47,0));
        var head=Bytes('M','T','h','d',0,0,0,6,0,0,0,1,0,48,'M','T','r','k',body.Count>>24,body.Count>>16,body.Count>>8,body.Count);
        return head.Concat(body).ToArray();
    }
    static byte[] Wave(byte[] a,int from,int to) {
        var decoder=new G726();int count=(to-from)*2;
        using(var data=new MemoryStream())using(var w=new BinaryWriter(data)) {
            w.Write(Encoding.ASCII.GetBytes("RIFF"));w.Write(36+count*2);w.Write(Encoding.ASCII.GetBytes("WAVEfmt "));
            w.Write(16);w.Write((short)1);w.Write((short)1);w.Write(16000);w.Write(32000);w.Write((short)2);w.Write((short)16);
            w.Write(Encoding.ASCII.GetBytes("data"));w.Write(count*2);
            for(int i=from;i<to;i++){w.Write((short)(decoder.Next(a[i]&15)*.57));w.Write((short)(decoder.Next(a[i]>>4)*.57));}
            return data.ToArray();
        }
    }

    // ITU-T G.726, 32 kbit/s (4 bits per sample).
    sealed class G726 {
        struct Num { public int sign,exp,mant; }
        static readonly int[] Level={-32768,4,135,213,273,323,373,425,425,373,323,273,213,135,4,-32768};
        static readonly int[] Scale={-12,18,41,64,112,198,355,1122,1122,355,198,112,64,41,18,-12};
        static readonly int[] Speed={0,0,0,1,1,1,3,7,7,3,1,1,1,0,0,0};
        Num[] sr={Pack(0),Pack(0)},dq={Pack(0),Pack(0),Pack(0),Pack(0),Pack(0),Pack(0)};
        int[] a=new int[2],b=new int[6],pk={1,1};
        int ap,yu=544,yl=34816,dms,dml,td,se,sez,y=544;
        static Num Pack(int v) {
            var n=new Num{sign=v<0?1:0};v=Math.Abs(v);
            for(int t=v;t!=0;t>>=1)n.exp++;
            n.mant=v!=0?(v<<6)>>n.exp:32;return n;
        }
        static int Multiply(Num x,Num z) {
            int exp=x.exp+z.exp,r=(x.mant*z.mant+48)>>4;
            r=(short)(exp>19?r<<(exp-19):r>>(19-exp));
            return (x.sign^z.sign)!=0?-r:r;
        }
        static int Clamp(int v,int low,int high) { return v<low?low:v>high?high:v; }
        static int Sign(int v) { return v<0?-1:1; }
        public int Next(int code) {
            int log=Level[code]+(y>>2),d=log<0?0:(short)(((128+(log&127))<<(log>>7&15))>>7);
            int whole=yl>>15,limit=whole>9?31<<10:(32+(yl>>10&31))<<whole;
            bool reset=td==1&&d>(3*limit>>2);
            if(code>7)d=-d;
            int signal=(short)(se+d),p=sez+d!=0?Sign(sez+d):0,ds=d!=0?Sign(d):0;
            if(reset){a=new int[2];b=new int[6];}
            else{
                int fa=Clamp((-a[0]*pk[0]*p)>>5,-256,255);
                a[1]=Clamp(a[1]+128*p*pk[1]+fa-(a[1]>>7),-12288,12288);
                a[0]+=192*p*pk[0]-(a[0]>>8);a[0]=Clamp(a[0],a[1]-15360,15360-a[1]);
                for(int i=0;i<6;i++)b[i]+=128*ds*(dq[i].sign!=0?-1:1)-(b[i]>>8);
            }
            pk[1]=pk[0];pk[0]=p!=0?p:1;
            sr[1]=sr[0];sr[0]=Pack(signal);
            for(int i=5;i>0;i--)dq[i]=dq[i-1];
            dq[0]=Pack(d);dq[0].sign=code>>3;
            td=a[1]<-11776?1:0;
            dms+=(Speed[code]<<4)+(-dms>>5);dml+=(Speed[code]<<4)+(-dml>>7);
            if(reset)ap=256;
            else{ap+=-ap>>4;if(y<=1535||td!=0||Math.Abs((dms<<2)-dml)>=dml>>3)ap+=32;}
            yu=Clamp(y+Scale[code]+(-y>>5),544,5120);yl+=yu+(-yl>>6);
            int al=ap>=256?64:ap>>2;
            y=(yl+(yu-(yl>>6))*al)>>6;
            se=0;for(int i=0;i<6;i++)se+=Multiply(Pack(b[i]>>2),dq[i]);
            sez=se>>1;
            for(int i=0;i<2;i++)se+=Multiply(Pack(a[i]>>2),sr[i]);
            se>>=1;
            return Clamp(signal*4,-32768,32767);
        }
    }
}
