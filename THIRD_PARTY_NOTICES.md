# Third-party notices

Updated 10 December 2026. Add an entry here whenever code, models, impulse
responses or hardware designs from another project are used. Keep each project's own
licence text and copyright headers in place wherever its files are copied.

Status key: CONFIRMED = read in the project's own files (checked against upstream
commit 3c3c5f68b91b84a1685e738c952f4050dd86e086). TO CHECK = not verified; do not rely on it.

## Upstream project

- **DaisySeedProjects** by Keith Shepherd (bkshepherd)
  https://github.com/bkshepherd/DaisySeedProjects
  - Multi-effect pedal software (effect modules, effect chains, preset storage,
    hardware abstraction layer) and the 125B / 1590B pedal hardware designs.
  - Licence: MIT, "Copyright (c) 2023 Keith Shepherd". CONFIRMED (LICENSE file).
    Condition: keep the copyright and licence notice in all copies.
  - Hardware design files (PCBs): no separate licence file found; the repo-wide MIT
    LICENSE presumably covers them. TO CHECK with the author.
  - Hardware note: upstream says some custom footprints (e.g. Neutrik NMJ6HCD2) could
    not be redistributed and must be downloaded from the vendor. CONFIRMED (docs README).

## Known exception: Dattorro plate reverb (GPL-3.0-or-later)

- Located in `Software/GuitarPedal/Effect-Modules/Dattorro/`. CONFIRMED.
- Origin chain: Valley Audio Soft / Dale Johnson "Plateau" (2020) -> Hothouse Flick
  and MuleBox -> bkshepherd "AmpSim" -> this repo.
- Not compiled by default. If enabled, any firmware binary we distribute must be
  offered under GPLv3. Our rule: leave it OFF unless we publish the whole firmware
  under GPLv3.

## Bundled third-party code

- **CloudSeed** (reverb), copied into `dependencies/CloudSeed/`.
  MIT, "Copyright (c) 2018 Valdemar Erlingsson". CONFIRMED (license.txt).
- **NAM A2 runtime** (`Effect-Modules/Nam/nam_a2_runtime.h`): based on code by
  nadavb from the Electro-Smith forum thread "NAM A2 on Daisy Seed". Licence not
  stated in the file. TO CHECK.

## Git submodules (not downloaded in my checkout, so not read)

- libDaisy, DaisySP (Electro-Smith), cycfi/q, cycfi/infra, kthohr/gcem.
  Licence of each: TO CHECK in their own repos before we distribute anything.

## Models and audio assets

- Five NAM amp captures are compiled into `Effect-Modules/Nam/model_data_nam_a2.h`
  (named in the file as a BE100 DLX, a JCM800 2203 modified, an Ampeg SVT, a Mesa
  Dual Rectifier and a Marshall 1959). No author or licence is recorded for any of
  them. TO CHECK per model: capture authors set their own terms, and personal use
  may be allowed where redistribution is not. Until checked, do not publish
  firmware or binaries containing them.
- Impulse-response data (`ir_data.cpp`): no source or licence recorded. TO CHECK.

## Our own code

- Licence for new files we write: to be decided (MIT would match upstream).
- Keep our touchscreen UI, five-slot chain and new hardware variant in separate files
  so upstream updates stay easy to merge.
