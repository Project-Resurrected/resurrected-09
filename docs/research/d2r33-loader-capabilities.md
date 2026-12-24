# D2R 3.3 / D2RLoader capability boundary

Research for issue #2 of the project's first repository, checked 2026-11-06. Planning evidence only: no architecture selected, binaries executed, or gameplay implementation attempted. Project 09 is independent of Project D2: Resurrected. Its gameplay baseline remains LoD 1.09d, including bugs and quirks; loader conveniences are not automatically fidelity exceptions.

## Result and exact identity

**Verified:** the relevant project is [D2RLoader at d2rloader.net](https://d2rloader.net/), cross-linked from the [D2RLoader GitHub organization](https://github.com/D2RLoader). It advertises mod-scoped plugins, JSON memory patches and TCP/IP. This is distinct from [shupershuff/Diablo2RLoader](https://github.com/shupershuff/Diablo2RLoader), whose stated purpose is multibox launching.

The official download is **D2RLoader 1.3.1-beta**, for Battle.net or Steam, with Wine/Proton support advertised. The ZIP's published SHA-256 is `9286c6b5bff7f1043658411dbea305faa9698b6a455e6441668fc6d02c22aad7`. This identifies the published artifact, not a binary verified in this research. [Download](https://d2rloader.net/download.html)

The release history explicitly adds D2R 3.3 support in **1.3.0-beta** and lists **1.3.1-beta** on September 24, 2026. It does not provide a complete platform/build compatibility matrix. [Release notes](https://d2rloader.net/changelog.html)

| Exact build evidence | What is established | What remains unproved |
| --- | --- | --- |
| D2R 3.3.0, build **93847** | Official loader wiki authors label their data-bank and function-number research tested on this build. | Those pages do not identify a tested loader release; data observations alone do not certify a loader/game tuple. |
| Battle.net **3.3.93847**; Steam **3.3.93787** | The plugin author's own Suite requirements list both alongside D2RLoader 1.3 for its published release. | A third-party plugin's requirements are not the loader maintainer's complete supported-build list, or Project 09 validation. |
| D2R **3.3** + loader **1.3.1-beta** | Published loader support and latest artifact establish a bounded candidate family. | Exact executable hashes, store-specific builds and required services must be checked together on a legitimate installation. |

Sources: [wiki bank research](https://github.com/D2RLoader/wiki/blob/ccca8c729a967bd36b627a7a61c0e22c25bdbd46/modders/Excel-banks.md), [wiki function research](https://github.com/D2RLoader/wiki/blob/ccca8c729a967bd36b627a7a61c0e22c25bdbd46/modders/Function-numbers.md), [plugin author's requirements](https://github.com/RuffDood/RuffnecKk-D2RLoader-Suite/blob/b416411930f985af4d69b2ed7edb1b2a21b9ccd8/README.md).

**Documentation conflict:** the wiki's overview still says the loader target is 3.1.1.4. Its own build-93847 research and the explicit 3.3 release notes disagree with interpreting that as a current exclusive support boundary. Treat the overview as conflicting evidence requiring maintainer clarification, not authority to substitute another runtime target. [Overview](https://github.com/D2RLoader/wiki/blob/ccca8c729a967bd36b627a7a61c0e22c25bdbd46/modders.md)

**Answer:** these sources establish D2R 3.3 support and exact candidate builds, but do not establish one fully verified Project 09 executable/loader tuple. Keeping that unknown is preferable to inventing compatibility.

## Bounded feasibility inventory

| Surface | Verified capability | Implication / limit for Project 09 |
| --- | --- | --- |
| Data mod | Folder-style MPQ game resources and Excel TXT tables, compilation to BIN, and packaging commands. | Candidate surface for table-driven baseline restoration. Editing values cannot prove old engine behavior. |
| Engine changes | Native DLL extensions and JSON memory patches are documented. | Runtime restoration is possible to investigate; this is not evidence that every 1.09d behavior is hookable or already exposed. |
| Plugin API | Public C++ SDK, safe handles/services, item and table access, UI, input, network, and game-rule interfaces. | Useful bounded interfaces; query service availability rather than equating plugin ABI with every feature. |
| Low-level hooks | SDK hook registration includes an RVA, expected bytes, target and optional original-function pointer. | Exact code layout and calling semantics matter. No universal 1.09d compatibility shim is established. |
| Loader behavior | QoL settings and global/mod-scoped extensions can affect the active game. | A clean fidelity measurement needs a recorded configuration and extension list. Each QoL departure needs individual review. |

Sources: [authoring and extension guide](https://d2rloader.net/docs.html), [SDK README at inspected commit](https://github.com/D2RLoader/PluginSDK/blob/03a5af9e0feb3f95f95e148e330e01f6635950df/README.md), [hook contract](https://github.com/D2RLoader/PluginSDK/blob/03a5af9e0feb3f95f95e148e330e01f6635950df/include/D2RLPlugin/hooks.h).

The bank research reports separate `data/global/excel/` (RotW) and `data/global/excel/base/` (Classic/LoD) banks, save-sensitive IDs, and numeric engine references that prevent blindly replacing/reordering tables. Its author explicitly leaves character-to-bank selection unconfirmed in game. The function research documents engine dispatch numbers and empty slots that require code, with comparisons to **1.13c**, not 1.09d. **Inference:** copying 1.09d TXT files is insufficient evidence of fidelity; table schema, row IDs, calculations and dispatched code each need verification. [Banks](https://github.com/D2RLoader/wiki/blob/ccca8c729a967bd36b627a7a61c0e22c25bdbd46/modders/Excel-banks.md), [functions](https://github.com/D2RLoader/wiki/blob/ccca8c729a967bd36b627a7a61c0e22c25bdbd46/modders/Function-numbers.md)

## Single-player and multiplayer boundary

The loader's TCP/IP feature uses **local offline characters**, with public, unlisted/direct and LAN modes. It checks loader/mod/shared-plugin/item-data compatibility; compatible installations are still required. The documented default port is TCP 4000, and some networks require manual setup. This establishes a potential later multiplayer surface, not official Battle.net modded-realm support or proof of deterministic 1.09d behavior. [TCP/IP guide](https://d2rloader.net/tcp-ip.html)

SDK roles distinguish client presentation, server gameplay/saves and shared behavior; the host performs both roles. **Inference:** passing a single-player check cannot establish that a future gameplay change synchronizes correctly over TCP/IP. No maximum-player or dedicated-server support guarantee was established in this bounded review. [SDK](https://github.com/D2RLoader/PluginSDK/blob/03a5af9e0feb3f95f95e148e330e01f6635950df/README.md)

## Toolchain, distribution and updates

The inspected SDK is **0.4.0**, plugin **ABI 4**, and lists Windows x64, CMake 3.29+, MSVC or clang-cl. Headers, CMake integration and examples are public and MIT licensed. The release notes associate loader 1.3.1 with SDK **0.3.0**, also ABI 4. **Unknown:** which newer SDK 0.4 services the published loader binary supplies. SDK version, plugin ABI, service ABI and plugin version are distinct; service queries and size checks are required. [SDK](https://github.com/D2RLoader/PluginSDK/blob/03a5af9e0feb3f95f95e148e330e01f6635950df/README.md), [version header](https://github.com/D2RLoader/PluginSDK/blob/03a5af9e0feb3f95f95e148e330e01f6635950df/include/D2RLPlugin/version.h), [release notes](https://d2rloader.net/changelog.html)

The loader itself is **closed source**; the public installer downloads compiled files. Its GPL license does not cover the loader or game. Thus public SDK licensing does not establish permission to redistribute loader/game binaries; no such permission was verified here. Users need their own legitimate game installation. [Installer source and licensing](https://github.com/D2RLoader/Installer/blob/752c0afe03382d085eaee1f44656c6d2e731fedf/README.md), [download requirements](https://d2rloader.net/download.html)

The guide documents separate mod-scoped plugins/patches and mod data packaging, and says loader update checks do not update mods/plugins. The installer repository describes updates, while the download page still marks its automatic installer as coming soon. **Inference:** a reproducible release needs recorded game, loader, mod, plugin, data and configuration identities; automatic updating cannot be assumed to preserve the fixed runtime target. Historical game-build availability, permitted downgrade paths and long-term artifact retention remain unverified. [Guide](https://d2rloader.net/docs.html), [installer](https://github.com/D2RLoader/Installer/blob/752c0afe03382d085eaee1f44656c6d2e731fedf/README.md), [download](https://d2rloader.net/download.html)

The loader's optional extended saves cannot load in retail D2R or when extended mode is disabled; retail remains the default. Its release notes also describe gameplay fixes/backports, so the loader itself can change behavior beyond user-selected QoL. **Inference:** both save compatibility and loader-induced behavior belong in fidelity checks. This is not a recommendation to use extended saves. [Release notes](https://d2rloader.net/changelog.html)

## Minimum evidence still needed before implementation planning

1. Capture the intended legitimate D2R 3.3 installation's store, full version, executable hash and data build; verify the selected loader artifact launches, loads a tiny disposable mod and preserves a disposable save.
2. Log loader/SDK/plugin/service versions and actual enabled patches/settings. Resolve the overview/build conflict and any service gap with the maintainer or a version-specific runtime check.
3. For each baseline discrepancy, establish whether table data suffices or a verified native code path is needed. No exhaustive behavior catalogue, binary reverse engineering, performance test, networking test or 1.09d equivalence test was performed here.

These are remaining evidence requirements, not an architecture decision or a request to change the D2R 3.3 runtime target.