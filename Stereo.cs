using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Drawing.Text;
using System.Globalization;
public static partial class Stereo {
    public static int Opacity=70;
    public const int W=600,H=116;
    static Color C(int rgb,int alpha=255){return Color.FromArgb(alpha,(rgb>>16)&255,(rgb>>8)&255,rgb&255);}
    static GraphicsPath Box(float x,float y,float w,float h,float r){
        var p=new GraphicsPath();float d=r*2;
        p.AddArc(x,y,d,d,180,90);p.AddArc(x+w-d,y,d,d,270,90);
        p.AddArc(x+w-d,y+h-d,d,d,0,90);p.AddArc(x,y+h-d,d,d,90,90);p.CloseFigure();return p;
    }
    static void Fill(Graphics g,int rgb,int a,float x,float y,float w,float h,float r){
        using(var path=Box(x,y,w,h,r))using(var b=new SolidBrush(C(rgb,a)))g.FillPath(b,path);
    }
    static void Layer(Graphics g,float x,float y,float w,float h,float r,int top,int bottom,int alpha=255){
        using(var path=Box(x,y,w,h,r))using(var b=new LinearGradientBrush(new RectangleF(x,y,w,h),C(top,alpha),C(bottom,alpha),90f))g.FillPath(b,path);
    }
    static float Type(Graphics g,string value,float x,float y,float size,int rgb,string family="Segoe UI Semibold",bool draw=true){
        using(var font=new Font(family,size,FontStyle.Regular,GraphicsUnit.Pixel))
        using(var b=new SolidBrush(C(rgb)))
        using(var fmt=(StringFormat)StringFormat.GenericTypographic.Clone()){
            fmt.FormatFlags|=StringFormatFlags.NoWrap|StringFormatFlags.MeasureTrailingSpaces;
            if(draw)g.DrawString(value,font,b,x,y,fmt);
            return g.MeasureString(value,font,10000,fmt).Width;
        }
    }
    // Fourteen independently lit segments. Digits use the seven-segment subset.
    static readonly string[] masks={
        "ABCEFGH","ABCDHIJ","ADEF","ABCDIJ","ADEFGH","AEFGH","ACDEFH",
        "BCEFGH","ADIJ","BCDE","EFGLN","DEF","BCEFKL","BCEFKN","ABCDEF",
        "ABEFGH","ABCDEFN","ABEFGHN","ACDFGH","AIJ","BCDEF","EFML",
        "BCEFMN","KLMN","KLJ","ADLM",
        "ABCDEF","BC","ABDEGH","ABCDGH","BCFGH","ACDFGH","ACDEFGH","ABC","ABCDEFGH","ABCDFGH"
    };
    static readonly float[,] bars={
       {0,0,14,0},{14,0,14,13},{14,13,14,26},{0,26,14,26},{0,13,0,26},{0,0,0,13},
       {0,13,7,13},{7,13,14,13},{7,0,7,13},{7,13,7,26},
       {0,0,7,13},{14,0,7,13},{0,26,7,13},{7,13,14,26}
    };
    static void Segment(Graphics g,Brush brush,int i,float x,bool continuous){
        float x1=bars[i,0],y1=bars[i,1],x2=bars[i,2],y2=bars[i,3];
        float dx=x2-x1,dy=y2-y1,len=(float)Math.Sqrt(dx*dx+dy*dy);
        dx/=len;dy/=len;
        float r=i>=10?1.13f:1.28f, gap=i>=10?1.8f:.48f;
        float first=continuous && i==13?.18f:gap,last=continuous && (i==10||i==11||i==12)?.18f:gap;
        x1+=first*dx;y1+=first*dy;x2-=last*dx;y2-=last*dy;
        var points=new PointF[6];
        float[] u={0,r,len-first-last-r,len-first-last,len-first-last-r,r};
        float[] v={0,r,r,0,-r,-r};
        for(int p=0;p<6;p++){
            float y=y1+u[p]*dy+v[p]*dx;
            points[p]=new PointF(x+x1+u[p]*dx-v[p]*dy+(26-y)*.062f,64+y);
        }
        g.FillPolygon(brush,points);
    }
    static float Display(Graphics g,string value,float x,int rgb,bool draw){
        float start=x;
        using(var on=new SolidBrush(C(rgb)))
        using(var off=new SolidBrush(C(0xffaf47,10))){
            foreach(char ch in value.ToUpperInvariant()){
                if(ch==' '){x+=11;continue;}
                int n="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789".IndexOf(ch);
                string m=n>=0?masks[n]:ch=='-'?"GH":ch=='/'?"LM":ch=='+'?"GHIJ":null;
                if(m==null){x+=Type(g,ch.ToString(),x,57,27,rgb,"Segoe UI Semibold",draw)+2;continue;}
                if(draw)for(int i=0;i<14;i++)Segment(g,m.IndexOf((char)('A'+i))>=0?on:off,i,x,ch=='N'||ch=='Z'||ch=='V'||ch=='/'||ch=='X');
                x+=21;
            }
        }
        return x-start;
    }
    static float Song(Graphics g,string artist,string title,float x,bool draw){
        string line=(artist.Length==0?"":artist+(title.Length>0?"  -  ":""))+title;
        if(!Still)line+="  \u2022  ";
        if(Tier==0)return Lcd(g,line,x,draw);
        if(Tier==2){
            float len=0;
            if(artist.Length>0)len+=Type(g,artist,x,60,27,0xbdeaff,"Bahnschrift SemiCondensed",draw);
            if(artist.Length>0 && title.Length>0)len+=Type(g,"  \u2013  ",x+len,60,27,0x8dbfe2,"Arial",draw);
            len+=Type(g,title,x+len,60,27,0xf0faff,"Bahnschrift SemiCondensed",draw);
            if(!Still)len+=Type(g,"    \u2022    ",x+len,60,27,0x80b7df,"Arial",draw);
            return len;
        }
        float at=x;
        if(artist.Length!=0){
            at+=Display(g,artist,at,0xffda96,draw);
            if(title.Length!=0)at+=Display(g," - ",at,0xffbc62,draw);
        }
        at+=Display(g,title,at,0xffb047,draw);
        if(!Still){
            if(draw)Fill(g,0xffab45,255,at+22,74,5,5,2.5f);
            at+=50;
        }
        return at-x;
    }
    // Build once per tune/title. The GPU scrolls the lower row without
    // redrawing glyphs. First 232 rows are the 2x panel, then five strips.
    public static Bitmap Atlas(string station,string artist,string title,out int width){
        var atlas=new Bitmap(2048,768,PixelFormat.Format32bppPArgb);
        using(var g=Graphics.FromImage(atlas))
        using(var panel=Face(station)){
            g.CompositingMode=CompositingMode.SourceCopy;
            g.DrawImageUnscaled(panel,0,0);
            g.CompositingMode=CompositingMode.SourceOver;
            g.SmoothingMode=SmoothingMode.AntiAlias;
            if(Tier==2){Hand(g,1216,46,8);Hand(g,1380,66,5);}
            g.CompositingMode=CompositingMode.SourceCopy;
            g.TextRenderingHint=TextRenderingHint.AntiAlias;
            g.ScaleTransform(2,2);
            float length=Song(g,artist,title,0,false);
            g.ResetTransform();
            float k=Math.Min(2f,10232f/Math.Max(1f,length));
            width=Math.Min(10240,Math.Max(40,(int)Math.Ceiling(k*length)+8));
            int rows=(width+2047)/2048;
            using(var strip=new Bitmap(rows*2048,96,PixelFormat.Format32bppPArgb)){
                using(var ink=Graphics.FromImage(strip)){
                    ink.SmoothingMode=SmoothingMode.AntiAlias;
                    ink.TextRenderingHint=TextRenderingHint.AntiAlias;
                    ink.ScaleTransform(k,2);
                    ink.TranslateTransform(0,-53);Song(ink,artist,title,2,true);
                }
                for(int j=0;j<rows;j++){
                    var box=new Rectangle(0,240+j*100,2048,96);
                    g.SetClip(box);g.DrawImageUnscaled(strip,-2048*j,box.Y);
                }
            }
        }
        return atlas;
    }
    // Keep the GTA station ID and original captions unchanged. Only the
    // display name of the custom station has an invented frequency.
    public static string Frequency(ref string name){
        if(String.Equals(name,"Liberty Air",StringComparison.OrdinalIgnoreCase))return "103.5";
        int pos=name.LastIndexOf(' ');
        if(pos<=0)return "";
        string tail=name.Substring(pos+1);
        decimal value;
        if(tail.Length<4 || tail.Length>5 || tail[tail.Length-2]!='.' ||
           !Decimal.TryParse(tail,NumberStyles.AllowDecimalPoint,CultureInfo.InvariantCulture,out value) ||
           value<87.5m || value>109.9m)return "";
        name=name.Substring(0,pos);
        return tail;
    }
}
