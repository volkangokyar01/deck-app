# Independent from the media helper: a slow SMTC call cannot block network samples.
param([int]$ParentId = 0)
[Console]::OutputEncoding = [Text.UTF8Encoding]::new($false)
# The process that owns the foreground window: the in-game FPS card shows that process (2026-10-12)
Add-Type -Namespace GameDeck -Name Fg -MemberDefinition @'
[DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
[DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr hWnd, out uint pid);

[StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
[StructLayout(LayoutKind.Sequential)] public struct MONITORINFO { public int cb; public RECT mon, work; public uint flags; }
[DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr hWnd, out RECT r);
[DllImport("user32.dll")] static extern IntPtr MonitorFromWindow(IntPtr hWnd, uint flags);
[DllImport("user32.dll")] static extern bool GetMonitorInfo(IntPtr mon, ref MONITORINFO mi);
[DllImport("kernel32.dll")] static extern IntPtr OpenProcess(uint access, bool inherit, uint pid);
[DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
[DllImport("kernel32.dll", CharSet = CharSet.Unicode)] static extern bool QueryFullProcessImageName(IntPtr h, uint flags, System.Text.StringBuilder sb, ref uint size);
// covers its whole monitor (borderless or exclusive full screen)
public static bool Full(IntPtr w) {
  RECT r; MONITORINFO mi = new MONITORINFO(); mi.cb = Marshal.SizeOf(typeof(MONITORINFO));
  if (!GetWindowRect(w, out r) || !GetMonitorInfo(MonitorFromWindow(w, 2), ref mi)) return false;
  return r.L <= mi.mon.L && r.T <= mi.mon.T && r.R >= mi.mon.R && r.B >= mi.mon.B;
}
// only the file name of the program is asked for (limited query right); its memory is never opened
public static string PathOf(uint pid) {
  IntPtr h = OpenProcess(0x1000, false, pid); if (h == IntPtr.Zero) return "";
  try { var sb = new System.Text.StringBuilder(1024); uint n = 1024; return QueryFullProcessImageName(h, 0, sb, ref n) ? sb.ToString() : ""; } finally { CloseHandle(h); }
}
'@
$lastFg = [uint32]0; $fgPath = ''
# 2026-12-11: stdin is not used, so a closed pipe never ends this loop (a write to it fails silently). When the app
# goes away without stopping it (crash, ended from Task Manager) the helper quits by itself instead of staying open.
$parent = $null
if ($ParentId -gt 0) { try { $parent = [Diagnostics.Process]::GetProcessById($ParentId) } catch { exit } }
while ($true) {
  if ($parent -and $parent.HasExited) { break }
  try {
    $counters = @{}
    foreach ($nic in [Net.NetworkInformation.NetworkInterface]::GetAllNetworkInterfaces()) {
      if ($nic.OperationalStatus -ne 'Up' -or $nic.NetworkInterfaceType -eq 'Loopback') { continue }
      try {
        $s = $nic.GetIPStatistics()
        $counters[$nic.Id] = @{ down = $s.BytesReceived; up = $s.BytesSent }
      } catch {} # unsupported virtual adapters must not hide the remaining interfaces
    }
    $fg = [uint32]0
    $full = $false
    try {
      $w = [GameDeck.Fg]::GetForegroundWindow()
      [void][GameDeck.Fg]::GetWindowThreadProcessId($w, [ref]$fg)
      $full = [GameDeck.Fg]::Full($w)
      if ($fg -ne $lastFg) { $fgPath = [GameDeck.Fg]::PathOf($fg); $lastFg = $fg }   # game mode (2026-12-26)
    } catch {}
    [Console]::Out.WriteLine((@{ nics = $counters; fg = $fg; full = $full; path = $fgPath } | ConvertTo-Json -Compress -Depth 4))
    [Console]::Out.Flush()
  } catch {}
  Start-Sleep -Milliseconds 1000
}
