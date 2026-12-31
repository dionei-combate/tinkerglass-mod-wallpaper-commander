# Release notes — 0.1.0 (alpha)

## New localized hub and application identity

- Technical ID `wallpaper_commander` and one native menu entry. The internal hub has five operations: Gallery, Restore DJI wallpaper, Keep screen awake, Language and About. English (United States) is the default, with Brazilian Portuguese, Spanish and French available. One OK commits the chosen language, and malformed preference files are preserved.
- Read-only DJI Gallery discovery on microSD; still JPEG/PNG/WebP/BMP images and bounded conversion where supported. Original card contents remain intact. No moving wallpaper, video-background or file deletion functionality.
- Original NC01 icon, six synthetic laboratory UI screenshots, public author `Dionei de Oliveira (Combate FPV)`, silent About presentation and text-only social links.

## Validation evidence

- Target: DJI Goggles N3 (`zv300`), firmware `01.00.0900`, Tinkerglass `0.5.0-dev-225afd69`, SDK `1.10.0`. Core source pinned to commit `225afd69600212cc01c75268bb93a778d896824b`.
- Offline: strict official source and release checks 0 errors/0 warnings; generated assets and four-language catalogue verified; host synthetic fixture showed six decoded thumbnails, one-OK locale persistence across all four languages, safe cancellation and malformed preference preservation. Planner simulation retained the six other mod identities and replaced only the old prototype ID. Selected core planner/install tests: 43 passed, 0 failed, 20 platform-dependent skipped.
- Physical supervised bench validation on 31 December 2026: 0.1.0 installed successfully on one N3, new ID and author metadata verified, session healthy 8/8, old prototype removed from the installed set while keeping its preserved data, six other mods retained. The microSD remained unchanged. Existing Background slot backup verified and released through the official panel before ID replacement. The creator confirmed all requested functions worked.
- Known private-test archive: `Wallpaper-Commander-0.1.0-N3-private-test.zip`, 790887 bytes, SHA-256 `0689630449E5F5A367BDE81372FA35AC2A6DA55EF0C442A083A20DF166917235`. ZIP metadata may vary on rebuild; this digest identifies the precise validated private-test artifact, not a promise of identical container bytes on every build.

## Limits and safety

Alpha, bench use outside flight. No universal compatibility claim; no DJI endorsement or official Tinkerglass catalogue approval. The three guarded cross-mod integrations with Background and QoL need maintainer review because there is no documented public mod-to-mod SDK API. The upstream catalogue brick-safety policy treats such writes outside SDK-owned paths as blockers; read-only hardcoded SD discovery paths also require compatibility review. No firmware writes, SD writes, boot hooks or network connections. All user photos/movies are excluded from this source and release.

If replacing the prior prototype, use one complete-set review: old prototype removed, new `wallpaper_commander` added, unrelated mods retained, no purge. Preserve old data and backup; restore DJI and verify the old Background custom slot has safely been released via its official controls if needed. Do not force cross-ID data adoption or manually remove device files.