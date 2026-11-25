#!/bin/sh
# Stage the private host tools the AppImage carries for hosts that cannot
# install packages without layering and a reboot (Fedora Atomic, Bazzite…).
# setup-waydroid.py copies this tree to /usr/local/lib/anvildroid-controller/tools,
# the directory deb/rpm/pkg packages fill with stage-image-tools.sh.
#
#   aapt, apksigner   Google build-tools 35.0.0 (Apache-2.0), as in packages
#   jre/, java        minimal OpenJDK runtime made by jlink (GPL-2.0 + CE)
#   slirp4netns       upstream static release (GPL-2.0)
#   patchelf          upstream static release (GPL-3.0)
#
# Upstream binaries are pinned by SHA-256 and cached in target/tools/host-tools.
set -eu
umask 022
ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
DEST=${1:?destination directory or --fetch-only required}
CACHE=${ANVILDROID_HOST_TOOLS_CACHE:-$ROOT/target/tools/host-tools}

SLIRP_VERSION=1.3.7
SLIRP_URL=https://github.com/rootless-containers/slirp4netns/releases/download/v$SLIRP_VERSION/slirp4netns-x86_64
SLIRP_SHA256=1c177694fe6bf299debfd8ff601a2ee3c4f7554d9983acdf1f854a6b34d53e70
PATCHELF_VERSION=0.19.3
PATCHELF_URL=https://github.com/NixOS/patchelf/releases/download/$PATCHELF_VERSION/patchelf-$PATCHELF_VERSION-x86_64.tar.gz
PATCHELF_SHA256=38861b171079e440b25ac86483284f690d0ee7921dba98b0c8fe04a9b0a11667
# apksigner needs only these (jdeps --print-module-deps lib/apksigner.jar).
JRE_MODULES=java.base,java.logging

fetch() { # url sha256 file
  if [ ! -s "$CACHE/$3" ] || ! printf '%s  %s\n' "$2" "$CACHE/$3" | sha256sum --check --status; then
    command -v curl >/dev/null 2>&1 || { echo "curl is required to fetch $1 (or run --fetch-only first)" >&2; exit 1; }
    mkdir -p "$CACHE"
    curl -fsSL --retry 3 -o "$CACHE/$3.part" "$1"
    printf '%s  %s\n' "$2" "$CACHE/$3.part" | sha256sum --check --status || {
      rm -f "$CACHE/$3.part"; echo "Checksum mismatch for $1" >&2; exit 1; }
    mv "$CACHE/$3.part" "$CACHE/$3"
  fi
}

license() { # name of a common GPL text
  for candidate in "/usr/share/common-licenses/$1" "/usr/share/licenses/common/$1/license.txt"; do
    [ -s "$candidate" ] && { printf '%s\n' "$candidate"; return; }
  done
  echo "Missing license text $1 (install base-files)" >&2
  exit 1
}

fetch "$SLIRP_URL" "$SLIRP_SHA256" "slirp4netns-$SLIRP_VERSION"
fetch "$PATCHELF_URL" "$PATCHELF_SHA256" "patchelf-$PATCHELF_VERSION.tar.gz"
# The AppImage build container has no curl: its wrapper fetches on the host first.
[ "$DEST" = --fetch-only ] && exit 0

if [ -d "${JAVA_HOME:-}" ] && [ -x "$JAVA_HOME/bin/jlink" ]; then JLINK=$JAVA_HOME/bin/jlink; else JLINK=$(command -v jlink || true); fi
[ -n "$JLINK" ] || { echo 'jlink (a full JDK) is required to bundle the Java runtime' >&2; exit 1; }

rm -rf "$DEST"
sh "$ROOT/scripts/stage-image-tools.sh" "$DEST"

"$JLINK" --add-modules "$JRE_MODULES" --strip-debug --no-man-pages --no-header-files --output "$DEST/jre"
"$DEST/jre/bin/java" -version >/dev/null 2>&1 || { echo 'Bundled Java runtime does not start' >&2; exit 1; }
ln -s jre/bin/java "$DEST/java"

install -m 0755 "$CACHE/slirp4netns-$SLIRP_VERSION" "$DEST/slirp4netns"
unpack=$(mktemp -d)
tar -xzf "$CACHE/patchelf-$PATCHELF_VERSION.tar.gz" -C "$unpack" ./bin/patchelf
install -m 0755 "$unpack/bin/patchelf" "$DEST/patchelf"
rm -rf "$unpack"
"$DEST/patchelf" --version >/dev/null

mkdir -p "$DEST/licenses"
install -m 0644 "$(license GPL-2)" "$DEST/licenses/slirp4netns-GPL-2.0.txt"
install -m 0644 "$(license GPL-3)" "$DEST/licenses/patchelf-GPL-3.0.txt"
cat > "$DEST/licenses/SOURCES.txt" <<EOF
Unmodified upstream binaries bundled with AnvilDroid; corresponding source:

slirp4netns $SLIRP_VERSION (GPL-2.0-or-later)
  binary: $SLIRP_URL
  sha256: $SLIRP_SHA256
  source: https://github.com/rootless-containers/slirp4netns/archive/refs/tags/v$SLIRP_VERSION.tar.gz

patchelf $PATCHELF_VERSION (GPL-3.0-or-later)
  binary: $PATCHELF_URL
  sha256: $PATCHELF_SHA256
  source: https://github.com/NixOS/patchelf/archive/refs/tags/$PATCHELF_VERSION.tar.gz

jre/ is an OpenJDK runtime image made by jlink ($JRE_MODULES) from
$("$DEST/jre/bin/java" -version 2>&1 | head -n 1)
  license: jre/legal/ (GPL-2.0 with the Classpath Exception)
  source: https://openjdk.org/ and your JDK vendor's source archive

aapt, apksigner: Android SDK build-tools 35.0.0, see NOTICE.txt (Apache-2.0).
EOF

# Manifest checked by setup-waydroid.py before it installs the tree: one line
# per entry, "sha256 <hex> <path>" for files and "link <target> <path>".
(
  cd "$DEST"
  find . -mindepth 1 \( -type f -o -type l \) -print | LC_ALL=C sort | while IFS= read -r path; do
    path=${path#./}
    if [ -L "$path" ]; then
      printf 'link %s %s\n' "$(readlink "$path")" "$path"
    else
      printf 'sha256 %s %s\n' "$(sha256sum "$path" | cut -d' ' -f1)" "$path"
    fi
  done
) > "$DEST.manifest"
mv "$DEST.manifest" "$DEST/.anvildroid-bundle"
echo "Host tools staged: $DEST ($(du -sh "$DEST" | cut -f1))"
