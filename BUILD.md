# Rebuild and review

Use a checkout of https://github.com/tinkerglass-org/tinkerglass at the exact commit `225afd69600212cc01c75268bb93a778d896824b`, Node.js 24, pnpm 12.23.0 (core lockfile), and Android NDK r27d. Follow the SDK's build prerequisites. From the core checkout:

```sh
pnpm install --frozen-lockfile
pnpm tg dev check --json --strict --target=n3 --firmware=01.00.0900 --dir=/path/to/mod
pnpm tg dev pack --platform zv300 --dir=/path/to/mod
pnpm tg dev check --json --strict --target=n3 --firmware=01.00.0900 --release=out/tinkerglass-mod-zv300.zip
```

No device is needed for any build step. The mod sources, manifest, generated TGF atlases and original title mask are in this repository. The build-only reusable workflow is pinned to the same commit; it has read-only permissions and no release publication/announcement. It has not yet run on GitHub Actions. ZIP container metadata can vary; compare per-file SHA-256 and size in release.json. Do not treat a successful checker as catalogue approval, electrical safety certification or universal compatibility.

To verify generated assets without a device:

```sh
python -m pip install -r requirements-build.txt
python validate-i18n.py
python tools/generate-assets.py
```

`--write` regenerates the corresponding outputs after a deliberate change; first review all four language variants, source literals, UTF-8/glyph coverage, width, placeholders, fallback and menu layout. The title mask is original typography, not a movie logo or screenshot. JPEG configuration headers are committed and use scalar/no-SIMD, no arithmetic coding, libjpeg ABI 62; the SDK builds only the manifest-selected sources.
