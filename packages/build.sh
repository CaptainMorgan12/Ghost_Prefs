#!/bin/sh
# Builds the package for Fedora (rpm) or Alpine and Nura (apk) in a clean system, installs it there and runs the tests. For .github/workflows/release.yml, or by hand:
# docker run --rm -v "$PWD:/src" fedora:44 sh /src/packages/build.sh      The package is in out/ afterwards.
set -eux
. /etc/os-release
cp -r /src /tmp/src
cd /tmp/src
mkdir -p /src/out
case $ID in
  fedora)
    dnf -q -y install gcc-c++ cmake ninja-build file qt6-qtbase-devel rpm-build python3 libcap
    cmake -B build -G Ninja
    ninja -C build
    (cd build && cpack -G RPM)
    python3 tests/files.py build/ghost-prefs | tail -n 1 | grep PASS
    dnf -y install ./build/ghost-prefs-*.rpm
    rpm -V ghost-prefs
    cp build/ghost-prefs-*.rpm /src/out/
    ;;
  alpine)
    apk add -q alpine-sdk cmake samurai qt6-qtbase-dev linux-headers libcap-setcap libcap-getcap python3
    adduser -D -s /bin/sh build              # not as root: the right of ghost-prefs-pageout would get lost
    addgroup build abuild
    chown -R build /tmp/src
    su build -c 'abuild-keygen -a -n'        # a key for this one build: the package is installed with --allow-untrusted
    find ~build -name '*.rsa.pub' -exec cp {} /etc/apk/keys/ \;
    su build -c 'cd packages/alpine && REPODEST=/tmp/apk abuild -d'
    p=$(find /tmp/apk -name 'ghost-prefs-[0-9]*.apk')
    apk add --allow-untrusted "$p"
    cp "$p" "/src/out/$(basename "$p" .apk).$(apk --print-arch).apk"      # the name alone does not tell for which processor
    ;;
esac
getcap /usr/libexec/ghost-prefs-pageout | grep cap_sys_nice
test -f /usr/lib/systemd/user/ghost-prefs-tabs.service
for f in /tmp/src/data/*.tsv; do cmp "$f" "/usr/share/ghost-prefs/${f##*/}"; done
QT_QPA_PLATFORM=offscreen ghost-prefs --version
