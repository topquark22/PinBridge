"""Generate SMP wire fixtures independently of the C++ implementation."""
import base64
import binascii
import sys


def wire(packet, fragment_size=93):
    payload = (len(packet) + 2).to_bytes(2, "big") + packet
    payload += binascii.crc_hqx(packet, 0).to_bytes(2, "big")
    result = bytearray()
    offset = 0
    while offset < len(payload):
        available = len(payload) - offset
        take = min(fragment_size, available)
        if available > fragment_size and available - take < 3:
            take = available - 3
        result += b"\x06\x09" if offset == 0 else b"\x04\x14"
        result += base64.b64encode(payload[offset:offset + take]) + b"\n"
        offset += take
    return result


def array(name, data):
    return f"static const uint8_t {name}[] = {{" + ", ".join(map(str, data)) + "};"


with open(sys.argv[1], "w", encoding="ascii") as output:
    output.write("#pragma once\n#include <stdint.h>\n")
    for length in range(8, 129):
        packet = bytes([8, 0, 0, length - 8, 0, 0, 42, 0])
        packet += bytes((i * 17 + length) & 255 for i in range(length - 8))
        output.write(array(f"packet{length}", packet) + "\n")
        output.write(array(f"wire{length}", wire(packet)) + "\n")
        output.write(array(f"short{length}", wire(packet, 7)) + "\n")
    output.write("struct Fixture { const uint8_t* packet; size_t length; "
                 "const uint8_t* wire; size_t wireLength; "
                 "const uint8_t* shortWire; size_t shortLength; };\n")
    output.write("static const Fixture fixtures[] = {\n")
    for length in range(8, 129):
        output.write(f"  {{packet{length}, sizeof(packet{length}), wire{length}, "
                     f"sizeof(wire{length}), short{length}, sizeof(short{length})}},\n")
    output.write("};\n")
