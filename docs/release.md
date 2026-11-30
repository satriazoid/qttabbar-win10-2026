# Release — Phase 5

## Isi paket
```
QTTabBarLite-<ver>.zip
├─ QTTabBarLite.dll
├─ QTTabBarLiteConfig.xml
├─ install.bat
├─ uninstall.bat
└─ README.md
```

## install.bat (isi target)
```
@echo off
regsvr32 /s "%~dp0QTTabBarLite.dll"
taskkill /f /im explorer.exe
start "" explorer.exe
```
## uninstall.bat
```
@echo off
regsvr32 /s /u "%~dp0QTTabBarLite.dll"
taskkill /f /im explorer.exe
start "" explorer.exe
```

## Sign (opsional)
- **(a) Unsigned** — internal testing. Pilih ini untuk v1.
- **(b) Self-signed** — `signtool sign /f cert.pfx /p PASS /fd sha256 /tr <ts> QTTabBarLite.dll` → masih SmartScreen warning.
- **(c) Cert resmi** — EV/PKCS12 chain. Untuk distribusi publik.

## Checklist rilis
- [ ] Build Release x64 + Win32
- [ ] `dumpbin /exports` = 4 export
- [ ] `TESTPLAN.md` semua PASS
- [ ] install.bat di mesin bersih → DLL ter-load
- [ ] Catat SHA256: `certutil -hashfile QTTabBarLite.dll SHA256`
- [ ] Zip + tulis release notes
```
