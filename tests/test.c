// SPDX-License-Identifier: Apache-2.0
#include "protocol.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct { uint8_t cmd, value, size; unsigned ms; } step_t;
static const step_t trace[] = {
    {0xc0,1,1,0}, {0xc2,1,1,0}, {0xac,1,1,0}, {0xab,0,1,0},
    {0xaa,1,1,0}, {0xad,1,1,1000}, {0xab,0,1,0}, {0xaa,1,1,0},
    {0x01,0,0,120}, {0x36,0,1,0}, {0x11,0,1,120}, {0x29,0,1,20},
};
typedef struct { unsigned index, stop; } test_t;

static int check(void *ctx, uint8_t cmd, const uint8_t *data, size_t size, unsigned ms)
{
    test_t *t = ctx;
    assert(t->index < sizeof trace / sizeof *trace);
    const step_t expected = trace[t->index++];
    assert(cmd == expected.cmd && size == expected.size && ms == expected.ms);
    assert(size ? data && *data == expected.value : !data);
    return t->index == t->stop ? 1234 : ESP_OK;
}

static int light(void *ctx, uint8_t cmd, const uint8_t *data, size_t size, unsigned ms)
{
    test_t *t = ctx;
    assert(size == 1 && !ms);
    if (t->index++ == 0) assert(cmd == 0xab && *data == t->stop);
    else assert(cmd == 0xaa && *data == 1);
    return ESP_OK;
}

int main(void)
{
    for (int failure = 0; failure <= 12; ++failure) {
        test_t t = {.stop = failure};
        int err = p4c_configure(check, &t);
        if (!err) err = p4c_dcs(check, &t);
        assert(err == (failure ? 1234 : ESP_OK));
        assert(t.index == (unsigned)(failure ? failure : 12));
    }
    for (unsigned i = 0; i <= 100; ++i) {
        test_t t = {.stop = 255 - (i * 255 + 50) / 100};
        assert(p4c_brightness_pair(light, &t, i) == ESP_OK && t.index == 2);
    }
    assert(p4c_brightness_pair(light, NULL, 101) == ESP_ERR_INVALID_ARG);
    uint8_t packet[8 * P4C_MAX_CONTACTS] = {0};
    p4c_touch_t report;
    for (unsigned x = 0; x < 1280; x++) {
        for (unsigned y = 0; y < 800; y++) {
            packet[1] = 799 - y;
            packet[2] = (799 - y) >> 8;
            packet[3] = x;
            packet[4] = x >> 8;
            assert(p4c_decode(packet, 1, &report) == ESP_OK);
            assert(report.fresh && report.count == 1);
            assert(report.points[0].x == x && report.points[0].y == y);
        }
    }
    for (int i = 0; i < 10; ++i) packet[8*i] = i;
    assert(p4c_decode(packet, 10, &report) == ESP_OK && report.count == 10);
    for (int i = 0; i < 10; ++i) assert(report.points[i].id == i);
    packet[8 * 9 + 4] = 5; // 1280
    assert(p4c_decode(packet, 10, &report) == ESP_ERR_INVALID_RESPONSE && !report.fresh);
    packet[1] = 32;
    packet[2] = 3; // 800
    assert(p4c_decode(packet, 1, &report) == ESP_ERR_INVALID_RESPONSE && !report.fresh);
    assert(p4c_decode(packet, 11, &report) == ESP_ERR_INVALID_SIZE && !report.fresh);
    assert(p4c_decode(packet, 0, &report) == ESP_OK && report.fresh && report.count == 0);
    puts("PASS: startup trace, 12 failure positions, brightness, 1024000 pixels, contacts and release");
}
