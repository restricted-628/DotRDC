"""Offline material-intensity binding, checked against retail 0x212250."""
import struct

def f32(value):
    return struct.unpack('<f', struct.pack('<f', value))[0]

def scaled_material(material, intensity):
    # SzModel_Draw: overall scales the first two intensity values; the third
    # material vector receives unit intensity. Keep source float32 ordering.
    diffuse, ambient, overall = map(f32, intensity)
    diffuse = f32(diffuse * overall)
    ambient = f32(ambient * overall)
    result = list(map(f32, material))
    # The source explicitly bypasses scaling when this material has no
    # diffuse-red component. Preserve that guard, including ambient RGB.
    if result[4] != 0:
        for i in range(3):
            result[i] = f32(result[i] * ambient)
            result[4+i] = f32(result[4+i] * diffuse)
    return result
