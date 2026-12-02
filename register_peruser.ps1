$ErrorActionPreference = 'Stop'
$clsid = '{71544241-0001-0000-0000-000000000001}'
$dll   = 'C:\System\Code\3-Satriazoid\Apps\Qtabbar\bin\QTTabBarLite.dll'

# Per-user registration: HKCU\Software\Classes merges into HKCR per-user, no admin needed.
$base = "HKCU:\Software\Classes\CLSID\$clsid"
New-Item -Path $base -Force | Out-Null
Set-ItemProperty -Path $base -Name '(default)' -Value 'QTTabBarLite Shell Extension'
New-Item -Path "$base\InprocServer32" -Force | Out-Null
Set-ItemProperty -Path "$base\InprocServer32" -Name '(default)' -Value $dll
Set-ItemProperty -Path "$base\InprocServer32" -Name 'ThreadingModel' -Value 'Apartment'

# Browser Helper Object = the load path Explorer uses to instantiate + SetSite per window.
$bho = "HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\$clsid"
New-Item -Path $bho -Force | Out-Null
Set-ItemProperty -Path $bho -Name '(default)' -Value 'QTTabBarLite'
Remove-ItemProperty -Path $bho -Name 'NoExplorer' -ErrorAction SilentlyContinue

# ShellServiceObjects (per-user): File Explorer instantiates this and calls IShellService::SetServices.
$sso = "HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\ShellServiceObjects\$clsid"
New-Item -Path $sso -Force | Out-Null
Set-ItemProperty -Path $sso -Name '(default)' -Value $clsid

# Also make sure it is Approved (per-user copy of the approved list is honored too).
$ap = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Shell Extensions\Approved'
New-Item -Path $ap -Force | Out-Null
Set-ItemProperty -Path $ap -Name $clsid -Value 'QTTabBarLite'

Write-Host '=== Per-user registration written ===' -ForegroundColor Green
Write-Host ('CLSID default      : ' + (Get-Item $base).GetValue(''))
Write-Host ('InprocServer32     : ' + (Get-Item "$base\InprocServer32").GetValue(''))
Write-Host ('ThreadingModel     : ' + (Get-Item "$base\InprocServer32").GetValue('ThreadingModel'))
Write-Host ('BHO key present    : ' + (Test-Path $bho))
Write-Host ('Approved present   : ' + (Test-Path $ap))

# --- Context-menu handler: right-click folder -> "Open in new tab" (per-user) ---
$mclsid = '{71544241-0002-0000-0000-000000000002}'
$mbase = "HKCU:\Software\Classes\CLSID\$mclsid"
New-Item -Path $mbase -Force | Out-Null
Set-ItemProperty -Path $mbase -Name '(default)' -Value 'QTTabBarLite New Tab'
New-Item -Path "$mbase\InprocServer32" -Force | Out-Null
Set-ItemProperty -Path "$mbase\InprocServer32" -Name '(default)' -Value $dll
Set-ItemProperty -Path "$mbase\InprocServer32" -Name 'ThreadingModel' -Value 'Apartment'

$cmTargets = @(
    'HKCU:\Software\Classes\Directory\shellex\ContextMenuHandlers\QTTabBarLite',
    'HKCU:\Software\Classes\Folder\shellex\ContextMenuHandlers\QTTabBarLite',
    'HKCU:\Software\Classes\Directory\Background\shellex\ContextMenuHandlers\QTTabBarLite'
)
foreach ($t in $cmTargets) {
    New-Item -Path $t -Force | Out-Null
    Set-ItemProperty -Path $t -Name '(default)' -Value $mclsid
}

Write-Host ('Menu CLSID present : ' + (Test-Path "Registry::HKEY_CLASSES_ROOT\CLSID\$mclsid\InprocServer32"))
Write-Host ('Menu handler (Dir) : ' + (Test-Path 'Registry::HKEY_CLASSES_ROOT\Directory\shellex\ContextMenuHandlers\QTTabBarLite'))
