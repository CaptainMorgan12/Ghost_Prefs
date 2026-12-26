# Ghost_Prefs

**Disables telemetry, ads and AI in Firefox. Each listed setting is documented with its source, and each override can be reverted.**

By default, Firefox sends usage data to Mozilla and shows ads on its start page. Many of the related settings are only accessible in `about:config`. Ghost_Prefs lists them by topic, with a description, the default and current value, the recipient of data, and the source: Mozilla's documentation, the source code of Firefox, or a measurement.

![Ghost_Prefs: the list of settings and the description of the selected one](docs/window.png)

## Usage

1. **Review:** recommended settings are preselected. Selecting an entry displays its description.
2. **Override:** writes the selected settings to `user.js` and `prefs.js` of the Firefox profile. They take effect after a restart of Firefox.
3. **Revert:** restores the previous values.

**Search:** fuzzy search by name and description, for example "crash report". Typing errors are tolerated.

**Other settings:** the remaining 5,000 and more Firefox settings, with Mozilla's description where available.

**Check:** reads the settings in effect from Firefox and detects new ones after an update.

## Disabled by default

- Usage data, crash reports and studies
- Ads, news and weather on the start page
- Suggestions and promotions from Mozilla
- AI features and speech recognition
- Access to battery status, motion sensors and game controllers
- Mozilla account and Sync, if not in use

## Not changed

- **Services in use,** for example a Mozilla account with Sync, a chosen DNS service or copy-protected video. Ghost_Prefs detects them.
- **Settings that were changed manually** in Firefox
- **Passwords, cookies, history and open tabs**
- **Warnings about dangerous websites.** They rely on Google, see [Notes](#notes).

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

Debian, Ubuntu and similar systems:

```sh
sudo apt install git build-essential cmake ninja-build file qt6-base-dev
git clone https://github.com/CaptainMorgan12/Ghost_Prefs.git
cd Ghost_Prefs
cmake -B build -G Ninja && ninja -C build package
sudo apt install ./build/ghost-prefs_*.deb
```

Removal: **Revert**, then `sudo apt remove ghost-prefs`.

## Notes

- **Testing with a copy:** the profile bar at the top contains **Copy**, which creates a separate Firefox profile for tests.
- **New Firefox versions:** **Check** scans all settings for privacy-related keywords, for example battery, clipboard or cookie, and lists new ones. Nothing is changed without a decision.
- **Google:** the warnings about dangerous websites use lists that Firefox regularly downloads from Google. For suspicious pages, Google also receives a small part of a fingerprint of the address, not the address itself. For unknown downloaded programs, Google receives the name, address, size and fingerprint. Both can be disabled under **Google**; Firefox then no longer warns.
- **Limits:** websites still see the IP address. Ghost_Prefs is not a VPN and not an ad blocker.
- **Privacy:** the app sends no data.

## Figures

| | |
|---|---|
| Based on | Firefox ESR 153.8 |
| Settings in this version | about 5,700, all scanned for privacy-related keywords |
| Listed | 237 settings in 127 entries |
| Recommended | 76 settings |
| Sources | Mozilla's documentation and source code, arkenfox, Betterfox, LibreWolf and other public lists |

## Test status

Tested with Firefox ESR 153 on Debian:

- **Telemetry:** with the recommended settings, Firefox contacted no report server in two sessions of 12 and 7 minutes, including shutdown.
- **Start page:** no ads, articles or weather. A few old pictures may still load at the first start after Override.
- **Revert:** the previous values are restored. Tested for each entry.
- **Sign-ins and captchas:** no change.

Not tested yet: other Firefox versions, forks, Flatpak and Snap. Changes are listed in [CHANGELOG.md](CHANGELOG.md).

**Bugs and missing settings:** [report an issue](https://github.com/CaptainMorgan12/Ghost_Prefs/issues/new), also available in the app under **Help**.

This is an early, unofficial version without warranty. Developed with the help of an AI, guided and tested by a person.

## Licence

[MIT](LICENSE). `data/explain.tsv` contains texts from the source code of Firefox ([MPL 2.0](https://mozilla.org/MPL/2.0/)). Many choices are based on [arkenfox](https://github.com/arkenfox/user.js) and [Betterfox](https://github.com/yokoffing/Betterfox) (both MIT).

Firefox is a trademark of the Mozilla Foundation in the U.S. and other countries. Ghost_Prefs is not affiliated with Mozilla.
