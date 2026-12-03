#ifdef NDEBUG
#undef NDEBUG
#endif

#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "rfid_uplink_protocol.h"

uint16_t hook_cloud_crc16_ccitt(const uint8_t *buf, uint32_t len)
{
	uint16_t crc = 0U;

	for (uint32_t i = 0U; i < len; i++) {
		crc ^= (uint16_t)((uint16_t)buf[i] << 8);
		for (uint8_t bit = 0U; bit < 8U; bit++) {
			crc = (crc & 0x8000U) != 0U ?
				(uint16_t)((uint16_t)(crc << 1) ^ 0x1021U) :
				(uint16_t)(crc << 1);
		}
	}
	return crc;
}

static void test_empty_frame(void)
{
	static const uint8_t expected[] = {
		0xa6, 0x12, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x3f, 0xda,
	};
	uint8_t frame[RFID_UPLINK_MAX_FRAME_SIZE];
	size_t len = rfid_uplink_encode(0U, NULL, 0U, frame, sizeof(frame));

	assert(len == sizeof(expected));
	assert(memcmp(frame, expected, sizeof(expected)) == 0);
}

static void test_single_tag_frame(void)
{
	static const struct rfid_uplink_tag tag = {
		.uid = UINT32_C(0x11025543),
		.rssi = 66U,
		.flags = 0U,
	};
	static const uint8_t expected[] = {
		0xa6, 0x12, 0x00, 0x01, 0x00, 0x08, 0x01, 0x00,
		0x11, 0x02, 0x55, 0x43, 0x42, 0x00, 0x16, 0x4b,
	};
	uint8_t frame[RFID_UPLINK_MAX_FRAME_SIZE];
	size_t len = rfid_uplink_encode(1U, &tag, 1U, frame, sizeof(frame));

	assert(len == sizeof(expected));
	assert(memcmp(frame, expected, sizeof(expected)) == 0);
}

static void test_all_multibyte_fields_are_big_endian(void)
{
	static const struct rfid_uplink_tag tag = {
		.uid = UINT32_C(0x01020304),
		.rssi = 0x55U,
		.flags = RFID_UPLINK_FLAG_LOW_BATTERY,
	};
	uint8_t frame[RFID_UPLINK_MAX_FRAME_SIZE];
	size_t len = rfid_uplink_encode(UINT16_C(0x1234), &tag, 1U,
					frame, sizeof(frame));
	uint16_t calculated_crc;

	assert(len == 16U);
	assert(frame[0] == RFID_UPLINK_MAGIC);
	assert(frame[1] == RFID_UPLINK_VERSION);
	assert(frame[2] == 0x12U && frame[3] == 0x34U);
	assert(frame[4] == 0x00U && frame[5] == 0x08U);
	assert(frame[8] == 0x01U && frame[9] == 0x02U &&
	       frame[10] == 0x03U && frame[11] == 0x04U);
	calculated_crc = hook_cloud_crc16_ccitt(frame, (uint32_t)(len - 2U));
	assert(frame[len - 2U] == (uint8_t)(calculated_crc >> 8));
	assert(frame[len - 1U] == (uint8_t)(calculated_crc & 0xffU));
}

static void test_invalid_arguments(void)
{
	struct rfid_uplink_tag tags[RFID_UPLINK_MAX_TAGS + 1U] = {0};
	uint8_t frame[RFID_UPLINK_MAX_FRAME_SIZE];

	assert(rfid_uplink_encode(0U, NULL, 1U, frame, sizeof(frame)) == 0U);
	assert(rfid_uplink_encode(0U, tags, RFID_UPLINK_MAX_TAGS + 1U,
				 frame, sizeof(frame)) == 0U);
	assert(rfid_uplink_encode(0U, tags, 1U, NULL, sizeof(frame)) == 0U);
	assert(rfid_uplink_encode(0U, tags, 1U, frame, 15U) == 0U);
}

int main(void)
{
	test_empty_frame();
	test_single_tag_frame();
	test_all_multibyte_fields_are_big_endian();
	test_invalid_arguments();
	return 0;
}
