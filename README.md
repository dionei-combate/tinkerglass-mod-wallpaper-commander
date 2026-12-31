# Wallpaper Commander

**A local wallpaper manager for DJI Goggles N3**, built for the Tinkerglass community. Browse photos directly on your microSD, preview them and personalize your goggles without reconnecting to a computer each time.

**0.1.0 · Alpha · DJI Goggles N3 · Tested on one device**

![Wallpaper Commander gallery, laboratory preview](screenshots/02-gallery.png)

Developed by **Dionei de Oliveira (Combate FPV)**. Independent community software, not affiliated with, authorized by or endorsed by DJI.

## Features

- Browse still photos from DJI Gallery (`DCIM` and standard `100–999MEDIA` folders).
- Preview compatible JPEG, PNG, WebP and BMP images and apply a static wallpaper after explicit confirmation.
- Restore the original DJI wallpaper at any time.
- Optionally keep the screen awake through compatible QoL 0.2.0.
- Choose English (United States), Português do Brasil, Español or Français. One OK saves your language; BACK returns to the localized hub.
- Silent cinematic About screen with project details and creator information.

Your microSD is always accessed **read-only**. Wallpaper Commander never creates directories, renames, moves, deletes or writes SD media. Videos and unsupported file types are not listed. No wallpapers are bundled. Images with unsupported metadata or dimensions fail closed. The mod does not modify DJI firmware, open network connections or start automatically.

## Compatibility and validation

| Component | Tested target |
| --- | --- |
| Goggles | DJI Goggles N3 (`zv300`) |
| DJI firmware | `01.00.0900` |
| Tinkerglass core | `0.5.0-dev-225afd69` |
| Mod SDK | `1.10.0` |
| Background / QoL | `4.7.0` / `0.2.0` |

Version 0.1.0 was installed and tested in a supervised bench session on the creator's physical DJI Goggles N3 on 31 December 2026. The new mod ID and author metadata were verified, the session reported 8/8 healthy components, six other mods were retained, and the creator confirmed: all requested functions worked. The microSD was preserved. This is a single-device validation, **not universal compatibility, official approval or a guarantee against defects**. The release remains alpha. See [release notes](RELEASE-NOTES.md) for scope and safety limitations.

## Use

1. Insert a microSD containing compatible photographs in DJI Gallery.
2. Open **Wallpaper Commander** from the Tinkerglass Mods page.
3. Select Gallery, navigate the thumbnails and open a photo. Confirm application of a static wallpaper when offered.
4. Use Restore DJI wallpaper to return to the stock appearance; use Language to select the internal interface language.

Use only in a supervised bench environment, outside flight operations. Do not migrate the old experimental mod ID and the new ID simultaneously. Back up existing configurations/media, restore the DJI background, and follow the verified complete-set review before replacing an older experimental install. Prior mod data must not be purged.

## Interface previews

These screenshots are actual 1240×940 host-rendered UI frames from a synthetic laboratory fixture, **not photographs of the physical device or a personal gallery**. Gallery artwork is original procedural QA imagery, not shipped as a wallpaper collection.

| English menu | Language selector |
| --- | --- |
| ![English menu](screenshots/01-menu-en.png) | ![Four languages](screenshots/03-language.png) |
| Brazilian Portuguese menu | Restore DJI wallpaper |
| ![Portuguese menu](screenshots/04-menu-pt.png) | ![Restore DJI](screenshots/05-restore.png) |

![About screen](screenshots/06-about.png)

## Português do Brasil

Gerencie papéis de parede estáticos no DJI Goggles N3 diretamente pelo cartão microSD. A Galeria usa somente as fotos da galeria DJI em DCIM e subpastas 100–999MEDIA. O cartão é acessado exclusivamente para leitura; os arquivos originais permanecem intactos. O menu interno pode ser alterado para Português do Brasil em Idioma, pressionando OK uma vez para salvar. O módulo também permite restaurar o fundo DJI e, opcionalmente, manter a tela ativa pelo QoL compatível.

A versão 0.1.0 foi testada com sucesso pelo criador em um Goggles N3 físico na combinação de versões acima. É alpha e destinada a teste em bancada, não a operação em voo. Não constitui aprovação oficial da DJI ou do catálogo Tinkerglass.

## Build, contribution and safety review

The project is licensed under AGPL-3.0-or-later. See [BUILD.md](BUILD.md), [PROVENANCE.md](PROVENANCE.md), [NOTICE](NOTICE) and [LICENSE](LICENSE). The sole translation source is `wc_i18n_catalog.json`; every visible message must have all four translations and matching placeholders. Run the catalogue and asset validation before proposing changes.

Public source sharing is for community review. Guarded interactions with the existing Background and QoL mods are not a documented public mod-to-mod SDK API. The official [brick-safety notes](https://github.com/tinkerglass-org/tinkerglass-mods/blob/main/.github/skills/mod-review/references/brick-safety.md) classify writes outside SDK-owned paths as catalogue blockers. Hardcoded device paths used for read-only SD discovery also require maintainer compatibility review. These issues must be reviewed and resolved before claiming acceptance into the official catalogue. A successful checker does not substitute for that review.

## Creator

**Dionei de Oliveira (Combate FPV)** · Vitória, Espírito Santo, Brazil  
Project Creator & Technical Product Lead

- [YouTube — COMBATE FPV](https://www.youtube.com/@combatefpv)
- [Instagram — COMBATE FPV](https://www.instagram.com/combatefpv/)

The About signature uses Dionei Santos de Oliveira. Thanks to Tinkerglass and its credited foundations, Toolya and Natartos; upstream notices are preserved. The mod does not access these sites.