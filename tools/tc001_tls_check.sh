#!/bin/sh
# Checks the TLS certificate verification of the BCP API on a TC001 running the dev build (BCP mode, WiFi up)
# (c) 2025 Honza Skýpala
# WTFPL license applies
#
# Usage: tools/tc001_tls_check.sh    (tools/devmon.py must be running)
# 1. `badca on` + refresh: the request must fail in the TLS handshake (lastStatus < 0)
# 2. `badca off` + refresh: the request must be verified and answered (lastStatus 200, or 404 for an unknown event)

cd "$(dirname "$0")/.."

FETCH_WAIT=8   # seconds for the main loop to run the refresh (TLS handshake ~1-2 s)

lastStatus() {
    tools/devcmd.sh status | sed -n 's/.*lastStatus=\(-\{0,1\}[0-9]*\).*/\1/p' | head -n 1
}

refreshWith() {
    tools/devcmd.sh badca "$1" >/dev/null || exit 1
    tools/devcmd.sh refresh >/dev/null
    sleep "$FETCH_WAIT"
    lastStatus
}

FAILED=0

STATUS=$(refreshWith on)
if [ -n "$STATUS" ] && [ "$STATUS" -lt 0 ]; then
    echo "PASS wrong root CA rejected (lastStatus=$STATUS)"
else
    echo "FAIL wrong root CA: expected lastStatus < 0, got '$STATUS'"
    FAILED=1
fi

STATUS=$(refreshWith off)
if [ "$STATUS" = "200" ] || [ "$STATUS" = "404" ]; then
    echo "PASS BCP certificate verified (lastStatus=$STATUS)"
else
    echo "FAIL trusted roots: expected lastStatus 200 or 404, got '$STATUS'"
    FAILED=1
fi

exit $FAILED
