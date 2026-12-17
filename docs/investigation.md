# Investigation notes

## Observed behavior

| Launch path | Result |
|---|---|
| HBMenu title takeover (hold R on a game) | MiSide NRO runs |
| Sphaira NSP forwarder | Hangs during Unity initialization |
| NRO-to-NSP forwarder | Also fails |

The captured MiSide log reached `nativeUnityPlayerSetRunning(true)` and `nativeRender frame 0`; frame 0 did not return before the watchdog reported a long hang. There was no Vulkan creation failure at startup.

## Sphaira forwarder architecture

The generated NSP does not package the target NRO as the title's executable. It packages Sphaira's HBL loader as the program executable and stores the target NRO path and arguments in RomFS (the loader reads `/nextNroPath` and `/nextArgv`).

The loader then:
1. Reads the target NRO path and arguments.
2. Computes and allocates its heap using `svcSetHeapSize`.
3. Maps the NRO segments into the HBL process with `svcMapProcessCodeMemory`.
4. Sets segment permissions and constructs the NRO ABI configuration.
5. Supplies an applet-type override and an override-heap value to the NRO.

Consequently, the target NRO runs inside the HBL process and inherits the HBL process configuration.

## Heap calculation in upstream HBL

The current upstream calculation is:

- Read total and used memory with `svcGetInfo`.
- If total memory exceeds used memory plus 2 MiB, calculate the difference.
- Align the result down to a 2 MiB boundary.
- If the resulting heap is zero, use the fallback value.
- If the heap exceeds 96 MiB, subtract 96 MiB.

This is a loader heap policy, not proof that the target NRO has only 96 MiB available. The NRO's override heap is the remaining portion after loader/NRO mapping requirements.

## NPDM configuration points

The generated Program NCA embeds HBL's executable and `main.npdm`. Sphaira patches the NPDM title ID, address-space type, CPU-core permissions, and optional SVC debug capability. The baseline HBL configuration is defined in `hbl/hbl.json` upstream.

Sphaira's forwarder UI exposes address-space and core-mode choices. Address-space changes affect virtual address layout; they should not be treated as direct physical-memory increases.

## Memory probe results

The probe reported:
- NSP launch: 3,444,572,160 bytes total.
- Other tested forwarder/HBL contexts: 3,343,908,864 bytes total.
- Difference: 100,663,296 bytes (96 MiB).

Other queried non-system-memory values duplicated the ordinary total/used values. Attempts to obtain the resource-limit handle failed with `0x0000e401`.

Interpretation: this establishes a difference in reported accounting, not a causal explanation for MiSide's hang. Do not tune the loader based solely on this number.

## Planned experiment sequence

1. Add a diagnostic mode that records the effective forwarder configuration and HBL heap calculation.
2. Make the HBL heap reserve configurable while retaining 96 MiB as the default.
3. Preserve a baseline mode for direct comparison.
4. Build and verify the experimental forwarder before changing additional loader behavior.
