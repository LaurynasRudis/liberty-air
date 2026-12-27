using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Text;
using System.Drawing.Imaging;
using System.Globalization;
using System.Text;
public static partial class Stereo {
    public static int Tier=1;
    public static bool Still;
    static void Shape(Graphics g,Brush b,params float[][] paths){
        using(var path=new GraphicsPath(FillMode.Alternate)){
            foreach(float[] p in paths){
                PointF[] pts=new PointF[p.Length/2];
                for(int i=0;i<pts.Length;i++)pts[i]=new PointF(p[2*i],p[2*i+1]);
                path.AddPolygon(pts);
            }
            g.FillPath(b,path);
        }
    }
    static float Letter(Graphics g,Brush b,char ch){
        switch(ch){
            case 'L': Shape(g,b,new float[]{0f,0f,4f,0f,4f,12f,10f,12f,10f,16f,0f,16f});return 10;
            case 'I': Shape(g,b,new float[]{0f,0f,4f,0f,4f,16f,0f,16f});return 4;
            case 'B': Shape(g,b,new float[]{0f,0f,9f,0f,12f,3f,12f,7f,10.5f,8f,12f,9.5f,12f,13f,9f,16f,0f,16f},new float[]{4f,3.2f,4f,6.4f,8f,6.4f,8f,3.2f},new float[]{4f,9.5f,4f,12.8f,8f,12.8f,8f,9.5f});return 12;
            case 'E': Shape(g,b,new float[]{0f,0f,11f,0f,11f,3.5f,4f,3.5f,4f,6.3f,10f,6.3f,10f,9.6f,4f,9.6f,4f,12.5f,11f,12.5f,11f,16f,0f,16f});return 11;
            case 'R': Shape(g,b,new float[]{0f,0f,9f,0f,12f,3f,12f,8f,9.4f,10.4f,12.5f,16f,8f,16f,5.5f,11f,4f,11f,4f,16f,0f,16f},new float[]{4f,3.5f,4f,7.5f,8f,7.5f,8f,3.5f});return 12;
            case 'T': Shape(g,b,new float[]{0f,0f,12f,0f,12f,3.7f,8f,3.7f,8f,16f,4f,16f,4f,3.7f,0f,3.7f});return 12;
            case 'Y': Shape(g,b,new float[]{0f,0f,4.4f,0f,6.6f,6f,9f,0f,13f,0f,8.6f,10f,8.6f,16f,4.5f,16f,4.5f,10f});return 13;
            case 'A': Shape(g,b,new float[]{0f,16f,4f,0f,9.4f,0f,13.5f,16f,9.4f,16f,8.7f,13f,4.6f,13f,4f,16f},new float[]{5.2f,9.8f,8f,9.8f,6.6f,3.6f});return 13;
            default: Shape(g,b,new float[]{0f,0f,22f,0f,22f,3.8f,5f,3.8f},new float[]{7f,6f,22f,6f,22f,9.7f,12f,9.7f},new float[]{14f,12f,22f,12f,22f,16f,19f,16f});return 23.45f;
        }
    }
    static void Logo(Graphics g,float x,float y,float h,int ink,int accent){
        var save=g.Save();
        using(var m=new Matrix(h/16,0,-.145f*h/16,h/16,x+2,y))
        using(var first=new SolidBrush(C(ink)))
        using(var second=new SolidBrush(C(accent))){
            g.MultiplyTransform(m);
            bool air=false;
            foreach(char ch in "*LIBERTY AIR"){
                if(ch==' '){air=true;g.TranslateTransform(4.5f,0);continue;}
                float step=Letter(g,air||ch=='*'?second:first,ch);
                g.TranslateTransform(step+1.55f,0);
            }
        }
        g.Restore(save);
    }
    static readonly byte[,] dots={
        {126,9,9,9,126}, // A
        {127,73,73,73,54}, // B
        {62,65,65,65,34}, // C
        {127,65,65,34,28}, // D
        {127,73,73,73,65}, // E
        {127,9,9,9,1}, // F
        {62,65,73,73,122}, // G
        {127,8,8,8,127}, // H
        {65,65,127,65,65}, // I
        {32,64,65,63,1}, // J
        {127,8,20,34,65}, // K
        {127,64,64,64,64}, // L
        {127,2,12,2,127}, // M
        {127,4,8,16,127}, // N
        {62,65,65,65,62}, // O
        {127,9,9,9,6}, // P
        {62,65,81,33,94}, // Q
        {127,9,25,41,70}, // R
        {38,73,73,73,50}, // S
        {1,1,127,1,1}, // T
        {63,64,64,64,63}, // U
        {31,32,64,32,31}, // V
        {63,64,56,64,63}, // W
        {99,20,8,20,99}, // X
        {7,8,112,8,7}, // Y
        {97,81,73,69,67}, // Z
        {62,81,73,69,62},{0,66,127,64,0},{66,97,81,73,70},{33,65,69,75,49},
        {24,20,18,127,16},{39,69,69,69,57},{60,74,73,73,48},{1,113,9,5,3},
        {54,73,73,73,54},{6,73,73,41,30},{8,8,8,8,8},{0,28,28,28,0},
        {0,96,96,0,0},{32,16,8,4,2},{0,3,0,0,0},{0,54,54,0,0},{54,73,86,32,80},{0,0,0,0,0}
    };
    static float Lcd(Graphics g,string text,float x,bool draw){
        float at=x;
        using(var on=new SolidBrush(C(0x19230d)))
        using(var off=new SolidBrush(C(0x303f12,19))){
            string caps=text.ToUpperInvariant();
            try{caps=caps.Normalize(NormalizationForm.FormD);}catch(ArgumentException){}
            foreach(char ch in caps){
                if(CharUnicodeInfo.GetUnicodeCategory(ch)==UnicodeCategory.NonSpacingMark)continue;
                int idx="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-\u2022./':& ".IndexOf(ch);
                if(idx<0){
                    at+=Type(g,ch.ToString(),at,53,30,0x19230d,"Arial",draw)+2;
                    continue;
                }
                if(draw)for(int col=0;col<5;col++)for(int row=0;row<7;row++)
                    g.FillRectangle((dots[idx,col]&(1<<row))!=0?on:off,at+col*4.5f,57.5f+row*4.5f,3.8f,3.8f);
                at+=27;
            }
        }
        return at-x;
    }
    // Two transparent hand sprites occupy the space beside the panel.
    // D3D rotates them about their common pivot using the game clock.
    static void Hand(Graphics g,int x,float len,float w){
        var save=g.Save();g.TranslateTransform(x+80,80);
        using(var b=new SolidBrush(C(0xe6f4ff)))
            Shape(g,b,new float[]{-w/2,8,-w/2,-len*.7f,0,-len,w/2,-len*.7f,w/2,8});
        using(var b=new SolidBrush(C(0xe6be81)))g.FillEllipse(b,-6,-6,12,12);
        using(var b=new SolidBrush(C(0x282e38)))g.FillEllipse(b,-2,-2,4,4);
        g.Restore(save);
    }
    static void Disc(Graphics g,float r,int a,int b){
        using(var brush=new LinearGradientBrush(new RectangleF(-r,-r,r*2,r*2),C(a),C(b),90f))
            g.FillEllipse(brush,-r,-r,2*r,2*r);
    }
    static void Dial(Graphics g){
        var save=g.Save();g.TranslateTransform(66,58);
        Disc(g,50,0x030711,0x0d1521);Disc(g,48,0xe3ebee,0x6a747b);
        Disc(g,46,0x4e565d,0xf5fbfe);Disc(g,44,0x03070b,0x7d848a);
        Disc(g,42,0x19334e,0x050c17);
        using(var pen=new Pen(C(0x8fa9c4),1))
        using(var major=new Pen(C(0xebf8ff),2.2f)){
            for(int i=0;i<60;i++){
                g.DrawLine(i%5==0?major:pen,0,-39,0,i%5==0?-33:-36);
                g.RotateTransform(6);
            }
        }
        Type(g,"12",-7,-32,13,0xe5f0ff,"Georgia");
        Type(g,"3",21,-8,13,0xe5f0ff,"Georgia");
        Type(g,"6",-4,16,13,0xe5f0ff,"Georgia");
        Type(g,"9",-29,-8,13,0xe5f0ff,"Georgia");
        g.Restore(save);
    }
    static void Name(Graphics g,string station,float x,float y,float h,float room,int ink,int accent){
        if(station.Equals("Liberty Air",StringComparison.OrdinalIgnoreCase)){
            Logo(g,x,y,h,ink,accent);return;
        }
        var state=g.Save();
        string label=station.ToUpperInvariant();
        const string font="Bahnschrift Condensed";
        float w=Type(g,label,0,0,h+5,ink,font,false);
        g.TranslateTransform(x,y-5);
        if(w>room)g.ScaleTransform(room/w,1);
        Type(g,label,0,0,h+5,ink,font);
        g.Restore(state);
    }
    static void Signal(Graphics g,int x,int rgb){
        for(int i=0;i<5;i++)Fill(g,rgb,247,x+6*i,37-i*3,4,4+3*i,.5f);
    }
    static void Freq(Graphics g,string freq,float right,int rgb){
        if(freq.Length==0){Type(g,"ST",right-22,21,16,rgb);return;}
        var saved=g.Save();const float k=.75f;
        g.TranslateTransform(right-((freq.Length-1)*21+9)*k,22-64*k);
        g.ScaleTransform(k,k);
        float at=0;
        foreach(char ch in freq){
            if(ch=='.'){Fill(g,rgb,255,at,86,4,4,1);at+=9;}
            else at+=Display(g,ch.ToString(),at,rgb,true);
        }
        g.Restore(saved);
    }
    static Bitmap Face(string station){
        var panel=new Bitmap(1200,232,PixelFormat.Format32bppPArgb);
        string freq=Frequency(ref station);
        using(var g=Graphics.FromImage(panel)){
            g.ScaleTransform(2,2);
            g.SmoothingMode=SmoothingMode.AntiAlias;g.TextRenderingHint=TextRenderingHint.AntiAlias;
            int alpha=Math.Min(255,Opacity*255/100);
            bool luxury=Tier==2;
            g.CompositingMode=CompositingMode.SourceCopy;
            Layer(g,2,3,596,110,luxury?9:5,luxury?0x99a3aa:0x454642,luxury?0x47535d:0x121312,Math.Min(255,alpha+36));
            Fill(g,0x050707,Math.Min(255,alpha+48),6,7,588,102,luxury?6:3);
            Layer(g,9,10,582,96,luxury?4:2,luxury?0x132635:Tier==0?0x262724:0x231c17,luxury?0x040b15:0x0c0c0d,alpha);
            if(Tier==0){
                Fill(g,0x080a06,Math.Min(255,alpha+45),23,16,554,84,3);
                Layer(g,26,19,548,78,2,0x93a055,0xadba6d,Math.Min(255,alpha+33));
            }
            g.CompositingMode=CompositingMode.SourceOver;
            var rng=new Random(371);
            using(var dark=new SolidBrush(C(0,30)))
            using(var light=new SolidBrush(C(0xb4ad95,26)))
            using(var stroke=new Pen(C(0xd0cabc,56),.8f))
            using(var scan=new Pen(C(0,16),.6f)){
                for(int i=0;i<(Tier==0?4000:1800);i++)g.FillRectangle(i%3==0?light:dark,rng.Next(9,590),rng.Next(10,106),1.2f,.7f);
                for(int y=12;y<105;y+=3)g.DrawLine(scan,11,y,588,y);
                for(int j=0;j<70;j++){
                    int x=rng.Next(10,580),y=j%2==0?5:110;
                    g.DrawLine(stroke,x,y,x+rng.Next(1,8),y);
                }
            }
            if(Tier==0){
                const int ink=0x19230d;
                Fill(g,ink,255,39,27,42,21,1);
                Type(g,"FM1",43,28,15,0xb0be74,"Arial Black");
                Type(g,freq.Length>0?freq:"FM",92,25,21,ink,"Consolas");
                Name(g,station,175,29,17,280,ink,ink);
                Type(g,"ST   RDS",467,27,17,ink,"Consolas");
                Fill(g,ink,130,39,51,522,1,.5f);
                for(int i=18;i<=582;i+=564){
                    Fill(g,0x070806,250,i-3,54,6,6,3);Fill(g,0x757567,255,i-2,56,4,1,.5f);
                }
            }else if(luxury){
                Layer(g,10,10,110,96,4,0x464d52,0x121a21,alpha);
                Fill(g,0x688394,180,120,11,1,94,.5f);Dial(g);
                Name(g,station,142,23,20,215,0xeff8ff,0x85dafa);
                Type(g,"FM",368,22,16,0x98c9e8);
                Freq(g,freq,482,0xd7f0ff);
                Fill(g,0x66879b,160,498,24,1,19,.5f);
                Type(g,"RDS",508,22,15,0x99d6ff);
                Signal(g,547,0x94d4ff);
                Fill(g,0x8cbddc,152,142,52,432,1,.5f);
            }else{
                Fill(g,0xe3aa64,245,27,21,35,22,1);
                Type(g,"FM",32,22,15,0x161512,"Segoe UI Black");
                Name(g,station,78,22,19,304,0xffefd0,0xffbc62);
                Freq(g,freq,467,0xffcb82);
                Fill(g,0xc3ab84,90,481,26,1,14,.5f);
                Type(g,"RDS",494,22,15,0xd5b17b);
                Signal(g,539,0xebb771);
                Fill(g,0xd4bf94,75,28,51,539,1,.5f);
            }
        }
        return panel;
    }
}
