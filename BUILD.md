# Rebuild and review

Use a checkout of https://github.com/tinkerglass-org/tinkerglass at the exact commit `75583543e84d915525330f832f05e60b9a829684`, Node.js 24, pnpm 12.23.0 (core lockfile), and Android NDK r27d. Follow the SDK's build prerequisites. From the core checkout:

```sh
pnpm install --frozen-lockfile
pnpm tg dev check --json --strict --target=n3 --firmware=01.00.1500 --dir=/path/to/mod
pnpm tg dev pack --platform zv300 --dir=/path/to/mod
pnpm tg dev check --json --strict --target=n3 --firmware=01.00.1500 --release=out/tinkerglass-mod-zv300.zip
```

No device is needed for any build step. The mod sources, manifest, generated TGF atlases and original title mask are in this repository. The reusable release workflow is pinned to the same commit. The 0.2.2 generic alpha release uses the pinned core/SDK and excludes all personal wallpaper assets. Preserve the 0.2.1 artifact and legacy 0.1.0 release. The native code and generated assets are included; no device is needed. ZIP container metadata can vary; compare per-file SHA-256 and size in release.json. Do not treat a successful checker as catalogue approval, electrical safety certification or universal compatibility.

To verify generated assets without a device:

```sh
python -m pip install -r requirements-build.txt
python validate-i18n.py
python tools/generate-assets.py
```

`--write` regenerates the corresponding outputs after a deliberate change; first review all six language variants, source literals, UTF-8/glyph coverage, width, placeholders, fallback and menu layout. The title mask is original typography, not a movie logo or screenshot. JPEG configuration headers are committed and use scalar/no-SIMD, no arithmetic coding, libjpeg ABI 62; the SDK builds only the manifest-selected sources.


For the host-only checks, see [tests/README.md](tests/README.md). The original 121 glyph entries and bitmaps per font are preserved verbatim; bounded role-specific Noto CJK SC and Latin additions cover the six-language catalogue. The atlas generator may render different raster pixels on hosts with a different font rasterizer; do not replace the preserved atlases merely to match a new host.
