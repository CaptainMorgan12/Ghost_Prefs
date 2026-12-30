# Ghost_Prefs

**Disables telemetry, ads and AI in Firefox. Each listed setting is documented with its source, and each override can be reverted.**

By default, Firefox sends usage data to Mozilla and shows ads on its start page. Many of the related settings are only accessible in `about:config`. Ghost_Prefs lists them by topic, with a description, the default and current value, the recipient of data, and the source: Mozilla's documentation, the source code of Firefox, or a measurement.

![Ghost_Prefs: the list of settings and the description of the selected one](docs/window-0.3.16.png)

**Mobile friendly:** on small screens, the list fills the window and the description opens on its own page. In landscape, both are shown side by side.

![Ghost_Prefs in phone size: list, description and landscape](docs/phone-0.3.16.png)

## Usage

1. **Review:** recommended settings are preselected. Selecting an entry displays its description.
2. **Override:** applies the selection. Selected settings are written to `user.js` and `prefs.js` of the Firefox profile; settings that are no longer selected get their previous values back.
3. **Revert:** restores the previous values of all selected settings.

Changes can be made while Firefox is open, any number of times. They take effect after a restart of Firefox.

**Search:** fuzzy search by name and description, for example "crash report". Typing errors are tolerated. The search covers the selected topic, and a link shows the results of the other topics.

**Other settings:** the remaining 5,000+ Firefox settings, with Mozilla's description where available.

**Check:** reads the settings in effect from Firefox and detects new ones after an update.

## Disabled by default

- Usage data, crash reports and studies
- Ads, news and weather on the start page
- Suggestions and promotions from Mozilla
- Search suggestions, trending searches and the news page after updates
- AI features and speech recognition
- Access to battery status, motion sensors and game controllers
- Mozilla account and Sync, if not in use
- Requests to certificate issuers about visited websites
- Contact with websites before a link is opened, and the country lookup at Mozilla
- Access of websites to the home network without a question

## Not changed

- **Services in use,** for example a Mozilla account with Sync, a chosen DNS service or copy-protected video. Ghost_Prefs detects them.
- **Settings that were changed manually** in Firefox
- **Passwords, cookies, history and open tabs**
- **Warnings about dangerous websites.** They rely on Google, see [Notes](#notes).

## Memory

With Linux 5.10 or newer, applying the recommended settings can reduce the memory usage of Firefox by about half. On the tablet used for testing, it dropped from 3.3 GB to 1.3 GB while all tabs stayed open. The freed memory is available to other apps, such as navigation or the camera.

The app detects what the system supports and shows one of two settings:

| Setting | Effect | Requirement |
|---|---|---|
| **Put unused tabs to sleep** | Less memory, no reloading | Linux 5.10 or newer |
| **Memory budget for Firefox** | Less memory, tabs reload | Other systems, after **Check** |

**Put unused tabs to sleep:** unused tabs are moved out of memory. They stay open and signed in, and they appear without reloading when they are selected. The setting is preselected and needs compressed memory or swap space.

**FuriOS:** sleeping tabs are not available since version 0.3.18. FuriOS uses Linux 4.19. On the FuriPhone FLX1s, a fault in this version of Linux made the phone restart while a tab was moved out of memory. Versions 0.3.10 to 0.3.17 offer the setting on FuriOS and should be updated. The update stops the running service and switches it off. Without an update, this command does the same:

```sh
systemctl --user disable --now ghost-prefs-tabs.service
```

**Memory budget for Firefox:** tabs that have not been used for 1.5 minutes are unloaded when Firefox uses more than about a fifth of the memory. They stay in the tab bar and reload when they are selected. The setting is optional. It is not available on systems that use ZFS, because ZFS reports too little free memory.

**Active tabs:** the visible tab and tabs that play sound or are used for calls always stay active.

**Time before sleep:** the more memory a device has, the later its tabs go to sleep. When less than a quarter of the memory is free, the time is 1.5 minutes on every device.

| Memory | Time before sleep |
|---|---|
| Up to 8 GB | 1.5 minutes |
| Up to 16 GB | 15 minutes |
| More than 16 GB | 1 hour |

## Isolation

Firefox keeps the cookies of every website apart and runs each website in its own process. Ghost_Prefs shows whether this protection is active. In addition, permissions are limited to the container tab in which they were given.

## Why not everything is disabled

Some protective settings break websites or remove useful functions. They are listed but not preselected. The app states the reason for each one, and each can be overridden individually. Examples:

| Setting | Effect |
|---|---|
| Video calls (WebRTC) | Video calls in the browser stop working. |
| 3D graphics (WebGL) | Games and 3D pages fail. |
| Strong disguise of the device | Captchas and sign-ins fail on some websites. |
| Google's lists of dangerous websites | Firefox no longer warns of fake bank pages and malware. |

## Installation

**Package:** available under [Releases](https://github.com/CaptainMorgan12/Ghost_Prefs/releases/latest).

| System | File |
|---|---|
| Debian, Ubuntu, Linux Mint, FuriOS | `.deb` |
| Fedora, openSUSE Tumbleweed | `.rpm` |
| Alpine, Nura (postmarketOS) | `.apk` |

Each file exists for two processors. Intel and AMD: `amd64` or `x86_64` in the name. ARM, for example Linux phones: `arm64` or `aarch64`.

The packages require Debian 12, Ubuntu 24.04, Linux Mint 22, Fedora 44, Alpine 3.25 or Nura 26.12, or a newer version.

In a terminal, in the download folder, the line for the system (Debian and Ubuntu, Fedora, openSUSE, Alpine and Nura):

```sh
sudo apt install ./ghost-prefs_*.deb
sudo dnf install ./ghost-prefs-*.rpm
sudo zypper install --allow-unsigned-rpm ./ghost-prefs-*.rpm
sudo apk add --allow-untrusted ./ghost-prefs-*.apk
```

`--allow-unsigned-rpm` and `--allow-untrusted` are necessary because the packages do not come from the package sources of openSUSE and Alpine. `SHA256SUMS` under Releases contains the checksums of all files.

Some app stores cannot open `.deb` files, for example GNOME Software without its add-on for Debian packages. The terminal command works there as well.

**From source,** on Debian and Ubuntu:

```sh
sudo apt install git build-essential cmake ninja-build file qt6-base-dev
git clone https://github.com/CaptainMorgan12/Ghost_Prefs.git
cd Ghost_Prefs
cmake -B build -G Ninja && ninja -C build package
sudo apt install ./build/ghost-prefs_*.deb
```

Removal: **Revert** (it also stops the service for sleeping tabs), then `sudo apt remove ghost-prefs`, `sudo dnf remove ghost-prefs`, `sudo zypper remove ghost-prefs` or `sudo apk del ghost-prefs`.

## Notes

- **Testing with a copy:** the profile name at the top opens the list of profiles with **Copy**, which creates a separate Firefox profile for tests. On small screens, it is in the menu under **Firefox profile**.
- **New Firefox versions:** **Check** scans all settings for privacy-related keywords, for example battery, clipboard or cookie, and lists new ones. Nothing is changed without a decision.
- **Google:** the warnings about dangerous websites use lists that Firefox regularly downloads from Google. For suspicious pages, Google also receives a small part of a fingerprint of the address, not the address itself. For unknown downloaded programs, Google receives the name, address, size and fingerprint. Both can be disabled under **Google**; Firefox then no longer warns.
- **Limits:** websites still see the IP address. Ghost_Prefs is not a VPN and not an ad blocker.
- **Sleeping tabs:** the work is done by a small helper program, `ghost-prefs-pageout`. The package gives it one right (`CAP_SYS_NICE`), which Linux requires for this function. The helper accepts only background tabs of Firefox that belong to the same user, and refuses everything else.
- **Privacy:** the app sends no data. **Check** also reads how much memory the device has and uses; the result stays on the device.

## Figures

| Figure | Value |
|---|---|
| Firefox version | ESR 153.8, and the new settings of 162.0.2 |
| Settings in Firefox | About 5,700, all scanned for privacy-related keywords |
| Listed settings | 247 in 129 entries |
| Recommended settings | 100 (96 in Firefox 162, which no longer has four of them), and sleeping tabs where the system supports them |
| Sources | Mozilla's documentation and source code, arkenfox, Betterfox, LibreWolf and other public lists |

## Test status

Tested with Firefox ESR 153 on Debian, unless stated otherwise. Websites were tested with version 0.3.10, contacts of Firefox 162 with version 0.3.14:

- **Telemetry:** with the recommended settings, Firefox contacted no report server in two sessions of 12 and 7 minutes, including shutdown.
- **Mozilla account:** Firefox 162 sends a daily report with the number of the account even when usage data is turned off in its settings. With the recommended settings, the report is not sent. Tested with a made-up account and a receiver on the same computer.
- **Start page:** no ads, articles or weather. A few old pictures may still load at the first start after Override.
- **Revert:** the previous values are restored. Tested for each entry.
- **Contacts:** within three minutes after the start, an untouched Firefox 162 contacted 23 servers, among them one for usage data and two for advertising. With the recommended settings, it contacted 7, none of them for usage data or advertising. ESR 153: 23 and 11 servers in 150 seconds.
- **Websites:** no difference on 49 websites and 5 captcha pages, compared with an untouched Firefox. Sign-in and captcha pages were opened, not used.
- **Systems:** version 0.3.11 was built, installed, used and removed on clean systems with Debian 12, Ubuntu 24.04 and 26.04, and the desktop and Firefox package of Linux Mint 22.3. On Arch Linux, it was built from source. Version 0.3.14 was also used on a phone with FuriOS.
- **New packages in version 0.3.13:** installed, used and removed on clean systems with Fedora 44 and the phone image of Nura 26.12, both for Intel and AMD. On openSUSE Tumbleweed, the package was installed and started, sleeping tabs were not tested there. The ARM packages were installed on Fedora 44 and Alpine 3.25, but not used on a phone yet.
- **Firefox versions:** ESR 153 and version 162, as a package, from Mozilla and as a Snap. The 567 settings that are new in version 162 are reviewed.
- **Sleeping tabs:** on each of these systems with Linux 5.10 or newer, five of six large tabs went to sleep, and their memory usage dropped from about 650 MB to 150 MB. Selected again, they responded within 30 milliseconds, without reloading.
- **Update to version 0.3.18:** on Debian 12 with Linux 4.19, the update stopped the running service of version 0.3.17 and switched it off, also for a user who was not logged in. The version was also installed on the FuriPhone FLX1s; the service is off there.

Not tested yet: forks and Flatpak. Changes are listed in [CHANGELOG.md](CHANGELOG.md).

**Bugs and missing settings:** [report an issue](https://github.com/CaptainMorgan12/Ghost_Prefs/issues/new), also available in the app under **Help**.

This is an early, unofficial version without warranty. Developed with the help of an AI, guided and tested by a person.

## Licence

[MIT](LICENSE). `data/explain.tsv` contains texts from the source code of Firefox ([MPL 2.0](https://mozilla.org/MPL/2.0/)).

Firefox is a trademark of the Mozilla Foundation in the U.S. and other countries. Ghost_Prefs is not affiliated with Mozilla.

## Credits

The list builds on the work of these projects, in alphabetical order:

- [arkenfox/user.js](https://github.com/arkenfox/user.js) (MIT)
- [Betterfox](https://github.com/yokoffing/Betterfox) (MIT)
- [cviorel/firefox-privacy-setup](https://github.com/cviorel/firefox-privacy-setup) (MIT)
- [Firefox about:config snippets by Blaumaus](https://gist.github.com/Blaumaus/45475db9265ddf558661dc010e26fab2)
- [LibreWolf settings](https://codeberg.org/librewolf/settings)
- [Mozilla](https://support.mozilla.org), for an open browser with documented settings ([source code](https://searchfox.org))

This list is not exhaustive. The descriptions were written for this project.
