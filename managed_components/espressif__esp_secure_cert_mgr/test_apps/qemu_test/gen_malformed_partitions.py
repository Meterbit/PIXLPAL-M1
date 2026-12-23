#!/usr/bin/env python3
#
# SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
#
# SPDX-License-Identifier: Apache-2.0
#
"""Generate the malformed esp_secure_cert TLV partition images used by the
QEMU tests.

The images reproduce the two failure modes reported in
https://github.com/espressif/esp_secure_cert_mgr/issues/34 .

TLV on-flash layout (little endian), see private_include/esp_secure_cert_tlv_private.h:
    header: magic u32 (0xBA5EBA11) | flags u8 | reserved[3] | type u8 | subtype u8 | length u16
    value:  <length> bytes
    pad:    value padded to a multiple of 16
    footer: crc u32 = esp_crc32_le(UINT32_MAX, header + value + pad)

Usage:
    python gen_malformed_partitions.py [output_dir]

The default output directory is the directory that holds this script. Each
image is written to <output_dir>/<name>/<name>.bin, which is the layout the
pytest helper setup_flash_image_for_qemu() expects.
"""
import os
import struct
import sys
import zlib

MAGIC = 0xBA5EBA11
ALIGN = 16
PART_SIZE = 0x2000  # 8 KB, matches test_apps/partitions.csv

# TLV types, see include/esp_secure_cert_tlv_config.h
CA_CERT = 0
DEV_CERT = 1

CA = (b"-----BEGIN CERTIFICATE-----\n"
      b"issue34-ca-cert-payload-BBBBBBBB\n"
      b"-----END CERTIFICATE-----\n\x00")
DEV = (b"-----BEGIN CERTIFICATE-----\n"
       b"issue34-device-cert-payload-AAAA\n"
       b"-----END CERTIFICATE-----\n\x00")


def crc32_le(data):
    """Match esp_crc32_le(UINT32_MAX, data, len) as computed on the device."""
    return zlib.crc32(data, 0xFFFFFFFF) & 0xFFFFFFFF


def tlv(type_, subtype, value, flags=0, length_override=None):
    """Build one TLV record. length_override writes a length field that does
    not describe the value, which is how the malformed records are made."""
    length = len(value) if length_override is None else length_override
    pad_len = (ALIGN - (len(value) % ALIGN)) % ALIGN
    header = struct.pack('<IB3sBBH', MAGIC, flags, b'\x00\x00\x00',
                         type_, subtype, length)
    body = header + value + (b'\x00' * pad_len)
    return body + struct.pack('<I', crc32_le(body))


def write_image(out_dir, name, blob):
    assert len(blob) <= PART_SIZE, f'{len(blob)} bytes does not fit in {PART_SIZE}'
    path = os.path.join(out_dir, name)
    os.makedirs(path, exist_ok=True)
    out = os.path.join(path, f'{name}.bin')
    with open(out, 'wb') as f:
        f.write(blob + b'\xff' * (PART_SIZE - len(blob)))
    print(f'{name:16s} {len(blob):5d} bytes of records -> {out}')


def main():
    out_dir = sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(
        os.path.abspath(__file__))

    # A valid CA record followed by a device certificate record whose length
    # field claims 0x8000 bytes, far past the end of the 8 KB partition.
    # The CA record is complete and passes its own CRC check, so a lookup for
    # the newest CA entry must still succeed while the device certificate
    # lookup must fail.
    write_image(out_dir, 'tlv_oob_length',
                tlv(CA_CERT, 0, CA) + tlv(DEV_CERT, 0, DEV,
                                          length_override=0x8000))

    # A single CA record with length 0xFFF0. Header (12) + value (0xFFF0) +
    # padding (0) + footer (4) is exactly 65536, which truncates to zero in
    # 16-bit arithmetic. The walk used to advance by zero bytes and never
    # terminate.
    write_image(out_dir, 'tlv_wrap_zero',
                tlv(CA_CERT, 0, CA, length_override=0xFFF0))


if __name__ == '__main__':
    main()
