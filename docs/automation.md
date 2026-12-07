# Automation

Every CurseStone release refreshes the SDK headers here and rebuilds the
plugin for all four platforms.

## The flow

1. **CurseStone release publishes** — the release workflow's
   `notify-bridge` job calls the local reusable workflow
   `.github/workflows/update-phpbridge.yml` with the release tag and the
   `PHPBRIDGE_REPO_TOKEN` secret. The job is `continue-on-error`, so a
   bridge hiccup never fails a release.

2. **SDK sync** (`update-phpbridge.yml`) — checks out CurseStone at the
   tag, assembles the portable SDK
   (`cmake -DSRC_DIR=. -DOUT_DIR=... -P sdk/assemble_portable_sdk.cmake`),
   and pushes the headers into this repository's `sdk/` together with
   `sdk/SDK_VERSION` onto the `sdk-sync` branch (commits authored as
   Dr1xyDev).

3. **Build** (this repo's `Build PHP-Bridge` workflow, `push` to
   `sdk-sync`) — builds the plugin for linux-x86_64, linux-arm64
   (native arm64 runner), android-arm64 (NDK r26c cross) and
   windows-x86_64 (MSVC), with libphp cached per platform and PHP
   version. The Windows build links `cursestone-sdk.lib` out of the
   released server artifact; a version that ships none (a release
   predating the plugin SDK, or a branch snapshot) skips the Windows
   build with a warning instead of failing. The linux-x86_64 job
   additionally runs the SDK surface check (writes unbound events/methods
   to the step summary, non-fatal) and the docs freshness gate
   (`gen_api_docs.py --check`).

4. **Smoke test** — downloads the released CurseStone server zip for the
   SDK version, drops in the bridge plus the sample PHP plugin as a
   folder AND as a `.phar`, boots the server and asserts the enable log
   lines, a scheduled task and a dispatched command. Skipped with a
   summary note when the SDK version is not a published release, or when
   the released binary predates the plugin SDK.

5. **Publish + merge** — attaches `PHPBridge-<cursestone-tag>-<platform>`
   binaries to a release on this repository (created or updated), then
   merges `sdk-sync` into `main` (push path only). The job only runs
   when the smoke test ran against a published release; builds against a
   branch snapshot stay build-only.

## Manual rebuild

Run the same workflow with `workflow_dispatch` and a CurseStone tag: the
SDK is fetched from that tag at build time (never committed here), the
plugin rebuilds against it and the artifacts publish to the matching
release. Dispatching against a ref that is not a published tag still
builds the Unix platforms; Windows and the smoke/publish tail skip until
the SDK version points at a release that carries the plugin SDK.

## The one manual step

`update-phpbridge.yml` pushes to this repository using the secret
`PHPBRIDGE_REPO_TOKEN` configured on the CurseStone repository. Create a
fine-grained personal access token with **Contents: read & write** scoped
to **this repository only**, and store it as that secret in
CurseStoneORG/CurseStone. Without it the sync job fails (and releases
continue, by design).

## Scope notes

- No extra workflows: CurseStone gains exactly the reusable sync workflow
  plus the notify job in `release.yml`; this repository gains exactly the
  one build workflow.
- Nothing test- or documentation-related is pushed to the CurseStone
  repository; the bridge docs and samples live only here.
