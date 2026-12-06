#!/bin/sh

# Signs a DMG, submits it to Apple's notary service, staples the ticket and
# verifies the result. Needs APPLE_CERTIFICATE_ID (the signing identity) and
# an App Store Connect API key: APPLE_API_KEY (the contents of the .p8 file),
# APPLE_API_KEY_ID and, for a team key, APPLE_API_ISSUER_ID. See
# docs/macos-codesign-notarization.txt.

set -e

for VAR in APPLE_CERTIFICATE_ID APPLE_API_KEY APPLE_API_KEY_ID
do
    if [ -z "$(printenv ${VAR})" ]
    then
        echo "Error: ${VAR} is not set"
        exit 1
    fi
done

if [ "$#" -eq 0 ]
then
    echo "Usage: $0 <file.dmg>..."
    exit 1
fi

RESULT="${RUNNER_TEMP:-/tmp}/notarization.json"
KEY_FILE="${RUNNER_TEMP:-/tmp}/AuthKey_${APPLE_API_KEY_ID}.p8"

# notarytool reads the key from a file; keep it private and remove it on exit
(umask 077 && printf '%s\n' "${APPLE_API_KEY}" > "${KEY_FILE}")
trap 'rm -f "${KEY_FILE}"' EXIT

AUTH="--key ${KEY_FILE} --key-id ${APPLE_API_KEY_ID}"
if [ -n "${APPLE_API_ISSUER_ID}" ]
then
    AUTH="${AUTH} --issuer ${APPLE_API_ISSUER_ID}"
fi

for FILE in "$@"; do
    case "${FILE}" in
        *.dmg) ;;
        *) echo "Error: '${FILE}' is not a .dmg"; exit 1 ;;
    esac

    if [ ! -f "${FILE}" ]
    then
        echo "Error: '${FILE}' does not exist"
        exit 1
    fi

    echo "Checking the app signature..."
    MOUNT_POINT=$(mktemp -d)
    hdiutil attach -nobrowse -readonly -mountpoint "${MOUNT_POINT}" "${FILE}" > /dev/null
    # find doesn't follow the DMG's Applications symlink
    APPS=$(find "${MOUNT_POINT}" -maxdepth 2 -name '*.app' -type d)
    if [ -z "${APPS}" ]
    then
        echo "Error: no app found in ${FILE}"
        hdiutil detach "${MOUNT_POINT}" > /dev/null
        exit 1
    fi
    for APP in ${APPS}; do
        codesign --verify --strict --deep --verbose=2 "${APP}"
    done
    hdiutil detach "${MOUNT_POINT}" > /dev/null

    echo "Signing ${FILE}..."
    codesign --force --timestamp --sign "${APPLE_CERTIFICATE_ID}" "${FILE}"

    echo "Submitting for notarization (this can take a few minutes)..."
    xcrun notarytool submit "${FILE}" ${AUTH} \
        --wait --output-format json > "${RESULT}" || true
    # notarytool can exit non-zero for a rejected submission; the status
    # below decides, and a rejection prints Apple's log

    if ! STATUS=$(plutil -extract status raw -o - "${RESULT}" 2> /dev/null)
    then
        echo "Error: notarytool didn't return a result (check the API key secrets):"
        cat "${RESULT}"
        exit 1
    fi
    ID=$(plutil -extract id raw -o - "${RESULT}")
    echo "Notarization ${ID}: ${STATUS}"

    if [ "${STATUS}" != "Accepted" ]
    then
        xcrun notarytool log "${ID}" ${AUTH}
        exit 1
    fi

    echo "Stapling..."
    xcrun stapler staple "${FILE}"
    xcrun stapler validate "${FILE}"
    spctl --assess --type open --context context:primary-signature --verbose=2 "${FILE}"
done
