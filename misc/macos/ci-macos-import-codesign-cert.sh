#!/bin/sh

# Imports the Developer ID Application certificate from GitHub secrets into a
# temporary keychain so codesign can use it. See
# docs/macos-codesign-notarization.txt.

set -e

if [ -z "${APPLE_CERTIFICATE_P12_BASE64}" ] || [ -z "${APPLE_CERTIFICATE_PASSWORD}" ]
then
    echo "Error: APPLE_CERTIFICATE_P12_BASE64 and APPLE_CERTIFICATE_PASSWORD must be set"
    exit 1
fi

KEYCHAIN="${RUNNER_TEMP:-/tmp}/build.keychain-db"
CERTIFICATE_P12_FILE="${RUNNER_TEMP:-/tmp}/certificate.p12"
KEYCHAIN_PASSWORD=$(openssl rand -hex 16)

echo "${APPLE_CERTIFICATE_P12_BASE64}" | base64 --decode > "${CERTIFICATE_P12_FILE}"

echo "Creating keychain..."
security create-keychain -p "${KEYCHAIN_PASSWORD}" "${KEYCHAIN}"
# Don't lock the keychain partway through the build
security set-keychain-settings -lut 21600 "${KEYCHAIN}"
security unlock-keychain -p "${KEYCHAIN_PASSWORD}" "${KEYCHAIN}"

echo "Importing certificate..."
security import "${CERTIFICATE_P12_FILE}" -k "${KEYCHAIN}" \
    -P "${APPLE_CERTIFICATE_PASSWORD}" -f pkcs12 -T /usr/bin/codesign
security set-key-partition-list -S apple-tool:,apple: -s \
    -k "${KEYCHAIN_PASSWORD}" "${KEYCHAIN}" > /dev/null
rm -f "${CERTIFICATE_P12_FILE}"

# Put the keychain first in the search list so codesign finds the identity
security list-keychains -d user -s "${KEYCHAIN}" \
    $(security list-keychains -d user | tr -d '"')

security find-identity -v -p codesigning "${KEYCHAIN}"
