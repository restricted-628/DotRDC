"""Hand-calculated fixtures for source motion conventions, independent of assets."""
import struct
import sys
import unittest
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from practice_motion import Motion, Skeleton, rotation_blend, transform


def motion_blob(tracks, frames=21):
    # Each node has position, rotation, scale pointer/count pairs.
    data, table = 32, 48
    payload = bytearray(table + len(tracks)*24)
    struct.pack_into('<3I', payload, data, table, frames, 7)
    for node, channels in enumerate(tracks):
        for channel, keys in enumerate(channels):
            if not keys:
                continue
            struct.pack_into('<I', payload, table+node*24+channel*4, len(payload))
            struct.pack_into('<I', payload, table+node*24+12+channel*4, len(keys))
            for time, value in keys:
                payload += struct.pack('<I3'+('i' if channel == 1 else 'f'), time, *value)
    struct.pack_into('<7I', payload, 0, 0x1a544f4d, len(payload), 0, 0, len(tracks), data, 0)
    return payload


def skeleton_blob():
    payload = bytearray(112+3*64)
    struct.pack_into('<6I', payload, 0, 0x304852, 0, 0, len(payload), 112, 192)
    struct.pack_into('<f', payload, 0x64, .5)
    # Root -> child -> sibling. Root's scale must not scale its own translation.
    nodes = [((2,3,4), 0, 1, (0,0,0), 64, (10,0,0), 0),
             ((1,1,1), 0, 2, (0,0,0), 0, (1,2,3), 128),
             ((1,1,1), 7, 3, (0,0,0), 0, (9,9,9), 0)]
    for i, (scale, flags, joint, rotation, child, position, sibling) in enumerate(nodes):
        struct.pack_into('<3fHH3iI3fI', payload, 112+i*64,
                         *scale, flags, joint, *rotation, child, *position, sibling)
    return payload


class MotionDecodeTest(unittest.TestCase):
    def test_interpolation_and_constant_tracks(self):
        motion = Motion(motion_blob([[
            [(0,(0,0,0)), (10,(10,20,30)), (20,(20,40,60))],
            [(0,(65520,16,0)), (10,(16,65520,0)), (20,(48,65488,0))],
            [(0,(2,3,4)), (20,(9,9,9))]]]))
        self.assertEqual(motion.sample(0,0,5), (5,10,15))
        self.assertEqual(motion.sample(0,0,20), (20,40,60))
        self.assertEqual(motion.sample(0,1,5), (65536,0,0))
        self.assertEqual(motion.sample(0,2,10), (2,3,4))
        self.assertEqual(rotation_blend(16,65520,.75), -7)  # +.5 then truncation
        self.assertIsNone(motion.sample(1,0,0))

    def test_root_scale_child_factor_and_dfs(self):
        skeleton = Skeleton(skeleton_blob())
        rest = skeleton.palette()
        self.assertEqual(transform(rest[1], (1,1,1)), [12,3,4])
        self.assertEqual(transform(rest[2], (1,1,1)), [14,9,16])
        self.assertEqual(transform(rest[3], (1,1,1)), [12,3,4])
        motion = Motion(motion_blob([
            [[(0,(20,0,0))], None, [(0,(99,99,99))]],
            [[(0,(4,6,8))], None, [(0,(2,2,2))]],
            [[(0,(8,0,0))], None, None]]))
        coordinates = []
        posed = skeleton.palette(motion, 1, coordinates)
        # GetAnyCoordinate(1) captures DFS node1 before its joint scale.
        self.assertEqual(len(coordinates), 3)
        self.assertEqual([coordinates[1][i][3] for i in range(3)], [24,9,16])
        self.assertEqual(transform(coordinates[1], (1,1,1)), [25,10,17])
        self.assertEqual(transform(posed[1], (1,1,1)), [22,3,4])
        self.assertEqual(transform(posed[2], (1,1,1)), [28,15,24])
        self.assertEqual(transform(posed[3], (1,1,1)), [30,3,4])

    def test_bad_track_rejected(self):
        with self.assertRaises(AssertionError):
            Motion(motion_blob([[[(0,(0,0,0)), (0,(1,1,1))], None, None]]))
        bad = motion_blob([[[(0,(0,0,0))],None,None]])
        struct.pack_into('<I', bad, 48, len(bad))
        with self.assertRaises(AssertionError):
            Motion(bad)


if __name__ == '__main__':
    unittest.main()
