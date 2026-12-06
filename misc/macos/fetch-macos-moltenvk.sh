#!/bin/bash

# Fetches the official MoltenVK dylib, thinned to arm64, which
# the Vulkan renderer loads from the app bundle on macOS, and its license.

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

. ${SCRIPT_DIR}/../lib-versions.sh

ROOT_DIR="$(cd "${SCRIPT_DIR}/../.." && pwd)"

set -e

TMPDIR=$(mktemp -d)
cd "$TMPDIR"

URL="https://github.com/KhronosGroup/MoltenVK/releases/download/v${MOLTENVK_VERSION}/MoltenVK-macos.tar"
DYLIB="MoltenVK/MoltenVK/dynamic/dylib/macOS/libMoltenVK.dylib"

curl -sLO "$URL"
tar -xf MoltenVK-macos.tar MoltenVK/LICENSE "$DYLIB"

DEST_DIR="${ROOT_DIR}/code/thirdparty/libs/macos/"
mkdir -p ${DEST_DIR}

lipo "$DYLIB" -thin arm64 -output ${DEST_DIR}/libMoltenVK.dylib
cp MoltenVK/LICENSE ${DEST_DIR}/MoltenVK-LICENSE.txt
install_name_tool -id @executable_path/libMoltenVK.dylib ${DEST_DIR}/libMoltenVK.dylib
# changing the install name invalidates the ad-hoc signature
codesign --force --sign - ${DEST_DIR}/libMoltenVK.dylib

cd
rm -rf "$TMPDIR"
