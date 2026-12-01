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
Write-Host ('HKCR resolves CLSID: ' + (Test-Path "Registry::HKEY_CLASSES_ROOT\CLSID\$clsid\InprocServer32"))
