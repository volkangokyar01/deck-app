# Volkan Deck - Windows helper (kept running by the desktop app, one JSON request per line on stdin)
#   media     : media sessions (Spotify, Apple Music, browsers, ...) via Windows' System Media Transport Controls
#   mctl      : play/pause, next, previous on one session
#   art       : current track thumbnail as base64 (on a separate helper instance)
#   appvol             : volume of one program (Windows volume mixer); outs / setout: output devices, default output
#   vol/setvol/setmute : default output device volume via Core Audio
#   bright/setbright   : laptop panel (WMI) and external monitors (DDC/CI)
$ErrorActionPreference = 'Stop'
[Console]::InputEncoding = New-Object System.Text.UTF8Encoding $false
[Console]::OutputEncoding = New-Object System.Text.UTF8Encoding $false

Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
namespace VolkanDeck {
  [Guid("5CDF2C82-841E-4546-9722-0CF74078229A"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
  interface IAudioEndpointVolume {
    int f(); int g(); int h(); int i();
    int SetMasterVolumeLevelScalar(float fLevel, Guid pguidEventContext);
    int j();
    int GetMasterVolumeLevelScalar(out float pfLevel);
    int k(); int l(); int m(); int n();
    int SetMute([MarshalAs(UnmanagedType.Bool)] bool bMute, Guid pguidEventContext);
    int GetMute(out bool pbMute);
  }
  [Guid("D666063F-1587-4E43-81F1-B948E807363F"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
  interface IMMDevice { int Activate(ref Guid id, int clsCtx, int activationParams, out IAudioEndpointVolume aev); }
  [Guid("A95664D2-9614-4F35-A746-DE8DB63617E6"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
  interface IMMDeviceEnumerator { int f(); int GetDefaultAudioEndpoint(int dataFlow, int role, out IMMDevice endpoint); }
  [ComImport, Guid("BCDE0395-E52F-467C-8E3D-C4579291692E")] class MMDeviceEnumeratorComObject { }

  public static class Audio {
    // 2026-12-11: the volume is read every poll; the COM objects are released right away instead of waiting for the GC
    static T With<T>(int flow, int role, Func<IAudioEndpointVolume, T> f) {
      object en = null; IMMDevice dev = null; IAudioEndpointVolume epv = null;
      try {
        en = new MMDeviceEnumeratorComObject();
        Marshal.ThrowExceptionForHR(((IMMDeviceEnumerator)en).GetDefaultAudioEndpoint(flow, role, out dev));
        var id = typeof(IAudioEndpointVolume).GUID;
        Marshal.ThrowExceptionForHR(dev.Activate(ref id, 23, 0, out epv));      // CLSCTX_ALL
        return f(epv);
      } finally {
        if (epv != null) Marshal.ReleaseComObject(epv);
        if (dev != null) Marshal.ReleaseComObject(dev);
        if (en != null) Marshal.ReleaseComObject(en);
      }
    }
    static T Out<T>(Func<IAudioEndpointVolume, T> f) { return With(0, 1, f); }  // eRender, eMultimedia
    public static int GetVolume() { return Out(e => { float v; Marshal.ThrowExceptionForHR(e.GetMasterVolumeLevelScalar(out v)); return (int)Math.Round(v * 100); }); }
    public static void SetVolume(int pct) { Out(e => { Marshal.ThrowExceptionForHR(e.SetMasterVolumeLevelScalar(Math.Max(0, Math.Min(100, pct)) / 100f, Guid.Empty)); return 0; }); }
    public static bool GetMute() { return Out(e => { bool m; Marshal.ThrowExceptionForHR(e.GetMute(out m)); return m; }); }
    public static void SetMute(bool m) { Out(e => { Marshal.ThrowExceptionForHR(e.SetMute(m, Guid.Empty)); return 0; }); }
    // microphone = default capture device (eCapture); -1 when there is none
    public static int GetMicMute() { try { return With(1, 0, e => { bool m; Marshal.ThrowExceptionForHR(e.GetMute(out m)); return m ? 1 : 0; }); } catch { return -1; } }
    // set both the default (eConsole) and the default communications (eCommunications) microphone
    public static int SetMicMute(bool m) {
      int n = 0;
      foreach (int role in new[] { 0, 2 }) { try { With(1, role, e => { Marshal.ThrowExceptionForHR(e.SetMute(m, Guid.Empty)); return 0; }); n++; } catch { } }
      return n;
    }
  }

  // 2026-12-26: one player's own volume (the Windows volume mixer) and the default output device
  [Guid("A95664D2-9614-4F35-A746-DE8DB63617E6"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
  interface IEnum2 { [PreserveSig] int EnumAudioEndpoints(int flow, int mask, out IDevs devs); [PreserveSig] int GetDefaultAudioEndpoint(int flow, int role, out IDev dev); }
  [Guid("0BD7A1BE-7A1A-44DB-8397-CC5392387B5E"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
  interface IDevs { [PreserveSig] int GetCount(out int n); [PreserveSig] int Item(int i, out IDev dev); }
  [Guid("D666063F-1587-4E43-81F1-B948E807363F"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
  interface IDev { [PreserveSig] int Activate(ref Guid id, int ctx, IntPtr p, [MarshalAs(UnmanagedType.IUnknown)] out object o); [PreserveSig] int OpenPropertyStore(int access, out IProps props); [PreserveSig] int GetId([MarshalAs(UnmanagedType.LPWStr)] out string id); }
  [StructLayout(LayoutKind.Sequential)] struct PKey { public Guid fmt; public int pid; }
  [StructLayout(LayoutKind.Explicit, Size = 24)] struct PVar { [FieldOffset(0)] public short vt; [FieldOffset(8)] public IntPtr p; }
  [Guid("886D8EEB-8CF2-4446-8D02-CDBA1DBDCF99"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
  interface IProps { [PreserveSig] int GetCount(out int n); [PreserveSig] int GetAt(int i, out PKey k); [PreserveSig] int GetValue(ref PKey k, out PVar v); }
  [Guid("77AA99A0-1BD6-484F-8BC7-2C654C9A9B6F"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
  interface ISessMgr { int a(); int b(); [PreserveSig] int GetSessionEnumerator(out ISessEnum e); }
  [Guid("E2F5BB11-0570-40CA-ACDD-3AA01277DEE8"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
  interface ISessEnum { [PreserveSig] int GetCount(out int n); [PreserveSig] int GetSession(int i, [MarshalAs(UnmanagedType.IUnknown)] out object s); }
  [Guid("BFB7FF88-7239-4FC9-8FA2-07C950BE9C6D"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
  interface ISessCtl2 { int a(); int b(); int c(); int d(); int e(); int f(); int g(); int h(); int i(); int j(); int k(); [PreserveSig] int GetProcessId(out uint pid); }
  [Guid("87CE5498-68D6-44E5-9215-6DA47EF883D8"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
  interface ISimpleVol { [PreserveSig] int SetMasterVolume(float v, ref Guid ctx); [PreserveSig] int GetMasterVolume(out float v); [PreserveSig] int SetMute(bool m, ref Guid ctx); [PreserveSig] int GetMute(out bool m); }
  // not documented by Microsoft, used by every output switcher since Windows 7
  [Guid("F8679F50-850A-41CF-9C72-430F290290C8"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
  interface IPolicyConfig { int a(); int b(); int c(); int d(); int e(); int f(); int g(); int h(); int i(); int j(); [PreserveSig] int SetDefaultEndpoint([MarshalAs(UnmanagedType.LPWStr)] string id, int role); }
  [ComImport, Guid("870AF99C-171D-4F9E-AF0D-E63DF40C2BC9")] class PolicyConfigClient { }

  public static class Mixer {
    static void Free(object o) { if (o != null && Marshal.IsComObject(o)) Marshal.ReleaseComObject(o); }
    static void EachDevice(Action<IDev> f) {
      object en = new MMDeviceEnumeratorComObject(); IDevs l = null;
      try { int n; if (((IEnum2)en).EnumAudioEndpoints(0, 1, out l) != 0) return; l.GetCount(out n);
        for (int i = 0; i < n; i++) { IDev d; if (l.Item(i, out d) != 0) continue; try { f(d); } finally { Free(d); } } }
      finally { Free(l); Free(en); }
    }
    // volume (0-100) of the given programs' sessions on every output; set < 0 only reads; -1: no such session
    public static int App(string[] names, int set) {
      int found = -1; var pids = new HashSet<uint>();
      foreach (var nm in names) foreach (var p in System.Diagnostics.Process.GetProcessesByName(nm)) { pids.Add((uint)p.Id); p.Dispose(); }
      if (pids.Count == 0) return -1;
      EachDevice(d => { object o = null; ISessEnum e = null;
        try { var iid = typeof(ISessMgr).GUID; if (d.Activate(ref iid, 23, IntPtr.Zero, out o) != 0) return;
          int n; if (((ISessMgr)o).GetSessionEnumerator(out e) != 0) return; e.GetCount(out n);
          for (int i = 0; i < n; i++) { object s; if (e.GetSession(i, out s) != 0) continue;
            try { uint pid; ((ISessCtl2)s).GetProcessId(out pid); if (!pids.Contains(pid)) continue;
              var v = (ISimpleVol)s; var g = Guid.Empty; float x;
              if (set >= 0) { v.SetMasterVolume(Math.Min(100, set) / 100f, ref g); if (set > 0) v.SetMute(false, ref g); }
              if (v.GetMasterVolume(out x) == 0) found = Math.Max(found, (int)Math.Round(x * 100)); }
            finally { Free(s); } } }
        finally { Free(e); Free(o); } });
      return found;
    }
    static string Name(IDev d) {
      IProps ps = null; try { if (d.OpenPropertyStore(0, out ps) != 0) return ""; var k = new PKey { fmt = new Guid("A45C254E-DF1C-4EFD-8020-67D146A850E0"), pid = 14 }; PVar v;
        if (ps.GetValue(ref k, out v) != 0 || v.vt != 31) return ""; var s = Marshal.PtrToStringUni(v.p); Marshal.FreeCoTaskMem(v.p); return s; } finally { Free(ps); }
    }
    public static string DefaultId() {
      object en = new MMDeviceEnumeratorComObject(); IDev d = null;
      try { string id; if (((IEnum2)en).GetDefaultAudioEndpoint(0, 1, out d) != 0) return ""; d.GetId(out id); return id; } finally { Free(d); Free(en); }
    }
    public static List<string[]> Outputs() { var r = new List<string[]>(); EachDevice(d => { string id; if (d.GetId(out id) == 0) r.Add(new[] { id, Name(d) }); }); return r; }
    public static bool SetOutput(string id) {
      object o = new PolicyConfigClient(); try { bool ok = true; foreach (int role in new[] { 0, 1 }) ok &= ((IPolicyConfig)o).SetDefaultEndpoint(id, role) == 0; return ok && DefaultId() == id; } finally { Free(o); }
    }
  }

  public static class Ddc {
    delegate bool MonitorEnumProc(IntPtr hMonitor, IntPtr hdc, IntPtr rect, IntPtr data);
    [DllImport("user32.dll")] static extern bool EnumDisplayMonitors(IntPtr hdc, IntPtr clip, MonitorEnumProc cb, IntPtr data);
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    struct PHYSICAL_MONITOR { public IntPtr hPhysicalMonitor; [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 128)] public string szPhysicalMonitorDescription; }
    [DllImport("dxva2.dll", SetLastError = true)] static extern bool GetNumberOfPhysicalMonitorsFromHMONITOR(IntPtr hMonitor, out uint count);
    [DllImport("dxva2.dll", SetLastError = true)] static extern bool GetPhysicalMonitorsFromHMONITOR(IntPtr hMonitor, uint count, [Out] PHYSICAL_MONITOR[] monitors);
    [DllImport("dxva2.dll", SetLastError = true)] static extern bool DestroyPhysicalMonitors(uint count, PHYSICAL_MONITOR[] monitors);
    [DllImport("dxva2.dll", SetLastError = true)] static extern bool GetVCPFeatureAndVCPFeatureReply(IntPtr h, byte code, IntPtr type, out uint cur, out uint max);
    [DllImport("dxva2.dll", SetLastError = true)] static extern bool SetVCPFeature(IntPtr h, byte code, uint value);

    static List<PHYSICAL_MONITOR[]> Open() {
      var list = new List<PHYSICAL_MONITOR[]>();
      MonitorEnumProc cb = (h, dc, r, d) => {
        uint n;
        if (GetNumberOfPhysicalMonitorsFromHMONITOR(h, out n) && n > 0) {
          var a = new PHYSICAL_MONITOR[n];
          if (GetPhysicalMonitorsFromHMONITOR(h, n, a)) list.Add(a);
        }
        return true;
      };
      EnumDisplayMonitors(IntPtr.Zero, IntPtr.Zero, cb, IntPtr.Zero);
      GC.KeepAlive(cb);
      return list;
    }
    static void Close(List<PHYSICAL_MONITOR[]> l) { foreach (var a in l) DestroyPhysicalMonitors((uint)a.Length, a); }
    // brightness (VCP 0x10) of the first monitor that answers, -1 if none supports DDC/CI
    public static int Get() {
      var l = Open();
      try {
        foreach (var a in l) foreach (var m in a) {
          uint cur, max;
          if (GetVCPFeatureAndVCPFeatureReply(m.hPhysicalMonitor, 0x10, IntPtr.Zero, out cur, out max) && max > 0) return (int)Math.Round(cur * 100.0 / max);
        }
      } finally { Close(l); }
      return -1;
    }
    // set every monitor that supports it; returns how many changed
    public static int Set(int pct) {
      int done = 0; var l = Open();
      try {
        foreach (var a in l) foreach (var m in a) {
          uint cur, max;
          if (GetVCPFeatureAndVCPFeatureReply(m.hPhysicalMonitor, 0x10, IntPtr.Zero, out cur, out max) && max > 0 &&
              SetVCPFeature(m.hPhysicalMonitor, 0x10, (uint)Math.Round(Math.Max(0, Math.Min(100, pct)) * max / 100.0))) done++;
        }
      } finally { Close(l); }
      return done;
    }
  }
}
'@

function Get-Bright {
  try {
    $b = Get-CimInstance -Namespace root/WMI -ClassName WmiMonitorBrightness -ErrorAction Stop | Select-Object -First 1
    if ($b) { return [int]$b.CurrentBrightness }
  } catch {}
  return [VolkanDeck.Ddc]::Get()
}
function Set-Bright([int]$v) {
  $n = 0
  try {
    foreach ($x in @(Get-CimInstance -Namespace root/WMI -ClassName WmiMonitorBrightnessMethods -ErrorAction Stop)) {
      Invoke-CimMethod -InputObject $x -MethodName WmiSetBrightness -Arguments @{ Timeout = [uint32]0; Brightness = [byte]$v } | Out-Null; $n++
    }
  } catch {}
  return $n + [VolkanDeck.Ddc]::Set($v)
}

# ---- media sessions (WinRT from Windows PowerShell 5.1) ----
$smtcOk = $false; $smtcErr = ''; $mgr = $null
function Await($op, [Type]$type) {
  $t = $script:asTask.MakeGenericMethod($type).Invoke($null, @($op))
  if (-not $t.Wait(3000)) { throw 'timeout' }
  $t.Result
}
try {
  Add-Type -AssemblyName System.Runtime.WindowsRuntime
  $script:asTask = ([System.WindowsRuntimeSystemExtensions].GetMethods() | Where-Object {
    $_.Name -eq 'AsTask' -and $_.GetParameters().Count -eq 1 -and $_.GetParameters()[0].ParameterType.Name -eq 'IAsyncOperation`1' })[0]
  $script:asRead = ([System.IO.WindowsRuntimeStreamExtensions].GetMethods() | Where-Object { $_.Name -eq 'AsStreamForRead' -and $_.GetParameters().Count -eq 1 })[0]
  $null = [Windows.Media.Control.GlobalSystemMediaTransportControlsSessionManager, Windows.Media.Control, ContentType = WindowsRuntime]
  $null = [Windows.Media.Control.GlobalSystemMediaTransportControlsSessionMediaProperties, Windows.Media.Control, ContentType = WindowsRuntime]
  $mgr = Await ([Windows.Media.Control.GlobalSystemMediaTransportControlsSessionManager]::RequestAsync()) ([Windows.Media.Control.GlobalSystemMediaTransportControlsSessionManager])
  $smtcOk = $true
} catch { $smtcErr = $_.Exception.Message }

function Get-Media {
  $cur = $mgr.GetCurrentSession()
  $curId = if ($cur) { $cur.SourceAppUserModelId } else { '' }
  $out = @()
  foreach ($s in $mgr.GetSessions()) {
    $p = $null
    try { $p = Await ($s.TryGetMediaPropertiesAsync()) ([Windows.Media.Control.GlobalSystemMediaTransportControlsSessionMediaProperties]) } catch {}
    $pb = $s.GetPlaybackInfo(); $tl = $s.GetTimelineProperties()
    $out += [pscustomobject]@{
      app = $s.SourceAppUserModelId
      title = if ($p) { [string]$p.Title } else { '' }
      artist = if ($p) { [string]$p.Artist } else { '' }
      status = [string]$pb.PlaybackStatus
      pos = $tl.Position.TotalSeconds
      dur = $tl.EndTime.TotalSeconds
      updated = $tl.LastUpdatedTime.ToUnixTimeMilliseconds()
      current = ($s.SourceAppUserModelId -eq $curId)
    }
  }
  return , $out
}
function Invoke-Media([string]$app, [string]$action) {
  foreach ($s in $mgr.GetSessions()) {
    if ($s.SourceAppUserModelId -ne $app) { continue }
    $op = switch ($action) {
      'play_pause' { $s.TryTogglePlayPauseAsync() }
      'play' { $s.TryPlayAsync() }
      'next' { $s.TrySkipNextAsync() }
      'prev' { $s.TrySkipPreviousAsync() }
      default { throw "unknown action $action" }
    }
    return [bool](Await $op ([bool]))
  }
  return $false
}
function Get-Art([string]$app, [string]$title, [string]$artist) {
  $stream = $null; $reader = $null
  try {
    $s = $mgr.GetSessions() | Where-Object { $_.SourceAppUserModelId -eq $app } | Select-Object -First 1
    if (-not $s) { return $null }
    $p = Await ($s.TryGetMediaPropertiesAsync()) ([Windows.Media.Control.GlobalSystemMediaTransportControlsSessionMediaProperties])
    if (-not $p.Thumbnail -or [string]$p.Title -cne $title -or [string]$p.Artist -cne $artist) { return $null }
    $null = [Windows.Storage.Streams.IRandomAccessStreamWithContentType, Windows.Storage.Streams, ContentType = WindowsRuntime]
    $stream = Await ($p.Thumbnail.OpenReadAsync()) ([Windows.Storage.Streams.IRandomAccessStreamWithContentType])
    if (-not $stream) { return $null }
    # 2026-12-26: PowerShell sees the WinRT stream as a bare COM object (no Size, no GetInputStreamAt), so every read
    # failed and the cover always came late from the internet. .NET's own adapter reads it.
    $reader = $script:asRead.Invoke($null, @($stream))
    $mem = New-Object System.IO.MemoryStream; $buf = New-Object byte[] 65536
    while (($n = $reader.Read($buf, 0, $buf.Length)) -gt 0) { $mem.Write($buf, 0, $n); if ($mem.Length -gt 8MB) { return $null } }
    if ($mem.Length -eq 0) { return $null }
    return [Convert]::ToBase64String($mem.ToArray())
  } catch { return $null }
  finally {
    if ($reader) { try { $reader.Dispose() } catch {} }
    if ($stream) { try { $stream.Dispose() } catch {} }
  }
}

[Console]::Out.WriteLine('{"ready":true,"smtc":' + ($(if ($smtcOk) { 'true' } else { 'false' })) + '}')
[Console]::Out.Flush()
$served = 0
while ($true) {
  $line = [Console]::In.ReadLine()
  if ($null -eq $line) { break }
  # 2026-12-11: polled every second for hours; WinRT wrappers are freed only by a full collection
  if ((++$served % 300) -eq 0) { [GC]::Collect(); [GC]::WaitForPendingFinalizers(); [GC]::Collect() }
  $res = @{ ok = $false }
  try {
    $q = $line | ConvertFrom-Json
    $res.id = $q.id
    switch ($q.op) {
      'media' { if (-not $smtcOk) { throw "smtc: $smtcErr" }; $res.r = Get-Media }
      'art' { if (-not $smtcOk) { throw "smtc: $smtcErr" }; $res.r = Get-Art $q.app $q.title $q.artist }
      'mctl' { if (-not $smtcOk) { throw "smtc: $smtcErr" }; $res.r = Invoke-Media $q.app $q.action }
      'vol' { $res.r = @{ vol = [VolkanDeck.Audio]::GetVolume(); mute = [VolkanDeck.Audio]::GetMute(); mic = [VolkanDeck.Audio]::GetMicMute() } }
      'setmicmute' { $res.r = [VolkanDeck.Audio]::SetMicMute([bool]$q.v) }
      'appvol' { $res.r = [VolkanDeck.Mixer]::App([string[]]@($q.names), $(if ($null -eq $q.v) { -1 } else { [int]$q.v })) }
      'outs' { $def = [VolkanDeck.Mixer]::DefaultId(); $res.r = @([VolkanDeck.Mixer]::Outputs() | ForEach-Object { @{ id = $_[0]; name = $_[1]; def = ($_[0] -eq $def) } }) }
      'setout' { $res.r = [VolkanDeck.Mixer]::SetOutput([string]$q.id) }
      'setvol' { [VolkanDeck.Audio]::SetVolume([int]$q.v); $res.r = $true }
      'setmute' { [VolkanDeck.Audio]::SetMute([bool]$q.v); $res.r = $true }
      'bright' { $res.r = Get-Bright }
      'setbright' { $res.r = Set-Bright ([int]$q.v) }
      default { throw "unknown op $($q.op)" }
    }
    $res.ok = $true
  } catch { $res.error = $_.Exception.Message }
  [Console]::Out.WriteLine(($res | ConvertTo-Json -Compress -Depth 5))
  [Console]::Out.Flush()
}
