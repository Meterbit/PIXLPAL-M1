/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* Tests for the TLV walk against deliberately malformed esp_secure_cert
 * partitions, see https://github.com/espressif/esp_secure_cert_mgr/issues/34
 *
 * The partition image is selected by the build configuration and is written
 * to flash by the pytest fixture, see test_apps/qemu_test/ and the generator
 * test_apps/qemu_test/gen_malformed_partitions.py
 *
 * tlv_oob_length: a valid CA record followed by a device certificate record
 *                 whose length field claims 0x8000 bytes.
 * tlv_wrap_zero:  a single CA record whose length field makes the record
 *                 total exactly 65536 bytes, which truncates to zero in
 *                 16-bit arithmetic.
 *
 * Reaching the end of this group at all is part of the test. Before the fix
 * the wrap image made the walk loop forever.
 */

#include <stdint.h>
#include <inttypes.h>
#include "unity.h"
#include "unity_fixture.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_idf_version.h"

#include "esp_secure_cert_read.h"
#include "esp_secure_cert_tlv_read.h"
#include "esp_secure_cert_tlv_config.h"
#include "esp_secure_cert_tlv_private.h"

#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 3, 0)
#include "esp_secure_cert_write.h"
#include "esp_secure_cert_write_errors.h"
#define TEST_TLV_WRITE_SUPPORTED 1
#endif

#define TAG "test_tlv_malformed"

TEST_GROUP(tlv_malformed);

TEST_SETUP(tlv_malformed)
{
}

TEST_TEAR_DOWN(tlv_malformed)
{
}

#ifdef CONFIG_TEST_APP_TLV_MALFORMED_OOB_LENGTH

/* The CA record is complete, passes its own CRC check and sits before the
 * malformed record. A lookup for the newest CA entry must stop at the
 * malformed record and return that verified CA entry.
 */
TEST(tlv_malformed, oob_length_latest_ca_entry_is_returned)
{
    char *buffer = NULL;
    uint32_t len = 0;

    esp_err_t ret = esp_secure_cert_tlv_get_addr(ESP_SECURE_CERT_CA_CERT_TLV,
                                                 ESP_SECURE_CERT_SUBTYPE_MAX,
                                                 &buffer, &len);
    ESP_LOGI(TAG, "latest CA entry lookup returned 0x%04X, length %"PRIu32, ret, len);
    TEST_ASSERT_EQUAL(ESP_OK, ret);
    TEST_ASSERT_NOT_NULL(buffer);
    TEST_ASSERT_GREATER_THAN(0, len);
}

/* The CA record is found before the walk reaches the malformed record, so an
 * ordinary read of the CA certificate is unaffected.
 */
TEST(tlv_malformed, oob_length_ca_cert_read_succeeds)
{
    char *buffer = NULL;
    uint32_t len = 0;

    esp_err_t ret = esp_secure_cert_get_ca_cert(&buffer, &len);
    ESP_LOGI(TAG, "CA certificate read returned 0x%04X", ret);
    TEST_ASSERT_EQUAL(ESP_OK, ret);
    esp_secure_cert_free_ca_cert(buffer);
}

/* The malformed record is the device certificate itself, so that read must
 * fail rather than hand back a record it could not bound.
 */
TEST(tlv_malformed, oob_length_device_cert_read_fails)
{
    char *buffer = NULL;
    uint32_t len = 0;

    esp_err_t ret = esp_secure_cert_get_device_cert(&buffer, &len);
    ESP_LOGI(TAG, "device certificate read returned 0x%04X", ret);
    TEST_ASSERT_NOT_EQUAL(ESP_OK, ret);
}

#else /* CONFIG_TEST_APP_TLV_MALFORMED_WRAP_ZERO */

/* The only record in the partition is the malformed one, so there is no
 * verified entry to fall back on and every lookup must report a failure.
 * The walk must still terminate.
 */
TEST(tlv_malformed, wrap_zero_ca_cert_read_fails)
{
    char *buffer = NULL;
    uint32_t len = 0;

    esp_err_t ret = esp_secure_cert_get_ca_cert(&buffer, &len);
    ESP_LOGI(TAG, "CA certificate read returned 0x%04X", ret);
    TEST_ASSERT_NOT_EQUAL(ESP_OK, ret);
}

TEST(tlv_malformed, wrap_zero_latest_ca_entry_lookup_fails)
{
    char *buffer = NULL;
    uint32_t len = 0;

    esp_err_t ret = esp_secure_cert_tlv_get_addr(ESP_SECURE_CERT_CA_CERT_TLV,
                                                 ESP_SECURE_CERT_SUBTYPE_MAX,
                                                 &buffer, &len);
    ESP_LOGI(TAG, "latest CA entry lookup returned 0x%04X", ret);
    TEST_ASSERT_NOT_EQUAL(ESP_OK, ret);
}

TEST(tlv_malformed, wrap_zero_device_cert_read_fails)
{
    char *buffer = NULL;
    uint32_t len = 0;

    esp_err_t ret = esp_secure_cert_get_device_cert(&buffer, &len);
    ESP_LOGI(TAG, "device certificate read returned 0x%04X", ret);
    TEST_ASSERT_NOT_EQUAL(ESP_OK, ret);
}

#endif /* CONFIG_TEST_APP_TLV_MALFORMED_OOB_LENGTH */

/* A malformed list must not be reported as "no integrity TLV present",
 * because a caller cannot tell an unprotected partition from a damaged one.
 */
TEST(tlv_malformed, partition_integrity_reports_a_malformed_list)
{
    esp_err_t ret = esp_secure_cert_verify_partition_integrity();
    ESP_LOGI(TAG, "partition integrity check returned 0x%04X", ret);
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_STATE, ret);
}

#ifdef TEST_TLV_WRITE_SUPPORTED
/* The end of a malformed list is not a usable write offset. Appending must be
 * refused instead of writing from the start of the partition and destroying
 * the records that are still intact.
 */
TEST(tlv_malformed, append_is_refused)
{
    const uint8_t test_data[] = {0xDE, 0xAD, 0xBE, 0xEF};
    esp_secure_cert_tlv_info_t tlv_info = {
        .type = ESP_SECURE_CERT_USER_DATA_1,
        .subtype = ESP_SECURE_CERT_SUBTYPE_0,
        .data = (char *)test_data,
        .length = sizeof(test_data),
        .flags = 0
    };

    esp_err_t ret = esp_secure_cert_append_tlv(&tlv_info, NULL);
    ESP_LOGI(TAG, "append returned 0x%04X", ret);
    TEST_ASSERT_EQUAL(ESP_ERR_SECURE_CERT_WRITE_OFFSET_INVALID, ret);
}
#endif /* TEST_TLV_WRITE_SUPPORTED */

TEST_GROUP_RUNNER(tlv_malformed)
{
    ESP_LOGI(TAG, "================================================================");
#ifdef CONFIG_TEST_APP_TLV_MALFORMED_OOB_LENGTH
    ESP_LOGI(TAG, "Malformed TLV partition tests, image: out of bounds length");
    RUN_TEST_CASE(tlv_malformed, oob_length_latest_ca_entry_is_returned);
    RUN_TEST_CASE(tlv_malformed, oob_length_ca_cert_read_succeeds);
    RUN_TEST_CASE(tlv_malformed, oob_length_device_cert_read_fails);
#else
    ESP_LOGI(TAG, "Malformed TLV partition tests, image: length wraps to zero");
    RUN_TEST_CASE(tlv_malformed, wrap_zero_ca_cert_read_fails);
    RUN_TEST_CASE(tlv_malformed, wrap_zero_latest_ca_entry_lookup_fails);
    RUN_TEST_CASE(tlv_malformed, wrap_zero_device_cert_read_fails);
#endif
    RUN_TEST_CASE(tlv_malformed, partition_integrity_reports_a_malformed_list);
#ifdef TEST_TLV_WRITE_SUPPORTED
    RUN_TEST_CASE(tlv_malformed, append_is_refused);
#endif
    ESP_LOGI(TAG, "Malformed TLV partition tests completed");
    ESP_LOGI(TAG, "================================================================");
}
