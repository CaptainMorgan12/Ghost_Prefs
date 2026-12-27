# Ghost_Prefs

**Disables telemetry, ads and AI in Firefox. Each listed setting is documented with its source, and each override can be reverted.**

By default, Firefox sends usage data to Mozilla and shows ads on its start page. Many of the related settings are only accessible in `about:config`. Ghost_Prefs lists them by topic, with a description, the default and current value, the recipient of data, and the source: Mozilla's documentation, the source code of Firefox, or a measurement.

![Ghost_Prefs: the list of settings and the description of the selected one](docs/window.png)

**Mobile friendly:** on small screens, the list fills the window and the description opens on its own page. In landscape, both are shown side by side.

![Ghost_Prefs in phone size: list, description and landscape](docs/phone.png)

## Usage

1. **Review:** recommended settings are preselected. Selecting an entry displays its description.
2. **Override:** applies the selection. Selected settings are written to `user.js` and `prefs.js` of the Firefox profile; settings that are no longer selected get their previous values back.
3. **Revert:** restores the previous values of all selected settings.

Changes can be made while Firefox is open, any number of times. They take effect after a restart of Firefox.

**Search:** fuzzy search by name and description, for example "crash report". Typing errors are tolerated.

**Other settings:** the remaining 5,000+ Firefox settings, with Mozilla's description where available.

**Check:** reads the settings in effect from Firefox and detects new ones after an update.

## Disabled by default

- Usage data, crash reports and studies
- Ads, news and weather on the start page
- Suggestions and promotions from Mozilla
- AI features and speech recognition
- Access to battery status, motion sensors and game controllers
- Mozilla account and Sync, if not in use
- Requests to certificate issuers about visited websites
- Access of websites to the home network without a question

## Not changed

- **Services in use,** for example a Mozilla account with Sync, a chosen DNS service or copy-protected video. Ghost_Prefs detects them.
- **Settings that were changed manually** in Firefox
- **Passwords, cookies, history and open tabs**
- **Warnings about dangerous websites.** They rely on Google, see [Notes](#notes).

## Memory

Applying the recommended settings can reduce the memory usage of Firefox by about half. On the phone used for testing, it dropped from 2.6 GB to 1.2 GB while all tabs stayed open. The freed memory is available to other apps, such as navigation or the camera.

The following settings are provided dynamically, based on what the app detects on the device. Only one of them is shown.

| Setting | When it is shown | What it does | Preselected |
|---|---|---|---|
| **Put unused tabs to sleep** | The operating system can move a single tab out of memory. FuriOS supports this, for example. | Tabs that have not been used for 1.5 minutes are moved out of memory. They stay open and signed in, and they appear without reloading when they are selected. | Yes |
| **Memory budget for Firefox** | The operating system cannot do this. The setting becomes available after **Check** has read the memory of the device. | Tabs that have not been used for 1.5 minutes are unloaded when Firefox uses more than about a fifth of the memory. They stay in the tab bar and reload when they are selected. | No |

On systems that use ZFS, the memory budget is shown as not available, because ZFS reports too little free memory.

The visible tab and tabs that play sound or are used for calls always stay active.

## Isolation

Firefox keeps the cookies of every website apart and runs each website in its own process. Ghost_Prefs shows whether this protection is active. In addition, permissions are limited to the container tab in which they were given.

## Why not everything is disabled

Some protective settings break websites or remove useful functions. They are listed but not preselected. The app states the reason for each one, and each can be overridden individually. Examples:

| Setting | Reason |
|---|---|
| Search suggestions | No suggestions appear while typing |
| Video calls (WebRTC) | Video calls in the browser stop working |
| 3D graphics (WebGL) | Games and 3D pages fail |
| Strong disguise of the device | Captchas and sign-ins fail on some websites |
| Google's lists of dangerous websites | They warn of fake bank pages and malware, but Firefox contacts Google for them |

## Installation

**Package:** available under [Releases](https://github.com/CaptainMorgan12/Ghost_Prefs/releases/latest) for Debian 12 and newer, Ubuntu 24.04 and newer, and FuriOS.

| Processor | File |
|---|---|
| Intel and AMD | `ghost-prefs_<version>_amd64.deb` |
| ARM, for example Linux phones | `ghost-prefs_<version>_arm64.deb` |

In a terminal, in the download folder:

```sh
sudo apt install ./ghost-prefs_*.deb
```

Some app stores cannot open `.deb` files, for example GNOME Software without its add-on for Debian packages. The terminal command works there as well.

**From source:**

```sh
sudo apt install git build-essential cmake ninja-build file qt6-base-dev
git clone https://github.com/CaptainMorgan12/Ghost_Prefs.git
cd Ghost_Prefs
cmake -B build -G Ninja && ninja -C build package
sudo apt install ./build/ghost-prefs_*.deb
```

Removal: **Revert** (it also stops the service for sleeping tabs), then `sudo apt remove ghost-prefs`.

## Notes

- **Testing with a copy:** the profile name at the top opens the list of profiles with **Copy**, which creates a separate Firefox profile for tests. On small screens, it is in the menu under **Firefox profile**.
- **New Firefox versions:** **Check** scans all settings for privacy-related keywords, for example battery, clipboard or cookie, and lists new ones. Nothing is changed without a decision.
- **Google:** the warnings about dangerous websites use lists that Firefox regularly downloads from Google. For suspicious pages, Google also receives a small part of a fingerprint of the address, not the address itself. For unknown downloaded programs, Google receives the name, address, size and fingerprint. Both can be disabled under **Google**; Firefox then no longer warns.
- **Limits:** websites still see the IP address. Ghost_Prefs is not a VPN and not an ad blocker.
- **Privacy:** the app sends no data. **Check** also reads how much memory the device has and uses; the result stays on the device.

## Figures

| | |
|---|---|
| Based on | Firefox ESR 153.8 |
| Settings in this version | about 5,700, all scanned for privacy-related keywords |
| Listed | 240 settings in 128 entries |
| Recommended | 81 settings, and sleeping tabs where the system supports them |
| Sources | Mozilla's documentation and source code, arkenfox, Betterfox, LibreWolf and other public lists |

## Test status

Tested with Firefox ESR 153 on Debian:

- **Telemetry:** with the recommended settings, Firefox contacted no report server in two sessions of 12 and 7 minutes, including shutdown.
- **Start page:** no ads, articles or weather. A few old pictures may still load at the first start after Override.
- **Revert:** the previous values are restored. Tested for each entry.
- **Contacts:** within 150 seconds after the start, an untouched Firefox contacted 23 servers, with the recommended settings 11.
- **Websites:** no difference on 49 websites and 5 captcha pages, compared with an untouched Firefox. Sign-in and captcha pages were opened, not used.
- **Packages:** version 0.3.5 was installed, started and removed on clean systems with Debian 12, 13 and forky, Ubuntu 24.04 and 26.04, and FuriOS (ARM systems emulated). Version 0.3.6 was also installed and used on a phone with FuriOS.

Not tested yet: other Firefox versions, forks, Flatpak and Snap. Changes are listed in [CHANGELOG.md](CHANGELOG.md).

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
