# Changelog

## 0.3.18 (2026-12-30)

- Fixed: on the FuriPhone FLX1s, "Put unused tabs to sleep" could make the phone restart, because of a fault in its version of Linux (4.19). The setting is no longer available on FuriOS and on other systems with Linux older than 5.10. The update stops the running service and switches it off, and the app states the reason under "Memory budget for Firefox"
- Versions 0.3.10 to 0.3.17 on FuriOS: until the update is installed, `systemctl --user disable --now ghost-prefs-tabs.service` switches the setting off
- With Linux 5.10 or newer, sleeping tabs work as before. They use another function of Linux

## 0.3.17 (2026-12-27)

- Fixed: the open window used the processor every two seconds, even in the background. It now uses no processor time while it is not in use
- Fixed: after "Restart now", Firefox was in rare cases closed and not opened again
- Fixed: the service for sleeping tabs uses no processor time while Firefox is closed. The start of Firefox wakes it up

## 0.3.16 (2026-12-27)

- Changed: the search covers the selected topic. A link leads to the results of the other topics, and the words stay when another topic is selected. The search also works in "New settings"
- Changed: "Show earlier decisions" lists those for the installed version of Firefox. Settings ignored earlier are marked under "Other settings"
- Added: the other 419 new settings of Firefox 162 are reviewed as well, each with the reason why it is left as it is
- Added: loading of pages in advance at the request of a website stays off if Mozilla switches it on
- Changed: **Check** recognizes more names that may concern privacy

## 0.3.15 (2026-12-27)

- Added: Firefox 162. All 148 settings that are new since ESR 153 are reviewed, each with a description and the reason why it is changed or left as it is
- Added: five of them are turned off by default: a daily report with the number of the Mozilla account, which Firefox sends even when usage data is turned off in its settings, a count of refused pages, advertising for Firefox Relay, widgets made by AI and speech recognition by AI
- Changed: settings that the installed version of Firefox no longer has are not selected. The entry says so, and they can still be selected by hand
- Changed: a setting that was added manually and is part of the list since appears only once, in its entry
- Fixed: with Firefox 162, about 20 settings were shown as already off after **Check** although they were on. **Override** wrote them all the same. **Check** has to be run once more

## 0.3.14 (2026-12-27)

- Changed: a new setting leaves the list "New settings" once it is ignored or added. "Show earlier decisions" brings the decided ones back
- Changed: Ignore and Undecided restore the previous value of a setting that is already applied
- Changed: Override is available on the page "New settings" on phones
- Added: settings proposed by an early version that turned out to have no privacy benefit are pointed out, with a description of what they do
- Fixed: on phones, long names of new settings wrap, and the table always fits the screen
- Fixed: on phones, the keyboard no longer opens when a list is touched
- Fixed: no value is proposed for sandbox settings and for `general.config`, which Linux phones use for their adjustments of Firefox

## 0.3.13 (2026-12-27)

- Added: packages for Fedora and openSUSE Tumbleweed (`.rpm`) and for Alpine and Nura, formerly postmarketOS (`.apk`), each for Intel/AMD and ARM

## 0.3.12 (2026-12-27)

- Added: the switch "Support Firefox" is turned off together with the ads on the start page
- Added: the selection is kept when the app is closed without Override
- Added: the number of pending settings below the list is a link that shows only these settings. The state says "after restart" until Firefox has been restarted
- Changed: the daily add-on report to Mozilla and error reports of websites to other companies are turned off by default
- Changed: "Loading before a click" and "Country lookup" are turned off by default, because both reveal the IP address without a need
- Changed: search suggestions, trending searches and the news page after updates are turned off by default. Settings that were changed manually in Firefox stay
- Changed: the chatbot in the page menu is turned off by default, unless a chatbot is in use
- Changed: "Translation of pages" is an entry of its own under AI
- Changed: wider description, narrower columns; "Exposes data to" is now called "Exposes data"
- Fixed: AI that was blocked in the settings of Firefox stays blocked, the chatbot in the sidebar included

## 0.3.11 (2026-12-27)

- Added: sleeping tabs on computers and tablets with Linux 5.10 or newer, not only on phones
- Added: the time before a tab goes to sleep depends on the memory of the device
- Added: settings that a version of Firefox no longer lists are created all the same, because some of them are still in use
- Changed: clearer descriptions of the memory settings
- Fixed: Check works with newer versions of Firefox (tested with 162)
- Fixed: the confirmation of "Select all" fits on every screen
- Fixed: margins, colours and highlighting on desktops other than KDE
- Fixed: a new value applied while Firefox was open could remain after Revert
- Fixed: settings of an earlier version that are no longer part of the app are restored with the next Override

## 0.3.10 (2026-12-27)

- Added: topic Performance. "Put unused tabs to sleep" moves tabs that are not in use out of memory without closing or loading them again, on systems that support it
- Added: "Memory budget for Firefox" (optional) for other systems: unused tabs are unloaded, with a threshold worked out by Check
- Changed: "DRM module from Google" is now recommended, unless copy-protected video is in use
- Changed: Check also reads the memory of the device; nothing is sent

## 0.3.9 (2026-12-26)

- Changed: recommended are now also "Gaps in the protection of the home network" and "Certificate check at the issuer"
- Fixed: after a restart of Firefox, the open window still showed settings as waiting
- Fixed: "Container tabs" was shown as changed in Firefox versions that have them disabled by default
- Changed: descriptions of 14 optional settings, based on tests with websites

## 0.3.8 (2026-12-26)

- Added: Override also restores settings that are no longer selected
- Changed: any number of changes, including Revert, while Firefox is open; a restart is offered, not required
- Changed: "Select all" asks before it includes "Right-click menus of websites", because the override covers the menus of websites
- Fixed: overrides had no effect when an existing line in `user.js` set another value

## 0.3.7 (2026-12-26)

- Added: mobile-friendly layout, portrait and landscape
- Added: movable dividers and columns that keep their place; the description can be hidden
- Added: marks where a list continues, and clearer sections
- Added: settings of Firefox 151 reviewed
- Changed: profile, search and help share one row
- Changed: new settings are decided with buttons, several at once
- Changed: description of the accent colour, tested with pictures
- Fixed: new settings get a proposed value only where the private side is known

## 0.3.6 (2026-12-26)

- Fixed: after one new override, all earlier ones were shown as waiting for the next start
- Fixed: Override writes only new selections; settings enabled again in Firefox are no longer overwritten

## 0.3.5 (2026-12-26)

- Added: packages for Intel/AMD and ARM, built and tested by GitHub Actions
- Added: credits
- Changed: descriptions distinguish data sent by Firefox, data exposed to websites, and access across websites

## 0.3.4 (2026-12-26)

- Added: Mozilla account and Sync are disabled if not in use, and never changed if in use
- Changed: neutral wording in the app and the README
- Fixed: too strong statements about WebGL, right-click menus and background programs
- Fixed: "Keeping the screen on" used a setting without effect

## 0.3.3 (2026-12-26)

- First public version
