# Sphaira – MiSide forwarder experiment

A reproducible build workspace for investigating why MiSide runs under HBMenu title takeover but hangs during Unity initialization when launched through NSP forwarders.

## Build the modified Sphaira

This repository contains the pinned upstream Sphaira source as a Git submodule, a local build script, and a GitHub Actions workflow. The build makes HBL load Sphaira as a first-stage NRO. Sphaira initializes its own application environment and then launches the configured target NRO through its normal launch path. HBL's return-NRO mechanism makes the target the final default, so exiting the target exits the forwarder. The build also retains the configurable HBL heap-reserve experiment.

### GitHub Actions (recommended)

1. Open the **Actions** tab.
2. Select **Build modded Sphaira**.
3. Choose **Run workflow** on branch `miside-forwarder-experiment`.
4. Leave `heap_reserve_mib` at `96` for upstream-equivalent behavior, or choose a test value.
5. Download the `sphaira-miside-experiment-Release` artifact from the completed run.

The artifact contains:
- `sphaira.nro` — Sphaira with automatic forwarder-target bootstrap.
- `hbl-main` — HBL executable embedded into generated NSP forwarders.
- `hbl-main.npdm` — HBL process metadata.
- `build-info.txt` — exact upstream revision and reserve used.

### Local build

Requires devkitPro's Switch toolchain, the Sphaira dependencies listed in upstream's build instructions, CMake, Ninja, Git, and a C/C++ build environment.

Run:

```sh
HEAP_RESERVE_MIB=96 bash scripts/build.sh
```

The script initializes the `upstream` submodule, resets it to the pinned revision, applies the HBL heap-reserve setting and Sphaira-first forwarder bootstrap, and builds with the upstream CMake Release preset. The configurable define is attached only to the `hbl` target; global compiler flags and the devkitPro toolchain configuration are left untouched.

## Experiment controls

- `HEAP_RESERVE_MIB=96`: preserves upstream's existing 96 MiB HBL heap reserve.
- `HEAP_RESERVE_MIB=64`: experimental 64 MiB reserve.
- `HEAP_RESERVE_MIB=32`: experimental 32 MiB reserve.

The reserve is only one variable under investigation. Changing it is not assumed to fix the MiSide hang.

## Repository contents

- `upstream/` — upstream Sphaira source, pinned as a Git submodule.
- `patches/` — source modifications applied to upstream.
- `scripts/build.sh` — local reproducible build entry point.
- `.github/workflows/build-miside-sphaira.yml` — hosted build workflow.
- `docs/investigation.md` — launch behavior and technical findings.

## Upstream source

- Project: https://github.com/NaGaa95/sphaira
- Pinned revision: `1973f031e2881c8512efdaca2a81a37f4feac64a`
- Build requirements and dependencies are maintained by upstream; the workflow follows its devkitPro/libnx/newlib build process.

The upstream source is included as a pinned Git submodule rather than copied into this repository's Git history. Cloning this repository with submodules (or running the build script) fetches that exact source revision. A build still requires network access to GitHub and the toolchain/dependency repositories.

## Investigation status

The Sphaira-first bootstrap is implemented in the build-time source transformation. The workflow must compile and upload successfully before the artifact is ready; runtime boot behavior still requires testing on the console.
