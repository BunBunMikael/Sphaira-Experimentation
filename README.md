# Sphaira – MiSide forwarder experiment

A reproducible build workspace for investigating why MiSide runs under HBMenu title takeover but hangs during Unity initialization when launched through NSP forwarders.

## Build the modified Sphaira

This repository contains the experiment patches, a local build script, and a GitHub Actions workflow. The build script checks out a **pinned upstream Sphaira revision**, applies the local patch, and builds the complete application and embedded HBL loader.

### GitHub Actions (recommended)

1. Open the **Actions** tab.
2. Select **Build modded Sphaira**.
3. Choose **Run workflow** on branch `miside-forwarder-experiment`.
4. Leave `heap_reserve_mib` at `96` for upstream-equivalent behavior, or choose a test value.
5. Download the `sphaira-miside-experiment` artifact from the completed run.

The artifact contains:
- `sphaira.nro` — modified Sphaira homebrew menu.
- `hbl-main` — HBL executable embedded into generated NSP forwarders.
- `hbl-main.npdm` — HBL process metadata.
- `build-info.txt` — exact upstream revision and reserve used.

### Local build

Requires devkitPro's Switch toolchain, the Sphaira dependencies listed in upstream's build instructions, CMake, Ninja, Git, and a C/C++ build environment.

Run:

```sh
HEAP_RESERVE_MIB=96 bash scripts/build.sh
```

The script downloads the pinned upstream source into `work/sphaira`, resets that working copy to the pinned revision, applies the patch, and builds it. It does not modify the original upstream repository or this repository's tracked files.

## Experiment controls

- `HEAP_RESERVE_MIB=96`: preserves upstream's existing 96 MiB HBL heap reserve.
- `HEAP_RESERVE_MIB=64`: experimental 64 MiB reserve.
- `HEAP_RESERVE_MIB=32`: experimental 32 MiB reserve.

The reserve is only one variable under investigation. Changing it is not assumed to fix the MiSide hang.

## Repository contents

- `patches/` — source modifications applied to upstream.
- `scripts/build.sh` — local reproducible build entry point.
- `.github/workflows/build-miside-sphaira.yml` — hosted build workflow.
- `docs/investigation.md` — launch behavior and technical findings.

## Upstream source

- Project: https://github.com/NaGaa95/sphaira
- Pinned revision: `1973f031e2881c8512efdaca2a81a37f4feac64a`
- Build requirements and dependencies are maintained by upstream; the workflow follows its devkitPro/libnx/newlib build process.

The upstream source is fetched at build time rather than duplicated in this repository. This keeps the experiment patch small and makes the exact source revision explicit. A build therefore requires network access to GitHub and the toolchain/dependency repositories.

## Investigation status

The initial HBL heap-reserve patch and build infrastructure are present. The workflow has not yet been run, so no compiled artifact or successful build is claimed.
