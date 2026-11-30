# QTTabBarLite — Docs

Indeks dokumen alur project. Baca berurutan agar tidak lepas dari konteks.

| # | Dokumen | Isi |
|---|---|---|
| 1 | [prd.md](prd.md) | Kebutuhan produk, keputusan arsitektur terkunci, FR/NFR, non-goals |
| 2 | [architecture.md](architecture.md) | Peta file, identitas COM, alur load, message flow, state global |
| 3 | [roadmap.md](roadmap.md) | 6 phase, status, definition of done, blocker |
| 4 | [build.md](build.md) | Prasyarat toolchain, perintah cmake, verifikasi export |
| 5 | [known-issues.md](known-issues.md) | Batasan v1 (KI-1..KI-8) |
| 6 | [release.md](release.md) | Paket zip, install/uninstall.bat, sign, checklist |

Dokumen uji: [../TESTPLAN.md](../TESTPLAN.md).

## Ringkas status
- Phase 0–2: kode selesai, belum compile (toolchain absent).
- Phase 3: selesai (config <5KB + parser manual).
- Phase 4: checklist siap, butuh VM + DLL build.
- Phase 5: template install/sign siap, butuh DLL build.

## Aturan kerja
- Jangan ubah keputusan arsitektur tanpa revisi `prd.md` §3.
- Phase hanya selesai bila compile exit 0 + Verify lolos.
