import struct
def crc(d):
    c=0xFFFFFFFF
    for (w,) in struct.iter_unpack('<I',d):
        c^=w
        for _ in range(32): c=((c<<1)^0x04C11DB7 if c&0x80000000 else c<<1)&0xFFFFFFFF
    return c
