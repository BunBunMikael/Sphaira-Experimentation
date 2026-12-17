# Patch 0001: configurable HBL heap reserve

**Target:** upstream Sphaira `hbl/source/main.c`

This patch changes only the reserve constant used by `calculateMaxHeapSize()`.

- Default remains `0x6000000` (96 MiB), preserving upstream behavior.
- A test build can override it with a compiler definition, e.g. `-DHBL_HEAP_RESERVE=0x02000000` (32 MiB).
- The reserve is subtracted only when the computed heap is larger than the configured reserve, matching the existing conditional behavior.

## Why this is the first experiment

It isolates one loader policy variable without changing:
- the forwarder NPDM;
- the applet-type override;
- NRO mapping and segment permissions;
- Unity or Vulkan initialization;
- the total/used memory reporting calls.

## Important limitation

This is a source patch, not a compiled HBL binary or NSP. The repository currently contains the experiment patch and investigation material, not a vendored copy of all upstream Sphaira source. The patch must be applied to the matching upstream source tree and the HBL executable rebuilt before it can be tested on-console.

No claim is made that reducing the reserve will fix MiSide. It is a controlled test to determine whether the HBL heap reservation contributes to the difference between title-takeover and NSP-forwarder launches.
