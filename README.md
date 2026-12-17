# Sphaira – MiSide forwarder investigation

Experimental workbench for investigating why the MiSide NRO starts under HBMenu title takeover but hangs during Unity initialization when launched through an NSP forwarder.

This repository is a focused modification workspace. The upstream Sphaira project remains the source of truth; this repository will hold the experiment's implementation, patches, build workflow, and investigation notes.

## Upstream

- Sphaira: https://github.com/NaGaa95/sphaira
- Relevant upstream code:
  - `sphaira/source/owo.cpp` — forwarder NSP/NCA generation and NPDM patching.
  - `hbl/source/main.c` — HBL loader, NRO mapping, and heap sizing.
  - `hbl/hbl.json` — baseline HBL NPDM configuration.
  - `sphaira/source/ui/menus/homebrew.cpp` — forwarder configuration UI.

## Current investigation

- MiSide runs when launched through HBMenu title takeover.
- It hangs during early Unity rendering when launched via NSP forwarders, including Sphaira's forwarder.
- Existing memory-probe results show a 96 MiB difference in reported total memory between two launch contexts, but that difference alone does not explain the failure.
- The HBL loader calculates a heap from reported total/used memory, reserves a 2 MiB margin, aligns down to 2 MiB, then withholds 96 MiB when the computed heap exceeds that amount.
- The forwarder launches the bundled HBL loader; the target NRO is mapped into that process. The NRO does not receive a separately-created process with its own NPDM.

## Experimental principles

1. Keep the normal Sphaira forwarder behavior available.
2. Make each experiment independently selectable and reversible.
3. Record the effective forwarder/NPDM settings and loader heap calculations.
4. Change one variable at a time; do not assume that the observed 96 MiB accounting difference is causal.
5. Do not change the NRO mapping or Unity-facing behavior until the launch configuration and heap behavior are better characterized.

## Status

Workspace initialized. The first source patch is committed under `patches/`; it has not yet been built or tested on-console.
