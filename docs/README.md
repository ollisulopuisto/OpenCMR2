# Documentation

Start with the root [README](../README.md) for requirements and build presets.
These guides describe the maintained workflow and current project scope.

| Guide | Contents |
| --- | --- |
| [Architecture](ARCHITECTURE.md) | Source layout, platform APIs and renderer design. |
| [Development](DEVELOPMENT.md) | Tests, source sync, generated files and repository hygiene. |
| [Baseline capture](BASELINE.md) | Stage capture, replay and profiling. |
| [Original reference](ORIGINAL_REFERENCE.md) | Original + SilentPatch recordings and comparison workflow. |
| [Physics parity](PHYSICS_PARITY.md) | Corrected six-cadence Finland fixture, timing and coverage limits. |
| [Project principle](PRINCIPLES.md) | Audio-visuals and feel only: no physics or gameplay changes, named exceptions. |
| [Raw-access audit](64bit-raw-access.md) | Generated i386/x86-64 layout review and remaining unresolved accesses. |
| [Network play](NETWORK.md) | LAN, VPN and internet setup, protocol and tests. |
| [Prepared packs](PREPARED-PACKS.md) | 3D trees and better textures on an iPad or Android phone: export, copy, memory, checks. |
| [Video](VIDEO.md) | Bink decoder scope and validation. |
| [Releases and Windows builds](WINDOWS.md) | Release packages and cross-building Windows from Linux. |

Frozen regression inputs and their provenance remain in
[`tests/reference/`](../tests/reference/). Local build outputs and exploratory
captures belong under the ignored `build/` directory.
