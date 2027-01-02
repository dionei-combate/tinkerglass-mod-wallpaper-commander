# Offline tests for the 1500 port

Run on a Linux host, never point at goggles. Prepare fresh isolated fixture directories for the expected SDK paths beneath a temporary root. These tests never mount SD cards or operate connected devices. The test executable uses TG_HOST mapping. Generate small synthetic JPEG/PNG/WebP/BMP samples and malformed/animated/EXIF fixtures. See test_runtime1500.c and test_media.c for the expected inputs, and the private delivery QA report for exact results.

The official firmware checker additionally needs the pinned Tinkerglass checkout and the compiled candidate. See BUILD.md. The host test of the guarded transactions may use ASan and UBSan; LeakSanitizer cannot run under some sandboxes, so document the fact if disabled. Media uses the actual vendored Wuffs and libjpeg sources with UBSan. Validate the preserved locale catalog with validate-i18n.py.

The general upstream planner/compatibility tests are independent of this mod; simulated-ADB integration tests also require the ability to create local sockets. Passing host checks does not substitute for physical hardware validation.

## 0.2.2 additions

`test_gallery_features.c` exercises the actual host UI, content-based favorites, atomic persistence, invalid/symlink database handling, file rename, filter/sort, joystick navigation, worker metadata and decoding, read-only collection source and deterministic screenshots in all six languages. `test_about_static.c` checks deterministic nonanimated drawing and text bounds. `check_private_jpeg.c` is a separate offline Wuffs full-decode helper for precisely twenty already-authorized private files, and embeds no assets; never point it at unrelated files or redistribute the input collection.
