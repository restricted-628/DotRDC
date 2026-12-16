import unittest

from .shared_window_layout import WINDOW, emit, validate


class SharedWindowLayout(unittest.TestCase):
    def setUp(self):
        self.base = 0x8c540000
        self.slot = dict(name="effect_exec", profile="p1", base=self.base, bytes=WINDOW)
        self.members = [
            dict(name=f"{family}{i:03}", slot="effect_exec", used_extent_bytes=20318,
                 identity=dict(abi_profile=1, execution_base=self.base, slot_bytes=WINDOW,
                               package_bytes=22532, entry_offset=0))
            for family, count in (("b", 683), ("c", 78), ("m", 1)) for i in range(count)
        ]
        self.project = dict(slots=[self.slot], members=self.members)

    def test_unpadded_member_and_exact_fit(self):
        self.assertEqual(WINDOW, 20 * 1024)
        self.assertIn(". += 0x5000;", emit(self.base))
        self.members[0]["used_extent_bytes"] = WINDOW
        self.assertEqual(validate(self.project), self.base)

    def test_reject_extent_overflow(self):
        self.members[0]["used_extent_bytes"] = WINDOW + 1
        with self.assertRaisesRegex(ValueError, "b000: loaded extent"):
            validate(self.project)

    def test_reject_previous_package(self):
        self.members[0]["identity"]["slot_bytes"] = 56 * 1024
        with self.assertRaisesRegex(ValueError, "wrong package window"):
            validate(self.project)

    def test_keep_page_aligned_base(self):
        self.slot["base"] += 32
        with self.assertRaisesRegex(ValueError, "aligned"):
            validate(self.project)
