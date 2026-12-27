using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Linq;
using System.Text.RegularExpressions;

sealed class Output {
 public string Id,Name;
 public bool Default,Busy,Unknown;
 public bool Cable {get{return String.Equals(Name,"CABLE Input (VB-Audio Virtual Cable)",StringComparison.OrdinalIgnoreCase);}}
 public bool Valid {get{return !Default&&!Busy&&!Unknown&&Id!=null&&Id.Length<255&&Regex.IsMatch(Id,@"^\{0\.0\.0\.[0-9A-Fa-f]{8}\}\.\{[0-9A-Fa-f-]{36}\}$");}}
 public string Label {get{return Name+(Default?"  (Windows default)":Unknown?"  (cannot verify)":Busy?"  (in use)":"");}}
 public override string ToString(){return Label;}
 public static Output Verify(IEnumerable<Output> devices,string id,bool manual,bool accepted){
    var o=devices.SingleOrDefault(x=>x.Id==id);
    if(o==null||!o.Valid)throw new InvalidOperationException("The selected output is unavailable, in use or a Windows default. Refresh the list and choose a silent output.");
    if(manual==o.Cable || (manual && !accepted))throw new InvalidOperationException("Confirm that nothing connected to the selected output can play sound.");
    return o;
 }
}
static class Audio {
 [ComImport,Guid("BCDE0395-E52F-467C-8E3D-C4579291692E")] class Enumerator {}
 [ComImport,Guid("A95664D2-9614-4F35-A746-DE8DB63617E6"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
 interface Devices {void List(int flow,uint state,out Collection items);void Default(int flow,int role,out Device d);}
 [ComImport,Guid("0BD7A1BE-7A1A-44DB-8397-CC5392387B5E"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
 interface Collection {void Count(out int count);void Item(int i,out Device d);}
 [ComImport,Guid("D666063F-1587-4E43-81F1-B948E807363F"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
 interface Device {void Activate(ref Guid iid,uint ctx,IntPtr args,[MarshalAs(UnmanagedType.IUnknown)]out object obj);void Open(uint mode,out Store s);void GetId([MarshalAs(UnmanagedType.LPWStr)]out string id);}
 [StructLayout(LayoutKind.Sequential)]struct Key {public Guid fmt;public uint id;}
 [StructLayout(LayoutKind.Explicit,Size=24)]struct Value {[FieldOffset(0)]public ushort type;[FieldOffset(8)]public IntPtr p;}
 [DllImport("ole32.dll")]static extern int PropVariantClear(ref Value v);
 [ComImport,Guid("886D8EEB-8CF2-4446-8D02-CDBA1DBDCF99"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
 interface Store {void Count(out int n);void At(uint i,out Key k);void Get(ref Key key,out Value value);}
 [ComImport,Guid("77AA99A0-1BD6-484F-8BC7-2C654C9A9B6F"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
 interface Sessions {void Skip1();void Skip2();void Enum(out SessionList sl);}
 [ComImport,Guid("E2F5BB11-0570-40CA-ACDD-3AA01277DEE8"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
 interface SessionList {void Count(out int n);void Item(int index,out Control control);}
 [ComImport,Guid("F4B1A599-7266-4319-A8CA-E70ACB11E8CD"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
 interface Control {void State(out int state);}
 static void Free(object o){if(o!=null)Marshal.ReleaseComObject(o);}
 static bool Active(Device d){
    object obj=null;SessionList list=null;
    try {
        Guid iid=typeof(Sessions).GUID;d.Activate(ref iid,23,IntPtr.Zero,out obj);
        ((Sessions)obj).Enum(out list);int n;list.Count(out n);
        for(int i=0;i<n;i++){
            Control c=null;
            try {list.Item(i,out c);int state;c.State(out state);if(state==1)return true;}
            finally{Free(c);}
        }
        return false;
    }finally{Free(list);Free(obj);}
 }
 public static List<Output> Read(){
    var result=new List<Output>();
    Devices e=(Devices)new Enumerator();Collection items=null;
    try{
       var defaults=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
       for(int role=0;role<3;role++){
         Device d=null;
         try {e.Default(0,role,out d);string id;d.GetId(out id);defaults.Add(id);}
         finally{Free(d);}
       }
       e.List(0,1,out items);int n;items.Count(out n);
       for(int i=0;i<n;i++){
          Device d=null;Store store=null;Value v=new Value();
          try{
             items.Item(i,out d);string id;d.GetId(out id);d.Open(0,out store);
             Key key=new Key{fmt=new Guid("a45c254e-df1c-4efd-8020-67d146a850e0"),id=14};
             store.Get(ref key,out v);if(v.type!=31)continue;
             var output=new Output{Id=id,Name=Marshal.PtrToStringUni(v.p),Default=defaults.Contains(id)};
             try{output.Busy=Active(d);}catch(COMException){output.Unknown=true;}
             result.Add(output);
          }catch(COMException){}finally{PropVariantClear(ref v);Free(store);Free(d);}
       }
    }finally{Free(items);Free(e);}
    return result;
 }
}
