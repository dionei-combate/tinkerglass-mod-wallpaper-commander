# Wallpaper Commander

**Your goggles. Your gallery. Your wallpaper.**

A dedicated on-device static wallpaper manager for DJI Goggles N3, built for the TinkerGlass community. Browse photos directly on your microSD, preview them and personalize your goggles without reconnecting to a computer each time.

**0.2.2 · Alpha community release · DJI Goggles N3 · Firmware 01.00.1500**

The physically validated legacy release [0.1.0 for 01.00.0900](https://github.com/dionei-combate/tinkerglass-mod-wallpaper-commander/releases/tag/v0.1.0) is preserved; this is a separate development line with the same mod ID.

![Wallpaper Commander gallery, laboratory preview](screenshots/02-gallery.png)

Developed by **Dionei de Oliveira (Combate FPV)**. Independent community software, not affiliated with, authorized by or endorsed by DJI.

## Features

- Browse still photos from DJI Gallery (`DCIM` and exact two-/three-digit `MEDIA` folders at root or under DCIM).
- Preview JPEG, PNG, WebP and BMP stills; automatically normalize decodable incompatible images to 1920×1080 baseline JPEG 4:4:4. Preserve aspect ratio and valid EXIF orientation. Apply only after explicit confirmation.
- Mark content-based favorites, sort by name or newest date, and filter to favorites.
- See original dimensions and compatibility before applying; unsupported images never offer Apply.
- Restore the original DJI wallpaper at any time.
- Optionally keep the screen awake through compatible QoL 0.4.0.
- Choose English (United States, default), Português do Brasil, Español, Français, Deutsch or 简体中文 (Simplified Chinese). One OK saves your language; BACK returns to the localized hub.
- Native TinkerGlass UI, current theme, and concise About using the owner-approved embroidered crest and one brief silent orbit of the old visual drone, returning to static, wholly transparent About background and native typography.

Your microSD is always accessed **read-only**. Wallpaper Commander never creates directories, renames, moves, deletes or writes SD media. Videos and unsupported file types are not listed. No wallpapers are bundled in the generic release; a separately authorized private package can provide a local read-only collection, never copied to microSD. Images with malformed metadata, unrecognized color profiles or dimensions beyond bounded native decoder limits fail closed. Recognized sRGB and valid EXIF rotations are handled automatically. Source input is capped at 8 MiB; JPEG dimensions up to 8192 per side and 24 Mi pixels (progressive limit 3 Mi pixels), other formats up to 4096 per side and 4 Mi pixels, output up to 4 MiB. The resource-bounded conversion can refuse unusually large/complex files. The mod does not modify DJI firmware, open network connections or start automatically.

## Compatibility and validation

| Component | Candidate target |
| --- | --- |
| Goggles | DJI Goggles N3 (`zv300`) |
| DJI firmware | `01.00.1500` |
| Tinkerglass core | `0.5.0-dev-75583543` |
| Mod SDK | `1.11.0` |
| Background / QoL | `4.8.0` / `0.4.0` |

Version 0.2.2 was checked using the official SDK compatibility profile and installed in a supervised bench session on one N3 running the specified core and firmware. This does not guarantee compatibility on other devices or firmware versions. The 0.1.0 and 0.2.1 releases are preserved. See [release notes](RELEASE-NOTES.md) and [QA](QA-0.2.2.md).

## Use

1. Insert a microSD containing compatible photographs in DJI Gallery.
2. Open Gallery directly from the TinkerGlass Home card/status row, or select Gallery, Restore, Keep Awake, Language or About directly from Mods → Wallpaper Commander. There is no repeated Open entry or second hub; the native console page exposes the five actions and each app returns to DJI when closed. This manifest uses Brazilian Portuguese labels on the official Mods page; each launched feature uses the saved one of six UI languages.
3. Select Gallery, navigate the thumbnails and open a photo. UP on the first gallery row opens Options: source, name/date sorting and all/favorites filter. RIGHT in the photo preview toggles its favorite status. Confirm application of a static wallpaper only when offered. On success the app closes to let Background’s official live refresh show the chosen image. No restart is requested.
4. Use Restore DJI wallpaper to return to the stock appearance; use Language to select the internal interface language.

Use only in a supervised bench environment, outside flight operations. Do not migrate the old experimental mod ID and the new ID simultaneously. Back up existing configurations/media, restore the DJI background, and follow the verified complete-set review before replacing an older experimental install. Prior mod data must not be purged. The mod keeps up to 32 verified owned derivative copies; no source media is deleted or copied to SD.

## Interface previews

These screenshots are actual 1240×940 host-rendered UI frames from the baseline and updated 0.2.2 gallery, options, preview and transparent About, from synthetic laboratory fixtures, **not photographs of the physical device or a personal gallery**. Gallery artwork is original procedural QA imagery, not shipped as a wallpaper collection.

| English menu | Language selector |
| --- | --- |
| Legacy hub (not in current menu) | ![Baseline language menu (0.2.0)](screenshots/03-language.png) |
| Brazilian Portuguese menu | Restore DJI wallpaper |
| Choose the five feature rows on the official Mods page | ![Restore DJI](screenshots/05-restore.png) |

![About screen](screenshots/06-about.png)

## Português do Brasil

Gerencie papéis de parede estáticos no DJI Goggles N3 diretamente pelo cartão microSD. A Galeria usa somente as fotos da galeria DJI em DCIM e pastas DJI de dois/três dígitos seguidos por MEDIA, na raiz ou sob DCIM. O cartão é acessado exclusivamente para leitura; os arquivos originais permanecem intactos. Na Galeria, CIMA na primeira linha abre Opções (origem, nome/data, todas/favoritas); DIREITA na prévia marca ou remove favorito. A resolução original e a compatibilidade são exibidas antes da aplicação. A coleção privada, se fornecida em pacote local separado, nunca é gravada no cartão. O menu interno pode ser alterado para Português do Brasil em Idioma, pressionando OK uma vez para salvar. O módulo também permite restaurar o fundo DJI e, opcionalmente, manter a tela ativa pelo QoL compatível.

A versão 0.1.0 permanece disponível para o firmware 01.00.0900. A versão anterior 0.2.1 foi validada em bancada para o firmware 01.00.1500. Esta versão 0.2.2 foi validada pelo checker oficial e instalada em bancada supervisionada no N3 do autor; isso não garante compatibilidade universal. Inclui seis idiomas, incluindo alemão e chinês simplificado. Não constitui aprovação oficial da DJI ou do catálogo Tinkerglass.

## Build, contribution and safety review

The project is licensed under AGPL-3.0-or-later. See [BUILD.md](BUILD.md), [PROVENANCE.md](PROVENANCE.md), [NOTICE](NOTICE) and [LICENSE](LICENSE). The sole translation source is `wc_i18n_catalog.json`; every visible message must have all six translations and matching placeholders. Run the catalogue and asset validation before proposing changes.

Public source sharing is for community review. Guarded interactions with the existing Background and QoL mods are not a documented public mod-to-mod SDK API. The official [brick-safety notes](https://github.com/tinkerglass-org/tinkerglass-mods/blob/main/.github/skills/mod-review/references/brick-safety.md) classify writes outside SDK-owned paths as catalogue blockers. Hardcoded device paths used for read-only SD discovery also require maintainer compatibility review. These issues must be reviewed and resolved before claiming acceptance into the official catalogue. A successful checker does not substitute for that review.

## Creator

**Dionei de Oliveira (Combate FPV)** · Vitória, Espírito Santo, Brazil  
Project Creator & Technical Product Lead

- [YouTube — COMBATE FPV](https://www.youtube.com/@combatefpv)
- [Instagram — COMBATE FPV](https://www.instagram.com/combatefpv/)

The About signature uses Dionei de Oliveira. Thanks to Tinkerglass and its credited foundations, Toolya and Natartos; upstream notices are preserved. The mod does not access these sites.

Arbitrary filenames outside the UI glyph catalogue may use fallback characters. The generic release includes no personal wallpaper collection.
