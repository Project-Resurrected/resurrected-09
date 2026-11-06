# Technical approach

Technical approach for [issue #5](https://github.com/synpoox/project-09-clean/issues/5), developed through the grill-with-docs interview. The project owner accepted the individual decisions and approved the consolidated approach on November 6, 2026. No implementation or runtime qualification has occurred.

## Settled decisions

- Use data changes first, with targeted runtime changes for demonstrated gaps. Investigate discrepancies individually before choosing a mechanism.
- Use D2RLoader PluginSDK as the preferred route for engine changes. The project owner considers this an accessible option. Whether specific required behavior can be implemented remains subject to investigation; the approach does not establish that any particular mechanic already works.
- Prefer existing PluginSDK services; use targeted hooks or memory patches where services do not expose the required behavior. Isolate lower-level changes and check their assumptions before activation.
- Adapt D2R data structures using reproducible transformations that apply researched 1.09d rules. Preserve required identifiers and references and explicitly map historical rules into D2R schemas instead of replacing tables wholesale with legacy files.
- Use extended saves from the beginning. The proposed retail-format-first approach was rejected. Extended saves cannot load in retail D2R or with extended mode disabled; this architecture does not promise compatibility outside the mod.
- Approximations and cuts require owner approval under the [gameplay fidelity policy](gameplay-fidelity.md).
- Distribute Project 09's own mod resources, configuration, and any project-built extensions. Users obtain the game and D2RLoader separately. Provide installation instructions and compatibility checks for the supported runtime.
- Follow the [runtime support policy](runtime-support.md): D2R 3.3 remains fixed, D2RLoader follows the latest official published release without a permanent version pin, and native changes must check required interfaces and hook assumptions before activation.
- Use a dedicated Project 09 save location, explicit versioned migrations, and a backup before any migration. Ordinary updates preserve existing saves; format-changing updates document and test migration. An incompatible setup stops before modifying saves.
- Maintain a canonical loader configuration. Explicitly enable required features, including extended saves, and disable optional gameplay changes unless approved. Built-in loader behavior affecting fidelity receives an exact, approximation, or cut disposition. Extra plugins or altered settings are outside the tested configuration.
- Bundle matching data, project-built extensions, configuration, and compatibility metadata as one versioned Project 09 package. Record the SDK revision used for extension builds and the exact runtime tested while continuing to target the latest loader. Check required services and hooks before activation, and stop incompatible packages from running partially.
- Support characters created within Project 09. Importing complete characters from other game versions or other mods is unsupported, rather than a planned import feature. Supporting curated historical items does not imply migrating the characters or saves they came from; item acquisition is designed separately.

## Alternatives and trade-offs

| Approach | Fidelity and feasibility | Maintenance and distribution |
| --- | --- | --- |
| Data only | Suitable for table-driven rules; engine-controlled gaps could require approved approximations or cuts. | Simpler artifacts and fewer native compatibility checks. |
| Runtime first | Allows deeper changes, including behavior also expressible through data. SDK and hook availability still need to fit each required mechanic. | More native code and compatibility work against the rolling loader. |
| Data first with targeted runtime changes (selected) | Express rules through adapted D2R data where sufficient and use PluginSDK engine changes for demonstrated gaps. | Reproducible data transformations plus isolated native work, shipped as a coherent package. |

No approach automatically establishes fidelity. Compare actual outcomes, interactions, gameplay timing, and random-outcome rules against the reference evidence; request owner approval for approximations and cuts.

## Implementation and maintenance boundaries

- Keep historical rule evidence traceable through data transformations and the behavior changes that use it. Account for D2R schema differences, save-sensitive identifiers, numeric references, and the data bank actually used.
- Prefer SDK services over lower-level changes where they meet the behavior requirement. Hooks and patches remain available; isolate their build-specific assumptions and validate required interfaces and expected code before activation.
- Select and record an SDK revision when actual native-interface requirements are known. The documented native toolchain is Windows x64 C++ with CMake and MSVC or clang-cl; confirm requirements against the selected SDK. An SDK revision recorded for a build is not a permanent loader version pin.
- Revalidate affected behavior and compatibility when the loader, data, extensions, or configuration change. Follow the existing runtime policy if a latest-loader update breaks compatibility; do not silently freeze the loader, change D2R 3.3, or accept a fidelity deviation.
- Treat settings and built-in loader patches as part of the tested runtime, including any fixes or backports that change historical behavior. A canonical configuration provides the supported combination; extra plugins and changed settings are outside that combination.
- Release packaging includes matching project resources and binaries, configuration, installation instructions, compatibility metadata, and any applicable migration instructions. Users obtain the game and loader separately.

## Verification boundary

Do not require a separate generic hook/SDK feasibility demonstration. The SDK's engine-modification capability is established; verify actual restored mechanics under the agreed fidelity acceptance policy. The existing baseline runtime qualification task remains required and pending. None of these architecture decisions establish that any particular restored mechanic already passes acceptance.

## Known constraints and evidence limits

- Extended saves cannot load in retail D2R or with extended mode disabled. They are required from the beginning; no outside-mod save compatibility is promised.
- Full character imports are unsupported. Historical-item support has its own explicit properties, quirks, and acquisition rules.
- The [capability research](https://github.com/synpoox/project-09-clean/blob/research/runtime-capabilities/docs/research/d2r33-loader-capabilities.md) documents data compilation, native extensions, SDK services, hooks, and memory patches. It does not prove restoration of any particular 1.09d mechanic or establish a list of impossible mechanics.
- Same ABI numbers do not establish availability of all required SDK services. The current runtime policy records the SDK/release-note discrepancy and the corrected date of initial D2R 3.3 support; follow that policy rather than the earlier conflicting research statement.
- Reference behavior still needs authenticated evidence. Uncertain historical behavior may be implemented provisionally, explicitly unverified, under the fidelity policy.
- No Windows game/loader execution, mod-load check, native build/service probe, or extended-save round trip has been performed here. The loader is closed source; documented modification surfaces do not guarantee that every required behavior can be changed.

## Required follow-up work

1. Execute the [existing runtime qualification task](runtime-support.md#follow-up-task-qualify-the-selected-runtime) on a suitable Windows host with the selected owned game installation and the latest official loader. Include Project 09's canonical configuration and required extended-save mode, and demonstrate actual table use and isolated offline character/stash save and reload.
2. For each selected gameplay behavior, establish reference evidence and expected outcomes, identify the D2R discrepancy, and choose data transformations or the required SDK/engine changes. Record uncertainty and any proposed approximation or cut. This is mechanic implementation and acceptance work, not a standalone proof that hooks exist.
3. When a mechanic needs native work, select an SDK revision against the actual required interfaces, build the project extension, and check service versions, required structures, and hook assumptions against the current loader/game. Verify the restored mechanic's actual behavior and incompatible-activation handling.
4. Implement dedicated save storage, extended-save lifecycle, versioned migrations, backups before migrations, and incompatible-setup checks. Verify persistence and each applicable migration using disposable Project 09 saves before distributing format-changing updates.
5. Build and validate coherent release packages and installation/update instructions. Record artifact identities and repeat affected checks after updates. Release feature breadth remains issue #8; multiplayer remains issue #7; individual convenience exceptions remain issue #6.

These follow-ups require implementation and, for runtime checks, suitable Windows/game access. They remain open work; this document selects the technical approach rather than claiming those checks have passed.
