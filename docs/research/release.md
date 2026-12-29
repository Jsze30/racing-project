# Mac release plan

The current free release uses Xcode’s [Sign to Run Locally](https://developer.apple.com/documentation/technotes/tn3127-inside-code-signing-requirements).
It is not notarized.
Publish the verified Shipping DMG with its checksum, player license and [first-launch guidance](https://support.apple.com/en-us/102445).
Publish the same disk image as `The-Racing-Project-Mac.dmg` for new downloads and `Nightspan-Mac.dmg` for older in-game updaters.
Both downloads install `The Racing Project.app`.
Leave Gatekeeper and quarantine intact.
The download button follows the latest GitHub release automatically.
Leave the site, videos and posters unchanged during a game release unless Jason explicitly asks to update them.

## Build from a clean checkout

- Use the 48 GB Mac to build and cook, since [Epic](https://dev.epicgames.com/documentation/en-us/unreal-engine/macos-development-requirements-for-unreal-engine) lists 16 GB minimum and 32 GB recommended for development.
- The local development build used the [Launcher](https://dev.epicgames.com/documentation/en-us/unreal-engine/install-unreal-engine) build of [UE 5.9.0](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-engine-5-9-release-notes), changelist 61469031, and [Xcode](https://developer.apple.com/support/xcode/) 27.3 (27C47) on macOS 26.7.3.
  Open Xcode once, accept its license, select it for command-line tools and install the [Metal Toolchain](https://developer.apple.com/documentation/xcode/downloading-and-installing-additional-xcode-components).
- Build the project’s Editor target, set the Game Default Map and cook the city, vehicle selections and dynamically loaded assets for Mac.
  Verify every native dependency includes arm64.
- [Stage and package](https://dev.epicgames.com/documentation/en-us/unreal-engine/using-modern-xcode-in-unreal-engine) a self-contained Shipping app with a stable bundle ID.
  Enabling **For Distribution** creates an Xcode archive that still needs export and signing.
  Retain matching debug symbols privately.

## Switch to Developer ID distribution

- Use an [Apple Developer Program team](https://developer.apple.com/help/account/certificates/create-developer-id-certificates) and keep signing keys outside Git and Vercel.
  Export for Developer ID distribution, signing nested code first and the app last with Developer ID Application, Hardened Runtime and secure timestamps.
- Create and sign a read-only [DMG](https://developer.apple.com/documentation/xcode/packaging-mac-software-for-distribution) with an Applications shortcut.
  Submit the final DMG to [Apple](https://developer.apple.com/documentation/security/notarizing-macos-software-before-distribution/) with `notarytool`, require acceptance, staple and validate the ticket, then calculate SHA-256.
- Draft a tagged [GitHub release](https://github.com/Jsze30/racing-project/releases) with version, supported macOS, download and installed sizes, checksum and install instructions.
  Attach the DMG directly if it fits [GitHub’s per-file limit](https://docs.github.com/en/repositories/releasing-projects-on-github/about-releases) of strictly less than 2 GiB.
  For larger builds, link one versioned DMG on [R2 with a custom domain](https://developers.cloudflare.com/r2/platform/limits/) from the release and keep the checksum on GitHub.
- For a requested site update, deploy only the [static site directory](https://vercel.com/docs/builds/configure-a-build) to Vercel.
  Keep the [Mac download](https://github.com/Jsze30/racing-project/releases/latest/download/The-Racing-Project-Mac.dmg) on the stable latest-release URL.
  Use [Hobby](https://vercel.com/pricing) only for personal, noncommercial use.

## Cold install before announcing

On clean Macs without UE, Launcher, Xcode or prior game caches, download through Safari and verify the checksum.
Disconnect before mounting the DMG, drag the app to Applications, eject and launch from Finder.
Check first drive, district streaming, vehicle changes, saved settings and relaunch with normal security settings.
Record first-launch time, peak memory, swap and frame times on the same route.
Treat 30 FPS on the 8 GB M3 and 60 FPS on the 48 GB M5 Pro as unverified targets.

## Upgrade from Nightspan

On a Mac with the old app installed, use **Update available** to download the [legacy asset](https://github.com/Jsze30/racing-project/releases/latest/download/Nightspan-Mac.dmg).
Check that its checksum matches the new download.
Quit the old game and drag `The Racing Project.app` into Applications.
Check that the new app loads the same records, vehicle and controls, then move only `Nightspan.app` to the Trash.

## Redistribution

- [The public repo](https://github.com/Jsze30/racing-project) had [no detected license](https://docs.github.com/en/repositories/managing-your-repositorys-settings-and-features/customizing-your-repository/licensing-a-repository) on 2026-12-24.
  Specify reuse terms separately for original code and art, and record authorship and rights for each asset.
- Use UE through its APIs and ship runtime binaries inside the game.
  Author vehicles, branding, city assets and gameplay from scratch and exclude engine source, tools and vendor code from Git.
  [Fab Standard](https://www.fab.com/eula) allows use in distributed projects but forbids standalone redistribution, so keep marketplace files out of the public checkout.
- Check the [EULA shipped with the pinned engine](https://www.unrealengine.com/eula/unrealengine) against [Epic’s revision history](https://www.unrealengine.com/eula-change-log/unreal).
  Include the required engine disclaimers in player terms, Epic notices if credits exist and applicable third-party notices.
  Submit the [release form](https://www.unrealengine.com/release) before distributing a revenue-generating game or monetizing a free release.
