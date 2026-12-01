Add-Type @'
using System;
using System.Runtime.InteropServices;
public class L {
  [DllImport("kernel32.dll", CharSet=CharSet.Unicode, SetLastError=true)]
  public static extern IntPtr LoadLibrary(string p);
}
'@
$h = [L]::LoadLibrary("C:\System\Code\3-Satriazoid\Apps\Qtabbar\bin\QTTabBarLite.dll")
Write-Host ("LoadLibrary handle = 0x{0:X}" -f $h.ToInt64())
if ($h -eq [IntPtr]::Zero) { Write-Host ("Win32 err = " + [Runtime.InteropServices.Marshal]::GetLastWin32Error()) }
