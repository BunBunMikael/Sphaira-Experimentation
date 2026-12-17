# Investigation notes

## Observed behavior

| Launch path | Result |
|---|---|
| HBMenu title takeover (hold R on a game) | MiSide NRO runs |
| Sphaira NSP forwarder | Hangs during Unity initialization |
| NRO-to-NSP forwarder | Also fails |

The captured MiSide log reached `nativeUnityPlayerSetRunning(true)` and `nativeRender frame 0`; frame 0 did not return before the watchdog reported a long hang. There was no Vulkan creation failure at startup.

## Sphaira forwarder architecture

The generated NSP packages Sphaira's HBL loader as the program executable and stores the target NRO path and arguments in RomFS. HBL reads `/nextNroPath` and `/nextArgv`, allocates its heap, maps the NRO segments into its own process with `svcMapProcessCodeMemory`, and supplies the NRO ABI configuration.

The target NRO therefore runs inside the HBL process and inherits HBL's process configuration; it is not launched as a separately-created process with an independent NPDM.

## HBL heap calculation

Upstream `hbl/source/main.c` calculates an initial heap from total and used memory, subtracts a 2 MiB margin, aligns down to 2 MiB, uses a fallback if the result is zero, and then subtracts a 96 MiB reserve when the computed size exceeds 96 MiB.

The experiment patch makes only that final reserve configurable at compile time. The default remains 96 MiB.

## Memory probe results

- NSP launch reported 3,444,572,160 bytes total.
- Other tested forwarder/HBL contexts reported 3,343,908,864 bytes total.
- Difference: 100,663,296 bytes (96 MiB).
- Additional non-system-memory fields duplicated the ordinary total/used values.
- Resource-limit handle acquisition failed with `0x0000e401`.

This establishes a difference in reported accounting, not a causal explanation for MiSide's hang. The reserve experiment must not be conflated with that accounting difference.

## Build reproducibility

The build workspace pins upstream Sphaira to commit `1973f031e2881c8512efdaca2a81a37f4feac64a`.

- `scripts/build.sh` fetches that exact revision, applies `patches/0001-configurable-hbl-heap-reserve.patch`, and builds the full Sphaira NRO and HBL outputs.
- `.github/workflows/build-miside-sphaira.yml` performs the same process in a devkitPro container and uploads the outputs as a workflow artifact.
- The build workflow is manually triggered and accepts a heap reserve in MiB.
- The default is 96 MiB, preserving upstream behavior.

The upstream source itself is fetched during the build rather than copied into this repository. This keeps the source provenance and revision explicit while avoiding a second, divergent copy of the upstream project.

## Planned experiment sequence

1. Run the baseline build with the 96 MiB reserve.
2. Confirm that the artifact contains Sphaira and HBL outputs.
3. Build a second variant with a lower reserve, changing no other variables.
4. Compare launch behavior before changing NPDM, applet override, NRO mapping, or other loader behavior.
