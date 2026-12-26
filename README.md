# Ghost_Prefs

**Turn off telemetry, ads and AI in Firefox. Every setting is explained, and you can undo it all.**

Firefox sends usage data to Mozilla and shows ads on its start page. Many of the switches for this are hidden. Ghost_Prefs puts them in one list, says in plain words what each one does, and shows who gets your data.

![Ghost_Prefs: the list of settings, and what the selected one does](docs/window.png)

## How to use it

1. **Review:** the recommended settings are already ticked. Tap one to see what it does.
2. **Override:** applies everything that is ticked. Then restart Firefox.
3. **Revert:** brings your old settings back, whenever you like.

**Looking for something?** Type it into the search field, for example "crash report". All the other Firefox settings, more than 5,000, are there too: choose **Other settings** at the bottom left. They come with Mozilla's own short description, where there is one.

## What it turns off

- Usage data, crash reports and studies
- Ads, news and weather on the start page
- Suggestions and promotions from Mozilla
- AI features and speech recognition
- Access to battery status, motion sensors and game controllers

## What it keeps separate

Firefox already keeps the cookies of every website apart and runs each website in its own process. Ghost_Prefs shows whether this protection is still on. It also makes permissions count only in the container tab where you gave them.

## Why not everything is turned off

Some protection breaks websites, or takes away something useful. These settings are in the list too, but not ticked. The app tells you the reason, and you can override each one by itself. Some examples:

| Setting | Why it is not ticked |
|---|---|
| Search suggestions | You no longer see suggestions while typing |
| Video calls (WebRTC) | Video calls in the browser stop working |
| 3D graphics (WebGL) | Maps, games and 3D pages fail |
| Strong disguise of your device | Captchas and sign-ins fail on some websites |
| Google's lists of dangerous websites | They warn you about fake bank pages and malware, but Firefox contacts Google for them |

## What stays

- Your passwords, cookies, history and open tabs
- Firefox Sync and everything else you use
- The warnings about dangerous websites (they use Google, see below)

## Install

For Debian, Ubuntu and similar systems. Open a terminal:

```sh
sudo apt install git build-essential cmake ninja-build file qt6-base-dev
git clone https://github.com/CaptainMorgan12/Ghost_Prefs.git
cd Ghost_Prefs
cmake -B build -G Ninja && ninja -C build package
sudo apt install ./build/ghost-prefs_*.deb
```

To remove it, press **Revert**, then run `sudo apt remove ghost-prefs`.

## Good to know

- **Want to try it safely first?** Tap the profile at the top, then **Copy**. You get a second Firefox profile to experiment with.
- **After a Firefox update,** press **Check**. It shows whether your settings still work and what is new.
- **The warnings about dangerous websites contact Google.** Firefox regularly downloads lists from there. If a page looks suspicious, Google also gets a small part of a fingerprint of its address, not the address itself. For unknown programs you download, Google gets the name, address, size and fingerprint. You can turn both off under **Google** in the app, but then Firefox no longer warns you.
- **It does not make you invisible.** Websites still see your IP address. This is not a VPN or an ad blocker.
- **The app itself sends nothing.**

## In numbers

| | |
|---|---|
| Developed and tested with | Firefox ESR 153.8 |
| Settings in this version of Firefox | about 5,700 |
| Privacy and security settings in the list | 236, in 126 entries |
| Recommended and already ticked | 75 |
| Searched for words such as telemetry, cookie or battery | all of them |
| Compared with | Mozilla's documentation and source code, arkenfox, Betterfox, LibreWolf and other public lists |

**New Firefox version?** **Check** compares all its settings with the list and shows new ones that may concern your privacy. Nothing new is changed until you decide.

## Status

This is an early version. It was tested with Firefox ESR 153 on Debian:

- **Telemetry:** with the recommended settings, Firefox contacted no report server in two starts of 12 and 7 minutes, not even when closing.
- **Start page:** no more ads, articles or weather. After the first Override, restart Firefox twice: at the first start, it may still load a few old pictures.
- **Revert:** the old settings come back exactly.
- **Sign-ins and captchas:** they keep working.

Not tested yet: other Firefox versions, forks, Flatpak and Snap. The list keeps growing, see [CHANGELOG.md](CHANGELOG.md).

**Found a bug, or is a setting missing?** [Report it here](https://github.com/CaptainMorgan12/Ghost_Prefs/issues/new). The same link is in the app: **Help**, **Report a bug**.

Unofficial and without guarantee. Developed with the help of an AI, guided and tested by a person.

## Licence

[MIT](LICENSE). The file `data/explain.tsv` contains texts from Firefox' source code ([MPL 2.0](https://mozilla.org/MPL/2.0/)). Many choices were taken from [arkenfox](https://github.com/arkenfox/user.js) and [Betterfox](https://github.com/yokoffing/Betterfox) (both MIT). Thank you!

Firefox is a trademark of the Mozilla Foundation in the U.S. and other countries. Ghost_Prefs is not affiliated with Mozilla.
