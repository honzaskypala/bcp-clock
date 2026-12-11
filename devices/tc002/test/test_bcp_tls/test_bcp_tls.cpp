// Tests of the TLS certificate verification of the BCP API (lib/bcp over the TC002 WiFiClientSecure shim)
// (c) 2025 Honza Skýpala
// WTFPL license applies
//
// The request tests contact the live BCP API (ctest label "network"; skip offline with `ctest -LE network`).

#include <unity.h>
#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <bcpevent.h>
#include <bcproots.h>
#include <mbedtls/x509_crt.h>
#include <psa/crypto.h>
#include <string.h>

void setUp() {}
void tearDown() { BCPEvent.setWrongRootCa(false); }

static const int ROOT_CA_COUNT = 8;
static const char* MISSING_EVENT_ID = "ClaudeTlsTestNoSuchEvent";  // BCP answers 404 for an unknown event
static const char* BCP_URL = "https://newprod-api.bestcoastpairings.com/v2/events/ClaudeTlsTestNoSuchEvent";

// ---- Root certificates ----

static int countParsedCerts(const char* pem, int* failed) {
    mbedtls_x509_crt chain;
    mbedtls_x509_crt_init(&chain);
    *failed = mbedtls_x509_crt_parse(&chain, reinterpret_cast<const unsigned char*>(pem), strlen(pem) + 1);
    int count = 0;
    for (const mbedtls_x509_crt* c = &chain; c && c->raw.len > 0; c = c->next) {
        if (c->MBEDTLS_PRIVATE(ca_istrue)) count++;  // private member in mbedTLS 3.x
    }
    mbedtls_x509_crt_free(&chain);
    return count;
}

void test_root_cas_all_parse() {
    int failed = -1;
    TEST_ASSERT_EQUAL_INT(ROOT_CA_COUNT, countParsedCerts(BCP_ROOT_CAS_PEM, &failed));
    TEST_ASSERT_EQUAL_INT(0, failed);  // 0 = every certificate parsed, > 0 = that many skipped
}

void test_wrong_root_ca_parses() {
    int failed = -1;
    TEST_ASSERT_EQUAL_INT(1, countParsedCerts(BCP_WRONG_ROOT_CA_PEM, &failed));
    TEST_ASSERT_EQUAL_INT(0, failed);
}

// ---- Requests through CBCPEvent (the production code path) ----

void test_bcp_request_verified_with_root_cas() {
    BCPEvent.setID(MISSING_EVENT_ID);
    BCPEvent.refreshData();
    TEST_ASSERT_EQUAL_INT(HTTP_CODE_NOT_FOUND, BCPEvent.lastStatus());  // handshake verified, BCP answered
    TEST_ASSERT_TRUE(BCPEvent.isInvalid());
}

void test_bcp_request_fails_with_wrong_root_ca() {
    BCPEvent.setID(MISSING_EVENT_ID);
    BCPEvent.setWrongRootCa(true);
    BCPEvent.refreshData();
    TEST_ASSERT_LESS_THAN_INT(0, BCPEvent.lastStatus());  // connection error: the certificate did not verify
    TEST_ASSERT_FALSE(BCPEvent.isInvalid());
}

// ---- WiFiClientSecure shim ----

static int getWith(void (*configure)(WiFiClientSecure&)) {
    WiFiClientSecure client;
    configure(client);
    HTTPClient http;
    if (!http.begin(client, BCP_URL)) return -100;
    http.addHeader("client-id", "web-app");
    int status = http.GET();
    http.end();
    return status;
}

void test_shim_fails_without_root_cas() {
    TEST_ASSERT_LESS_THAN_INT(0, getWith([](WiFiClientSecure&) {}));
}

void test_shim_insecure_still_connects() {
    TEST_ASSERT_EQUAL_INT(HTTP_CODE_NOT_FOUND, getWith([](WiFiClientSecure& c) { c.setInsecure(); }));
}

int main() {
    psa_crypto_init();  // key parsing in mbedTLS 3.x may go through PSA crypto
    UNITY_BEGIN();
    RUN_TEST(test_root_cas_all_parse);
    RUN_TEST(test_wrong_root_ca_parses);
    RUN_TEST(test_bcp_request_verified_with_root_cas);
    RUN_TEST(test_bcp_request_fails_with_wrong_root_ca);
    RUN_TEST(test_shim_fails_without_root_cas);
    RUN_TEST(test_shim_insecure_still_connects);
    return UNITY_END();
}
