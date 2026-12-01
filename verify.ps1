$clsid = '{71544241-0001-0000-0000-000000000001}'
Write-Host '=== CLSID key ==='
if (Test-Path "Registry::HKEY_CLASSES_ROOT\CLSID\$clsid") { Write-Host 'PRESENT' } else { Write-Host 'MISSING' }
Write-Host '=== InprocServer32 ==='
$ip = "Registry::HKEY_CLASSES_ROOT\CLSID\$clsid\InprocServer32"
if (Test-Path $ip) {
    Write-Host ('default         = [' + (Get-ItemProperty $ip).'(default)' + ']')
    Write-Host ('ThreadingModel  = [' + (Get-ItemProperty $ip).ThreadingModel + ']')
} else { Write-Host 'MISSING' }
Write-Host '=== Approved ==='
$ap = 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Shell Extensions\Approved'
$av = (Get-ItemProperty $ap).GetValue($clsid)
Write-Host ('value = [' + $av + ']')
Write-Host '=== ShellServiceObjects ==='
$sso = "HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\ShellServiceObjects\$clsid"
if (Test-Path $sso) { Write-Host ('PRESENT default=[' + (Get-ItemProperty $sso).'(default)' + ']') } else { Write-Host 'MISSING' }