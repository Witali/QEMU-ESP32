"""Public, deterministic FAT16 test medium; no device or game data required."""
import hashlib
import struct
from pathlib import Path

SECTORS = 32768
DATA_LBA = 289
FILE_SECTORS = 128


def payload_sector(index):
    return bytes((i * 73 + index * 17 + 29) & 255 for i in range(512))


def make_image(path):
    image = bytearray(SECTORS * 512)
    image[:3] = b'\xeb\x3c\x90'
    image[3:11] = b'QEMUTEST'
    struct.pack_into('<HBHBHHBHHHII', image, 11,
                     512, 1, 1, 2, 512, SECTORS, 0xf8, 128, 32, 64, 0, 0)
    image[36:39] = b'\x80\x00\x29'
    struct.pack_into('<I', image, 39, 0x12345678)
    image[43:54] = b'QEMU TIMING'
    image[54:62] = b'FAT16   '
    image[510:512] = b'\x55\xaa'
    fat = bytearray(128 * 512)
    struct.pack_into('<HH', fat, 0, 0xfff8, 0xffff)
    for cluster in range(2, FILE_SECTORS + 2):
        struct.pack_into('<H', fat, cluster * 2,
                         cluster + 1 if cluster < FILE_SECTORS + 1 else 0xffff)
    image[512:129 * 512] = fat
    image[129 * 512:257 * 512] = fat
    root = 257 * 512
    image[root:root + 11] = b'TIMING  BIN'
    image[root + 11] = 0x20
    struct.pack_into('<H', image, root + 26, 2)
    struct.pack_into('<I', image, root + 28, FILE_SECTORS * 512)
    payload = b''.join(payload_sector(i) for i in range(FILE_SECTORS))
    image[DATA_LBA * 512:(DATA_LBA + FILE_SECTORS) * 512] = payload
    Path(path).write_bytes(image)
    return dict(image_sha256=hashlib.sha256(image).hexdigest(),
                payload_sha256=hashlib.sha256(payload).hexdigest(),
                data_lba=DATA_LBA, payload_bytes=len(payload))
