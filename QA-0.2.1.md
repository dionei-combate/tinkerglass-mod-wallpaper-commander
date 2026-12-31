# 0.2.1 — Private bench candidate
- 117 keys × 6 locales = 702 translations. Existing 456 values match 0.2.0 byte-for-byte; en-US default. Added de-DE and zh-CN, autonym selector six choices. No hardware access.
- Glyph catalogue, placeholder parity, actual role-based coverage and 1140-pixel width gate PASS. Original 121 glyph entries and bitmaps per font unchanged; 250 new CJK characters, six added Latin characters. Total five atlases 747,243 bytes.
- Host runtime 144 checks, 2,000 mutated index inputs under ASan/UBSan, six locale persistence, core/dependency/index, transactions, rollback/restore, QoL, SD filter. Leak detection disabled under sandbox. PASS.
- Source and built release official strict checker: 1500 0 errors, 0 warnings. 0900 rejected as expected. Pinned core 225afd69600212cc01c75268bb93a778d896824b; SDK 1.10.0, Android NDK r27d, ARM64.
- Official pack warnings []; 2,235,407 B total files (<3 MiB). CRC clean. ZIP SHA256 f43b0d06de98f88fb6798ae8fb81ad07663782ca6d242b96047c3b1583731eb0.
- Initial implementation host rendered selector, German/Chinese hub and Chinese About visually inspected; optimized candidate keeps identical font metrics and bitmap pixels for each used role, using fewer duplicate glyphs. Original screenshots are baseline references, not evidence of physical test.
- Earlier same-source codec regression: 74 media checks PASS; final repeat recorded separately.
- 1500 physical validation remains outstanding; no publication or device interaction. Still requires guarded cross-module integration scrutiny before public catalogue acceptance. Use only supervised bench test after exact prerequisites verification, never during flight.
