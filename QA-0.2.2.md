# Wallpaper Commander 0.2.2 — release QA

Target: DJI Goggles N3 zv300, 01.00.1500; core 75583543, SDK 1.11.0.
The release derives from final R5 source and generic BASE; native source and assets unchanged, public metadata/docs updated for clarity. The owner-provided personal collection is not distributed.

## Offline verification (final R5)
- Official strict source and release checks: zero errors, zero warnings for 1500; 0900 rejected.
- 1,316 original frame geometry, alpha, cancel, fallback and state checks; 174 exact alpha frame correlations.
- 6,036 malformed alpha/JPEG parser and bounded resource controls under ASan/UBSan, including 3,000 mutated packets.
- 1,052 integrated gallery/favorites/worker/joystick/collection/UI checks, 6 languages and 3 theme palettes; empty and filtered-empty states checked.
- 144 runtime transaction tests plus 2,000 mutated runtime indices; 112 SD/gallery tests under sanitizers.
- 147 catalogue keys, six locales, five glyph roles, native menu routes.
- BASE SHA-256 before public metadata update: 99777a3962621a3f85167c0712c12fe8bcbe45c78d229fdd5a3241bf574e582e. Native ELF SHA-256: 12cae3fb623d786bcb9227bfd2cf0bea3ed00f9f4095df89d8f3c63ca918376d.

## Bench and limitations
An owner-only R5 package with the same native executable was installed on one N3 running the target core/firmware. Native Mods menu, Gallery and About were observed. Core and official mods were preserved. Hardware behavior depends on actual firmware, device, media and other mods; this report does not claim universal support or sustained 30 fps on every N3. Use on a supervised bench. The generic source and release exclude private wallpapers and device logs. Compatibility checker success does not constitute approval by DJI or the official TinkerGlass catalogue.
