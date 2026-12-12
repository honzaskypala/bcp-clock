# BCP API

- `GET https://newprod-api.bestcoastpairings.com/v2/events/<id>` → `name`, `status.started/ended/numberOfRounds/currentRound`.
  The response is ~6 KB; `parseOverview` uses an ArduinoJson filter to keep only `name` and `status`.
  Spec: https://github.com/honzaskypala/bcp-api/blob/main/bcp-api.yaml
- The event ID (also the one taken from an event URL) is trimmed and must consist of letters, digits, `-` and `_` only,
  otherwise it is treated as invalid and nothing is sent to BCP.
- `GET .../v1/events/<id>/timer?round=<n>` (no v2 exists) → `timerLength`, `startTime`, `endTime` (UTC ISO), `timerPaused`, `pausedTimeRemaining`.
  A round without a timer (also a non-existent round) returns `200 {}`, not 404. BCP has no way to cancel a started timer.
- Header `client-id: web-app`. Unofficial API.
- TLS: the certificate is verified against the roots in `lib/bcp/bcproots.cpp` (`setCACert()`, both devices). The host
  is AWS API Gateway (CNAME `*.execute-api.us-east-1.amazonaws.com`), certificate from Amazon (root Amazon Root CA 1,
  cross-signed by Starfield Services G2); Amazon Root CA 2–4, ISRG Root X1/X2 and GTS Root R1 cover a move to
  another common CA. A failed verification looks like a connection error (counts toward the reboot after 5
  failures). Dev build: `badca on` verifies against a wrong root, so every request must fail.
  The TC001 checks chain and signatures only, not the validity dates (Arduino ESP32 mbedTLS has no
  `CONFIG_MBEDTLS_HAVE_TIME_DATE`), so a wrong clock does not block the fetch; the TC002 also checks the dates.
  Tests: `test_bcp_tls` in the TC002 CMake build (live API, ctest label `network`), `tools/tc001_tls_check.sh` on a
  TC001 with the dev build.
- Responses are parsed directly from the HTTP stream (`parseOverview`/`parseTimer` `Stream&` overloads), no body
  `String`. The request is HTTP/1.0 (`useHTTP10`), so the body is never chunked (BCP sends `Content-Length`).
- A 200 whose body cannot be used (cut off, not JSON; a timer without valid `startTime`/`endTime`) takes nothing
  from the body: the data stays as it was. For the event request `lastStatus` is then `BCP_ERROR_BAD_BODY` (-100),
  which counts as a connection error (`decideRefresh`) and leaves the snapshot alone; for the timer request the last
  timer data is kept and `lastStatus` stays 200. Times accept a fraction of seconds (`...:00.000Z`).
- 404 on the event (v2) = invalid event ID (counts as a "successful" fetch, not a failure).
- Contract test of the live API: `python tools/bcp_contract.py <eventId>` (`--dump` saves responses).
