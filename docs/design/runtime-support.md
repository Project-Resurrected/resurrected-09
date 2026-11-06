# D2R runtime support

Runtime support policy for [issue #9](https://github.com/synpoox/project-09-clean/issues/9), developed through the grill-with-docs interview. The project owner accepted the individual decisions and confirmed the consolidated policy on November 6, 2026. Runtime qualification has not been performed.

## Settled decisions

- D2R 3.3 remains fixed. The initial target is Windows, Battle.net, build 93847, pending runtime qualification.
- Steam and Wine/Proton are outside the initial support claim. The project owner states that Steam's corresponding build is equivalent and differs only in build number. No independent runtime comparison has occurred; the available source inventory does not establish equivalence of hook addresses or table data.
- Support follows the latest official published D2RLoader release, including beta releases. Do not pin D2RLoader to a fixed release or follow an unselected development/nightly channel.
- Each new official release immediately becomes the support target. Revalidate affected compatibility checks before marking that release verified. Record and investigate incompatibilities; previous passing results remain historical evidence and do not qualify the new release or create a permanent loader pin.
- If the latest loader stops working with D2R 3.3, retain both policies and report the combination as incompatible until resolved. Investigate a Project 09 fix or upstream remedy. Changing the game target or adopting an older-loader exception requires an explicit new decision.
- Record the selected combination as selected, pending runtime qualification. Selecting it is not evidence of compatibility.
- A follow-up verification task will establish artifact identities, launch, disposable-mod loading, table compilation, and offline save/reload on the selected installation and a suitable host. No usable game runtime has been demonstrated in the current environment.
- SDK selection remains deferred until issue #5 establishes whether native extensions are needed.
- If issue #5 chooses native extensions, explicitly check the loader services and hook assumptions they require, and refuse to activate incompatible changes. Select an SDK only once that need is established; matching ABI numbers alone does not establish interface compatibility.

## Qualification records

Record the game distribution, complete game/build identity, game executable SHA-256 and relevant data identity, host OS, exact loader release and archive/extracted artifact hashes, enabled settings/patches/extensions, mod inputs, procedure, logs, and outcomes for each verification run. These identify what was tested and do not pin the rolling dependency. Preserve the identity of the latest release checked and when it was checked.

Baseline runtime qualification establishes launch, disposable data-mod loading, compilation and use of the intended tables, and offline character/stash save and reload. It does not establish gameplay fidelity or compatibility of native extensions selected later in issue #5; those require additional checks.

## Follow-up task: qualify the selected runtime

**Current status:** selected, pending runtime qualification. This task is executable follow-up work, not an assertion that the checks have passed.

**Required access:** a suitable Windows host with access to an owned Battle.net D2R 3.3 build 93847 installation, the current official published D2RLoader release and its verification metadata, and permission to run a disposable mod and use isolated disposable offline characters/stashes. No such usable runtime has been demonstrated in the current cloud environment. Availability of the selected historical game build must be confirmed on the verification host.

1. Confirm the actual store, complete game version/build, executable hash, and data identity. Record the Windows environment. Do not infer the store/build from the version shorthand alone.
2. Resolve the latest official published loader release at execution time. Record its source URL, version, published verification metadata, and archive hash; verify the artifact and record extracted artifact identities. Do not substitute the release observed during this interview for the current latest release.
3. Establish an isolated test configuration. Record all loader settings, built-in patches, and enabled extensions. Launch and capture evidence of the actual game and loader identities.
4. Load a minimal disposable data mod with an observable marker in a representative intended table. Compile the modified table and demonstrate that the intended data bank and resulting table are actually used. Preserve the inputs and procedure so the check can be repeated.
5. Create a disposable offline character, exercise character inventory and stash persistence with identifiable test items, save, exit, relaunch, and reload. Compare expected and observed retained state and capture logs/errors.
6. Publish a reproducible result record for the tested configuration. Passing requires all baseline checks to succeed without unexplained failures. Record failed checks, unavailable prerequisites, and untested surfaces explicitly; do not mark the combination qualified if required checks remain incomplete.
7. If issue #5 selects native extensions, add separate SDK/service and hook compatibility probes for the actual required interfaces before claiming those extensions work. Multiplayer and gameplay-fidelity qualification remain separate.

Each new loader release becomes the new target and triggers revalidation of affected claims. A changed release cannot inherit verified status from an earlier release merely because its version is newer.

## Source corrections and limits

- The [official changelog](https://d2rloader.net/changelog.html) places initial D2R 3.3 support under 1.2.0-beta, rather than 1.3.0-beta as reported in issue #2's earlier research.
- At the time of this discussion, the [official download page](https://d2rloader.net/download.html) publishes 1.3.1-beta. It is a current observation, not a dependency pin.
- [Official table research](https://github.com/D2RLoader/wiki/blob/ccca8c729a967bd36b627a7a61c0e22c25bdbd46/modders/Excel-banks.md) reports testing D2R 3.3.0 build 93847 and explicitly leaves other builds unchecked. This is not Project 09 runtime qualification.
- The [wiki overview](https://github.com/D2RLoader/wiki/blob/ccca8c729a967bd36b627a7a61c0e22c25bdbd46/modders.md) names target 3.1.1.4, conflicting with newer explicit 3.3 support and the build-93847 research. The conflict does not change Project 09's fixed D2R 3.3 target; runtime qualification must establish compatibility on the selected installation.
- The [SDK header inspected in the research](https://github.com/D2RLoader/PluginSDK/blob/03a5af9e0feb3f95f95e148e330e01f6635950df/include/D2RLPlugin/version.h) reports SDK 0.4.0 / ABI 4, while loader 1.3.1-beta release notes report SDK 0.3.0 / ABI 4. These are source observations, not an SDK selection or proof of service compatibility. If native work is selected, verify its actual required services and hook assumptions against the current loader.
- Third-party [Suite requirements](https://github.com/RuffDood/RuffnecKk-D2RLoader-Suite/blob/b416411930f985af4d69b2ed7edb1b2a21b9ccd8/README.md) list build 93847 and Steam build 93787. This is component-specific evidence, not a universal compatibility guarantee or a demonstration that their code/data layouts are identical.
