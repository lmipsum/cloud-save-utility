# Cloud Save Utility

[![CI](https://img.shields.io/github/actions/workflow/status/lmipsum/cloud-save-utility/ci.yml?branch=master&label=ci&style=plastic)](https://github.com/lmipsum/cloud-save-utility/actions/workflows/ci.yml)
[![Secrets scan](https://img.shields.io/github/actions/workflow/status/lmipsum/cloud-save-utility/secrets-scan.yml?branch=master&label=secrets%20scan&style=plastic)](https://github.com/lmipsum/cloud-save-utility/actions/workflows/secrets-scan.yml)
[![Release](https://img.shields.io/github/v/release/lmipsum/cloud-save-utility?style=plastic)](https://github.com/lmipsum/cloud-save-utility/releases/latest)
[![License](https://img.shields.io/github/license/lmipsum/cloud-save-utility?style=plastic)](LICENSE)
[![PS3](https://img.shields.io/badge/PS3-CFW%20with%20Cobra-003791?style=plastic&logo=playstation&logoColor=white)](#requirements)

Backs up PlayStation 3 saved data to Google Drive and keeps it in sync. It sits in the
XMB's Game column beside the system's Saved Data Utility and works like it.

## Requirements

- A PS3 with a custom firmware that runs Cobra
- A Google account

## Install

1. Download `cloud-save-utility.pkg` from [Releases](../../releases/latest) and install it with
   **Package Manager → Install Package Files**.
2. Start **Cloud Save Utility** from the Game column, open google.com/device on a phone or
   computer, and enter the code it shows.
3. Let it restart the PS3.

## Use

The **Cloud Save Utility** folder in the Game column holds:

- **Cloud Storage**: the saved data in Google Drive. Triangle offers Copy, Copy Multiple, Delete,
  Delete Multiple, Information, Sort By and Group Content, as in the system's Saved Data Utility.
- **Local Storage**: the system's Saved Data Utility, where Copy and Copy Multiple can also copy to
  the cloud.
- **Sync with Server**: brings this PS3's saved data and Google Drive up to date with each other.
  It runs only when chosen, and remembers what both sides held after the last sync, so it can tell
  which side changed:
  - Changed or new on this PS3: copied to the cloud.
  - Changed or new in the cloud: copied to this PS3, except saved data kept in the cloud only,
    which comes down when chosen in **Cloud Storage**.
  - Changed on both sides: it asks, once per game. Yes keeps the cloud's copy, No this PS3's.
  - Deleted on this PS3: it asks, once per game. Yes brings it back; No leaves it in the cloud
    and asks again at the next sync. **Cloud Storage → Delete** removes it from the cloud.

  The questions come once everything else is done.
- **Sign Out**, with the signed-in Google account under it
- **Uninstall Cloud Save Utility**

Signed out, it holds only **Sign In**, which shows a code to enter at google.com/device, and
**Uninstall Cloud Save Utility**.

Each PS3 user signs in and syncs on their own; the sign-in is kept in the user's saved data.

Google Drive keeps the saved data in a folder named **Cloud Save Utility**.

## Uninstall

1. Choose **Uninstall Cloud Save Utility**, then let it restart the PS3.
2. Delete **Cloud Save Utility** from the Game column.
3. To also remove the files it keeps, delete **Cloud Save Utility** in **Game Data Utility**, and
   each user's sign-in in **Saved Data Utility**.

## Development

- App: the ps3dev SDK with `PS3DEV` and `PSL1GHT` set, as in
  [package.yml](.github/workflows/package.yml), then `make`; a debug build that logs to a PC:
  `make LOG_HOST=<PC address>`
- Plugins (PS3DK, as in [package.yml](.github/workflows/package.yml)): `cmake -S plugin -B build/plugin -G Ninja -DCMAKE_TOOLCHAIN_FILE=<PS3DK>/cmake/ps3-ppu-toolchain.cmake`, then `cmake --build build/plugin`
- Package: copy `csu_launcher.sprx`, `csu_menu.sprx`, `csu_menu.rco` and `csu_proxy.sprx` from `build/plugin` to `package/USRDIR/plugins`, then `make pkg`
- Tests: json-c, mbedTLS and zlib with their headers (Debian/Ubuntu: `libjson-c-dev libmbedtls-dev zlib1g-dev`, as in
  [ci.yml](.github/workflows/ci.yml)), then `make -C tests test`
- Format: clang-format 21.1.8 (`pip install clang-format==21.1.8`), as in
  [ci.yml](.github/workflows/ci.yml): `git ls-files -z '*.c' '*.cpp' '*.h' | xargs -0 clang-format -i`
- Release: push a `vMAJOR.MINOR` tag that matches `APP_VER` in `sfo.xml`
- CI and the package build: [.github/workflows](.github/workflows)

## Credits

The idea and the first code come from
[ps3-cloud-drive](https://github.com/mhaqs/ps3-cloud-drive) by Mohammad Haseeb.
