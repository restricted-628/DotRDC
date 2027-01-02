"""Verified inputs and typed overlay contract for the optional Practice build."""

import hashlib
from pathlib import Path
import re
import subprocess
import sys

if __package__:
    from .render_sites import LEGACY
    from .render_source_progress import NO_DRAW
else:
    from render_sites import LEGACY
    from render_source_progress import NO_DRAW


NAME = "practice-effects-v1"
RESIDENT_FLAGS = (
    "-DDOTR_DREAMCAST_BATTLE_POOL",
    "-DDOTR_BATTLE_FLARE_OWNER",
    "-DDOTR_DREAMCAST_PRACTICE_CLASH",
    "-DDOTR_DREAMCAST_PRACTICE_MARKERS",
    "-DDOTR_DREAMCAST_PRACTICE_AFTERIMAGES",
    "-DDOTR_DREAMCAST_PRACTICE_FIELD_GLOW",
    "-DDOTR_DREAMCAST_PRACTICE_BOARDS",
    "-DDOTR_DREAMCAST_PRACTICE_C611",
    "-DDOTR_DREAMCAST_PRACTICE_FLAMES",
    "-DDOTR_DREAMCAST_PRACTICE_C523",
    "-DDOTR_DREAMCAST_PRACTICE_HOMING",
    "-DDOTR_DREAMCAST_PRACTICE_SEALS",
    *("-DDOTR_DREAMCAST_PRACTICE_C" + card for card in ("500", "513", "514", "557", "601", "603", "612", "613")),
)
GRAPHICS = (
    "battle_pool", "battle_sprite",
    "practice_seal", "practice_homing", "practice_c500", "practice_c500_flash", "practice_c500_strip", "practice_c500_tail",
    "practice_field_glow", "practice_c513", "practice_c557", "practice_c604_numeral", "practice_c605_flakes",
    "practice_c603", "practice_c611", "practice_c612", "practice_marker", "practice_flame",
)
EMITTERS = ("b197", "b227", "b514")
FOUNTAINS = ("b269", "b447", "b489", "b496", "b545")
DRIFTS = ("b057", "b416")
BEAMS = ("b047", "b102", "b600")
ARC_SHOTS = frozenset(("b164", "b210", "b609"))
ARC = {
    "b110": "ring needle bolt spark ribbon".split(),
    "b459": "ring needle bolt spark ribbon".split(),
    "b460": "ring needle bolt spark ribbon".split(),
    "b469": "ring needle bolt spark ribbon".split(),
    "b164": "ring needle bolt ribbon fade pool".split(),
    "b586": "ring needle bolt ribbon fade pool".split(),
    "b609": "ring needle bolt ribbon fade pool".split(),
    "b210": "ring needle bolt ribbon fade".split(),
    "b536": "ring needle bolt fade ribbon".split(),
    "b559": "ring needle bolt ribbon fade".split(),
    "b410": "ring needle bolt spark ribbon fade core".split(),
    "b497": "ring needle bolt spark ribbon fade core".split(),
    "b190": "ring needle bolt ribbon".split(),
    "b075": "smoke ribbon blade ring needle".split(),
    "b076": "smoke ribbon blade core ring".split(),
    "b171": "blade ribbon ring needle core".split(),
    "b042": "smoke ring core ribbon blade spiral".split(),
    "b155": "smoke ring core ribbon blade spiral".split(),
    "b160": "smoke ring core ribbon blade spiral".split(),
    "b473": "smoke ribbon blade core ring spiral".split(),
    "b024": "smoke ring ribbon spiral blade".split(),
    "b050": "smoke ring ribbon spiral blade".split(),
    "b239": "smoke ribbon blade spiral ring".split(),
    "b251": "blade pool ring column fade needle ribbon".split(),
    "b368": "blade pool ring column fade needle ribbon".split(),
    "b480": "smoke blade ring ribbon needle fade pool column".split(),
    "b109": "smoke ring core blade column fade needle pool".split(),
    "b240": "smoke ring core column fade needle pool".split(),
    "b095": "smoke ring column needle pool".split(),
    "b213": "ring core blade column fade needle pool".split(),
    "b534": "ring column blade needle pool".split(),
    "b035": "ring needle fade".split(),
    "b077": "smoke blade needle core ring pool fade".split(),
    "b090": "smoke blade ring core needle pool fade".split(),
    "b208": "blade ring needle fade ribbon".split(),
    "b230": "blade ring needle fade pool ribbon".split(),
    "b245": "smoke blade ring core needle pool fade".split(),
    "b254": "ring needle pool fade core".split(),
    "b288": "blade ring needle fade ribbon".split(),
    "b478": "smoke blade ring ribbon needle fade pool".split(),
    "b525": "ring needle pool fade ribbon".split(),
    "b772": "blade ring needle fade ribbon".split(),
    "b843": "smoke blade pool ring needle fade ribbon core".split(),
}
SHOWERS = ("b103", "b244", "b274", "b419")
RADIALS = ("b236", "b396", "b549", "b606", "b631")
ORBITS = ("b425", "b428", "b520", "b760", "b547", "b615", *RADIALS)
BURSTS = ("b100", "b141", "b261", "b587", "b599", "b643")
ROWS = ("b008", "b086", "b350", "b538", "b636")
RIPPLES = tuple("b048 b204 b226 b243 b253 b474 b578 b604 b619 b622 b639".split())
RIPPLE_IMPORTS = {"_dotr_ripple_grid", "_dotr_ripple_sprite"}
JITTER = (*ROWS, "b038", "b276", "b278", "b356", "b515", "b517", "b548", "b595", "b618")
CELL_CLOCKS = {
    **dict.fromkeys(("c500", "c601", "c604"), "_dotr_effect_step_cell"),
    **dict.fromkeys(("c557", "c605", "c612"), "_dotr_effect_step_particle"),
}
B_WAVES = frozenset("b059 b199 b032 b097 b128 b158 b131 b176 b177 b196 b201 b285 b375 b649".split())
B_FLARES = frozenset("""
b398
b059 b199
b010 b029 b044 b051 b070 b078 b099 b137 b172 b173 b179 b224 b229 b367 b369
b370 b381 b408 b439 b444 b449 b455 b526 b532 b553 b601 b629 b715 b716 b748
""".split())
B_SPRITES = B_WAVES | B_FLARES | frozenset("""
b083
b033 b379 b706
b011 b040 b125 b132 b265 b508 b712 b758 b853
b023 b126 b181 b407 b463 b761
b062 b535
b002 b005 b061 b063 b085 b091 b104 b114 b122 b133
b162 b200 b238 b241 b255 b299 b351 b380 b387 b404
b405 b437 b461 b462 b468 b510 b558 b561 b568 b579
b596 b603 b605 b608 b645 b710 b762 b844
""".split())
B_TRACK_WRITERS = {
    "_dotr_mesh_prepare": frozenset((
        "b000 b001 b007 b013 b015 b021 b025 b026 b028 b036 b037 b039 b043 b049 b055 b067 "
        "b074 b079 b087 b101 b105 b107 b113 b117 b118 b127 b129 b135 b138 b140 b142 b143 b145 "
        "b146 b147 b154 b157 b166 b168 b169 b174 b184 b185 b186 b187 b211 b220 b221 b223 b231 "
        "b262 b263 b273 b275 b277 b289 b298 b360 b364 b366 b385 b391 b395 b401 b409 b421 "
        "b423 b427 b435 b436 b438 b452 b464 b467 b486 b487 b523 b540 b542 b551 b556 b557 "
        "b576 b581 b591 b607 b610 b613 b621 b628 b634 b635 b637 b638 b642 b644 b648 b719 "
        "b728 b736 b740 b741 b742 b752 b753 b773 b848 b851"
    ).split()),
    "_dotr_mesh_particle": frozenset("b848 b169 b435 b752 b001 b026 b036 b037 b360 b464 b635 b648 b364 b742 b127 b143 b146 b157 b223 b436 b486 b638 b140 b154 b007 b013 b021 b028 b039 b079 b107 b118 b142 b166 b642 b728".split()),
    "_dotr_mesh_cell": frozenset("b848 b752 b000 b026 b036 b360 b464 b635 b289 b364 b127 b129 b223 b638 b049 b140 b013 b021 b028 b079 b107 b113 b118 b142 b421 b728 b773".split()),
    "_dotr_mesh_rect": frozenset("b015 b848 b101 b186 b435 b542 b557 b752 b391 b719 b001 b000 b036 b037 b074 b360 b464 b467 b635 b364 b556 b581 b644 b742 b127 b129 b138 b146 b157 b184 b211 b223 b231 b427 b436 b452 b486 b634 b049 b140 b147 b637 b487 b007 b013 b021 b028 b043 b107 b113 b118 b142 b145 b166 b174 b221 b395 b401 b421 b523 b642 b728 b773 b851".split()),
}
B_ORDERED_TRAILS = frozenset("b049 b140 b147 b154 b637".split())
B_TRACKS = B_ORDERED_TRAILS | frozenset("""
b015 b457 b583 b598 b848
b106 b123 b198 b268 b458 b617 b626 b700 b767 b101 b169 b186 b435 b542 b557 b591 b736 b752 b025 b067 b187 b298 b391 b719 b001 b000 b087
b026 b036 b037 b074 b360 b464 b467 b540 b635 b648 b135
b289 b364 b385 b556 b581 b644 b742
b127 b129 b138 b143 b146 b157 b168 b184 b185 b211 b223 b231 b234 b263 b273 b275 b423 b427 b436 b438 b452 b486 b576 b607 b610 b621 b628 b634 b638 b753
b487
b007 b013 b021 b028 b039 b043 b055 b079 b105 b107 b113 b117
b118 b142 b145 b166 b174 b220 b221 b262 b277 b366 b395 b401
b409 b421 b523 b551 b613 b642 b728 b740 b741 b773 b851
""".split())
B_MODEL_SHOTS = frozenset("b015 b066 b152 b151 b182 b217 b216 b222 b361 b296 b373 b376 b389 b424 b440 b466 b453 b457 b483 b490 b504 b511 b543 b583 b598 b612 b711 b717 b713 b705 b704 b739 b738 b723 b726 b725 b765 b766 b768 b848 b106 b123 b198 b268 b458 b617 b626 b700 b767 b101 b169 b186 b435 b542 b557 b591 b736 b752 b025 b067 b187 b298 b391 b719 b001 b000 b087 b471 b215 b006 b012 b088 b093 b098 b180 b282 b359 b456 b465 b482 b528 b554 b560 b585 b592 b750 b003 b016 b017 b092 b116 b124 b183 b202 b206 b225 b232 b252 b256 b259 b264 b287 b362 b432 b485 b491 b492 b529 b546 b550 b555 b564 b593 b611 b632 b734 b746 b747 b770 b771 b847 b009 b022 b030 b031 b167 b374 b382 b441 b472 b488 b518 b744 b754 b755 b769".split())
B_SHOT_POST = frozenset("b066 b151 b182 b217 b216 b222 b296 b373 b376 b389 b424 b440 b466 b453 b511 b612 b711 b713 b705 b704 b739 b738 b723 b726 b725 b765 b766 b768".split())
B_SCREEN_BOTH = {"b015", "b216", "b711", "b738"}
B_SHOT_FRAMES = frozenset("b457 b583 b598 b106 b123 b198 b268 b458 b626 b700 b767".split())
B_SHOT_TILES = B_SHOT_FRAMES | {"b617"}
B_SCREEN_ORDERED = B_MODEL_SHOTS | frozenset("b083 b398 b026 b033 b036 b037 b074 b080 b205 b360 b379 b388 b397 b413 b464 b467 b540 b567 b635 b706 b014 b054 b153 b156 b209 b212 b237 b242 b248 b250 b291 b352 b358 b372 b392 b420 b429 b442 b450 b451 b502 b614 b616 b623 b624 b625 b722 b724 b727 b729 b730 b846".split())
B_SCREEN_AT = frozenset("b015 b066 b152 b151 b182 b217 b216 b222 b296 b373 b376 b389 b424 b440 b466 b453 b511 b543 b612 b711 b717 b713 b705 b704 b739 b738 b723 b726 b725 b765 b766 b617 b101 b169 b186 b435 b542 b557 b591 b736 b752 b003 b116 b124 b555 b770".split())
B_SCREEN_BACK = frozenset("b736 b000 b135 b165 b648 b271".split())
B_SCREEN_POINT = frozenset("b015 b066 b152 b151 b182 b217 b216 b222 b361 b373 b376 b424 b466 b453 b457 b490 b504 b511 b543 b583 b598 b612 b711 b717 b713 b705 b704 b739 b738 b723 b726 b725 b765 b766 b768 b848 b106 b123 b198 b268 b458 b617 b626 b700 b767 b101 b169 b186 b435 b542 b557 b591 b736 b752 b025 b067 b187 b298 b391 b719 b001 b000 b087 b012 b088 b093 b180 b359 b456 b585 b009 b022 b030 b031 b124 b167 b252 b259 b374 b382 b441 b472 b488 b518 b529 b744 b746 b754 b755 b769 b770 b014 b153 b420 b722 b729 b730 b846".split())
B_SCREEN_CORNERS = frozenset("b066 b151 b182 b217 b216 b222 b296 b373 b376 b389 b424 b440 b466 b483 b511 b612 b711 b713 b704 b739 b738 b723 b726 b725 b765 b766 b471 b006 b012 b088 b093 b359 b456 b528 b554 b560 b592 b009 b022 b030 b031 b167 b374 b382 b441 b472 b518 b744 b754 b755 b769 b054 b156 b209 b212 b237 b242 b248 b250 b291 b352 b358 b372 b429 b442 b450 b451 b502 b614 b616 b623 b624 b625 b724 b727 b729 b730 b846".split())
B_CONTROLLERS = {"b850"} | B_SCREEN_ORDERED | B_SCREEN_BACK | B_SPRITES | B_TRACKS | frozenset("""
b249 b371 b541 b575 b630
b136
b378
b058 b060 b089 b159
b004 b018 b019 b020 b027 b034 b041 b045 b046 b052 b053 b056
b064 b065 b068 b069 b073 b081 b082 b084 b094 b108 b111 b112
b115 b119 b120 b121 b130 b134 b139 b144 b148 b149 b161 b163
b170 b178 b189 b191 b192 b193 b194 b195 b203 b207 b218 b219
b228 b233 b235 b247 b257 b258 b260 b266 b267 b270 b279 b280
b281 b283 b284 b286 b292 b293 b294 b297 b353 b354 b355 b357
b363 b377 b383 b384 b386 b390 b393 b394 b400 b402 b403 b406
b411 b414 b415 b417 b418 b422 b426 b430 b433 b434 b443 b445
b448 b476 b477 b479 b481 b484 b493 b494 b495 b498 b499 b500
b501 b503 b505 b506 b509 b513 b516 b521 b522 b524 b527 b530
b531 b533 b537 b539 b544 b552 b566 b569 b570 b572 b573 b574
b577 b580 b582 b588 b589 b590 b594 b597 b627 b640 b641 b646
b701 b702 b703 b707 b708 b709 b714 b718 b721 b731 b732 b733
b735 b743 b745 b749 b751 b756 b757 b759 b763 b764 b774 b845
b849 b852
""".split())
B_MESH = frozenset("""
b072 b150 b175 b188 b214 b246 b290 b295 b399
b412 b431 b446 b454 b470 b475 b507 b512 b519
b562 b563 b565 b571 b584 b602 b620 b633 b647
""".split())
B_DEPTH = frozenset("""
b034 b041 b081 b084 b178 b283 b363 b400 b406 b415 b506 b539 b574
b577 b590 b646 b703 b707 b721 b732 b733 b735 b745 b759 b764 b849
""".split())
B_CORNERS = {"b249", "b371", "b575"} | (B_MESH - {"b150", "b188", "b454", "b475", "b507"})
C_SCENES = frozenset("""
c017 c021 c024 c035 c056 c059 c061 c062 c063 c505 c507 c508 c512 c516 c525 c529
c534 c536 c537 c541 c542 c543 c544 c546 c548 c555 c560 c600 c602 c610 c620 c621 c625
""".split())
# Exact per-member imports; full sheets and fractional cell animation are
# independent, and C610 must not silently lose its intact second card.
C_TRAILS = frozenset("c536 c537 c541 c542 c543 c600".split())
C_SCENE_WRITERS = {
    "_dotr_c_scene_beam_row": {"c621"},
    "_dotr_c_scene_submit": C_SCENES - {"c610"},
    "_dotr_c_scene_bind": C_TRAILS,
    "_dotr_c_scene_pose": C_TRAILS,
    "_dotr_c_scene_card": {"c610"},
    "_dotr_mesh_prepare": frozenset("c017 c021 c024 c056 c059 c061 c062 c063 c505 c507 c508 c512 c516 c525 c529 c534 c536 c537 c541 c542 c543 c544 c546 c548 c555 c560 c600 c602 c620 c621 c625".split()),
    "_dotr_mesh_paint": frozenset("c035 c059 c062".split()),
    "_dotr_mesh_cell": frozenset("c505 c507 c508 c512 c516 c534 c536 c537 c541 c542 c543 c544 c560 c600".split()),
    "_dotr_mesh_half": frozenset("c505 c529".split()),
    "_dotr_mesh_particle": frozenset("c505 c507 c525 c546 c548 c555 c620 c621".split()),
    "_dotr_mesh_rect": frozenset("c505 c508 c512 c516 c525 c529 c534 c536 c537 c541 c542 c543 c544 c546 c555 c600 c602 c620 c625".split()),
}
MEMBER_FLAGS = {
    **dict.fromkeys(B_CONTROLLERS, ("",)),
    **dict.fromkeys(B_MESH, ("",)),
    **dict.fromkeys(C_SCENES, ("",)),
    **dict.fromkeys(ARC, ("",)),
    **dict.fromkeys((*FOUNTAINS, *DRIFTS, *BEAMS, *SHOWERS), ("",)),
    **dict.fromkeys(ORBITS, ("",)),
    **dict.fromkeys(BURSTS, ("",)),
    **dict.fromkeys(EMITTERS, ("",)),
    **dict.fromkeys(RIPPLES, ("",)),
    **dict.fromkeys(JITTER, ("",)),
    "b096": ("",),
    "b272": ("SPRITE",),
    "m000": ("",),
    "c518": ("",), "c533": ("",),
    "c509": ("",), "c547": ("",),
    "c006": ("",), "c015": ("",),
    "c030": ("",), "c031": ("",), "c051": ("",),
    "c022": ("",), "c026": ("",), "c027": ("",),
    "c020": ("",), "c034": ("",),
    "c501": ("",), "c502": ("",),
    "c500": ("FLASH", "STRIP", "TAIL", "PARTICLES"),
    "c503": ("",), "c523": ("",), "c540": ("",), "c545": ("",),
    "c538": ("",), "c615": ("",),
    "c513": ("",), "c514": ("",), "c531": ("",), "c532": ("",),
    "c557": ("",),
    **dict.fromkeys(NO_DRAW, ()),
    "c601": ("",),
    "c603": ("",),
    "c604": ("CARDS", "NUMERAL", "SPARKS", "GLOW"),
    "c605": ("CARDS", "FLAKES"),
    "c606": ("",), "c607": ("",), "c608": ("",),
    "c611": ("",), "c612": ("",),
    "c613": ("",),
}
DRAW_IMPORTS = {
    "c610": {"frame", "raster"}, "c602": {"scatter"},
    "c006": {"box", "mote"}, "c015": {"icon", "halo"},
    "c030": {"column"}, "c031": {"flash"}, "c051": {"sheet"},
    "c022": {"band"}, "c026": {"ring"}, "c027": {"glow"},
    "c020": {"drop", "wave"}, "c034": {"light"},
    "m000": {"model"},
    "c518": {"quad"}, "c533": {"quad"},
    "c509": {"quad","trail_group"}, "c547": {"quad","trail_group"},
    "c501": {"frame", "flash"}, "c502": {"frame", "flash"},
    "c606": {"triangles"}, "c607": {"triangles"}, "c608": {"triangles"},
    "c500": {"flash", "strip_quad", "tail_face", "particle"},
    "c503": {"emit"}, "c523": {"emit"}, "c545": {"emit"},
    "c538": {"bind", "card"}, "c540": {"bind", "card"}, "c615": {"bind", "card"},
    "c513": {"quad"}, "c514": {"fan"}, "c531": {"fan"}, "c532": {"fan"},
    "c557": {"draw"},
    "c601": {"card", "spark", "glow"},
    "c603": {"card", "quad", "tile8"},
    "c604": {"card", "numeral", "spark", "glow", "slash"},
    "c605": {"card", "flake", "flame"},
    "c611": {"frame"}, "c612": {"sprite"},
    "c613": {"quad"},
}
ASSETS = {
    "UI/SEALS.PVR": "00f94405e8c6e785923f7377623f318f628733ca815f8fb8f697fe5f3181cdcf",
    "UI/HOMING.PVR": "1f9035575405ba596b8416c78c5991fdd5443030f4ecd91fbf844af33b138e66",
    "UI/DUELFAN.PVR": "18640e6f64d069583e9fc69d5e1a704cb2b16d9744dd6674700b44bb6155e6a6",
    "UI/DUELMOTE.PVR": "a6cf26cbb95e085547f4ac35526830a65e234ae151a48fb7fbe3a3a373e11fd3",
    "UI/DUELFX.PVR": "d1e3ddb6ca8f0eee4d438afc867eaed539ed3a753315e85c5aed789de479a46d",
    "UI/DUELNUM.PVR": "607f83eea9670612375362bdb0df443be06c13261094851867bbb7b6f25f4dad",
    "UI/DUELSPRK.PVR": "9943f7cbd0803bc1c29299dc3da30921fdb62b9ed3f733553eb61556c7bdf10b",
    "UI/DUELGLOW.PVR": "bd3b4ee5cf3476e147b3ffd6ff3489bc94eda02127a79719617786b805afb060",
    "UI/DUELCRS.PVR": "8f75a151ba0cf75c075f780fcfd23b9e72b4dd38058406bdfbf3656adfe9213f",
    "UI/DUELBOLT.PVR": "188adcbb9fcaa01992605701254543d5dc24aedf43979a5f42ecbe21a3ab0e94",
    "UI/DUELHIT.PVR": "699a36981913db733758c1fb83d3436fad251623b3b991c0aa6b8c115df17f3e",
    "UI/DUELPT2.PVR": "f6ffff0139b5afb9b84206eab09be157178919e19fbeaa3bac54acce2377dc0a",
}
LESSON_PAGES_SHA256 = "11e7381c5cb62ca7c3be1c9ebe40e9fa461f7c6cacf9fb8c1ed403d0f531a562"
HUD_TEXTURES = {
    "UI/MAPLEPAD.PVR": "9c75fa9252afc4954bd9f4a21cd7062b9d542ca68a45dfee69c0123a78f03081",
    "UI/LESSON.PVR": "9c5569c7ec9f40c2bd30866e843354d6627f8559c7dcd098e40cf31bf7f6dd0c",
}
# Match the archive to the SDK, not just to a list of known hashes.
SH4DER_BY_SDK = {
    "57bf4067273f7418674ec8cd7b7a2ea715bbab8c":
        "48b1ca7d8cb516902c8de8fdf9a5756d6b1ec3fd3d50a3311146671c197d71a1",
    "90e55b6fac2d0d034140a7f9051684e5518c7166":
        "2087289702ac5afb79f83ca454281008a644210015a28463ea7c28105b6fc205",
    "c1cfe58632b74534e5edd5796114dfe83567788e":
        "1803d1c557df027e960a5c9dc07a4b267e6cd546b0b2164f29f2a73ac6e81680",
    "97a997f67e49d92a1d8e9a81ea5cdc2061a588bb":
        "701140e8ab3111e3aefabfb7293730822a05a580022f125643e5284f4e78e4a9",
    "f10518f5c36b2fd1a0bc12ec337c3b2d252c86e9":
        "acbaf82856fb8a3216add0240888ebf8fa742b7ae41dd767d7728e04572f7eb6",
    "f37e5146a2c68a8dd44525d844bcf21839c0b7f5":
        "2480c00a539ad636e3b5f34dfb75ec9339ce43319d3c6ac2d7979a1223166b52",
    "91f36c616788debf08b4de3eb8c5925729c11cfe":
        "da0aafcd7cac5fffdd9126554ab0a45d7f776ab2ccd8a0e882e9eb2f20d1105b",
    "d1d8ceab765763acd1811b15ac7ab27baa98c522":
        "3038c89532d2ed1bb5d045fa9e6c7d0339073a1f13126c3ad4abedc88e63704d",
    "77c9258afb4ea8c9d823e6878037dc61dfaf7947":
        "3038c89532d2ed1bb5d045fa9e6c7d0339073a1f13126c3ad4abedc88e63704d",
    "072e8b3d462b1c5bcd713a2b8801b5218d685714":
        "396a88ad9f70d8f5bcc8a53234b1a182acda32e22e64590d31dce8451da37a3e",
    "32a10fb90f7f79e411da2591a4cfa477e6a92e1e":
        "396a88ad9f70d8f5bcc8a53234b1a182acda32e22e64590d31dce8451da37a3e",
    "c17aa679a0434a17a1308321fdc90dfac41465fc":
        "396a88ad9f70d8f5bcc8a53234b1a182acda32e22e64590d31dce8451da37a3e",
    "1bff7670762e7074bcfb5ca61ada0dfa82692a5d":
        "396a88ad9f70d8f5bcc8a53234b1a182acda32e22e64590d31dce8451da37a3e",
    "f4dac08fa54f25d497fc66e5c9a465a644ce4219":
        "396a88ad9f70d8f5bcc8a53234b1a182acda32e22e64590d31dce8451da37a3e",
    "54250fce54a7535fb904008d314857ec03422f54":
        "0d1fa3c0dc33391cbe11d953da3173fc4df79d9fab1ed86ba2b11076993eff21",
    "1e0f31c63aa8c7549eb3570a3b55f9b509443464":
        "36849695648b7fe0fb1eec3e75c1dc2ffefcb7d2f83ce67dffa50047a6a650bc",
}


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def select(bundle, sdk):
    bundle = bundle.resolve(strict=True)
    for name, expected in ASSETS.items():
        path = bundle / name
        if not path.is_file() or digest(path) != expected:
            raise ValueError(f"Practice effect asset missing or changed: {name}")
    sh4der = (sdk / "addons/lib/dreamcast/libsh4der.a").resolve(strict=True)
    revision = subprocess.check_output(["git", "-C", sdk, "rev-parse", "HEAD"], text=True).strip()
    expected = SH4DER_BY_SDK.get(revision)
    if not expected or digest(sh4der) != expected:
        raise ValueError("Practice effects need the checked SH4DER archive")
    return sh4der, expected


def hud_inputs(dest, disc):
    for name, expected in HUD_TEXTURES.items():
        if digest(dest / name) != expected or disc.get(name, expected) != expected:
            raise ValueError(f"unexpected Practice HUD texture: {name}")
    disc.update(HUD_TEXTURES)
    return [dest / name for name in HUD_TEXTURES]


def lesson_header(root, dest, source, *, iso=False):
    cooker = Path("dreamcast/graphics/tools/cook_practice_entry_messages.py")
    header = dest / "practice_lesson_pages.inc"
    options = ["--iso"] if iso else []
    subprocess.run([sys.executable, "-B", cooker, *options, source.resolve(strict=True), header],
                   cwd=root, check=True)
    if digest(header) != LESSON_PAGES_SHA256:
        raise ValueError("Practice effect lesson pages differ from the reviewed catalogue")
    return cooker, header


def member_flags(member):
    if member in B_CONTROLLERS:
        return ["-DDOTR_BATTLE_NATIVE_SCENE", "-Os"]
    if member in B_MESH:
        return ["-DDOTR_BATTLE_NATIVE_MESH", "-Os"]
    if member in ARC:
        return ["-DDOTR_BATTLE_NATIVE_ARC", "-Os"]
    if member in FOUNTAINS + DRIFTS + BEAMS + SHOWERS:
        return ["-DDOTR_BATTLE_NATIVE_FOUNTAIN", "-Os"]
    if member in ORBITS:
        return ["-DDOTR_BATTLE_NATIVE_ORBIT", "-Os"]
    if member in BURSTS:
        return ["-DDOTR_BATTLE_NATIVE_BURST", "-Os"]
    if member in EMITTERS:
        return ["-DDOTR_BATTLE_NATIVE_EMITTER", "-Os"]
    if member in RIPPLES:
        return ["-DDOTR_BATTLE_NATIVE_RIPPLE", "-Os"]
    if member in NO_DRAW:
        return ["-Os"]
    if member in JITTER:
        return ["-DDOTR_BATTLE_NATIVE_JITTER", "-Os"]
    if member == "b096":
        return ["-DDOTR_BATTLE_NATIVE_POOL", "-Os"]
    if member == "b272":
        return ["-DDOTR_B272_NATIVE_SPRITE", "-Os"]
    prefix = f"-DDOTR_{member.upper()}_NATIVE"
    flags = [prefix + (f"_{variant}" if variant else "") for variant in MEMBER_FLAGS[member]]
    # C controllers and the M marker share the same size-constrained window.
    flags.append("-Os")
    return flags


def validate_projection_workspace(member, source):
    # Projectors own their output and may not use a global scratch buffer.
    source = re.sub(r"/\*.*?\*/|//[^\n]*", "", source, flags=re.S)
    if re.search(r"\bSCRATCHPAD_ADDR\b", source):
        raise ValueError(f"unclassified overlay scratch use: {member}")


def validate_no_draw(selected):
    # No default handlers. Both finish-only entries must exist and be leaves.
    for member in NO_DRAW:
        if member not in selected:
            raise ValueError(f"missing no-draw member: {member}")
        names = selected[member]
        if member == "c572":
            required = {
                "_SzEffect_GetTarget", "_SzEffect_SetBusyFlag2", "_SzDuel_CalcUnitPos",
                "_SzEffect_IsCardStandby2", "_SzEffect_GetCardPos2", "_SzEffect_SetCardPos2",
                "_SzEffect_IsModelStandby2", "_SzEffect_GetModelPos2", "_SzEffect_SetModelPos2",
                "_LkOBJ_TransitVector",
            }
            # The compiler can inline the Vec4f copy.
            if names - {"_memcpy"} != required:
                raise ValueError("unexpected C572 gravity bindings")
        elif names:
            raise ValueError(f"finish-only member has imports: {member}")


MAP_EFFECTS = {"c402": "mote", "c403": "wake", "c404": "glow"}


def validate_map_imports(rows):
    selected = {r["member"]: {i["name"] for i in r["imports"]} for r in rows}
    for member in selected.keys() | MAP_EFFECTS.keys():
        names = selected.get(member, set())
        expected = {"_dotr_map_" + member + "_" + MAP_EFFECTS[member]} if member in MAP_EFFECTS else set()
        actual = {name for name in names if name.startswith("_dotr_map_c")}
        if actual != expected or (expected and names & (LEGACY | {
                "_dotr_overlay_projection_work", "_Ex3d_RotTransPersAuto",
                "_GRotTransPers_4", "_ExGetAlphaVal"})):
            raise ValueError(f"incorrect map effects selection: {member}")


def validate_imports(rows):
    selected = {row["member"]: {item["name"] for item in row["imports"]} for row in rows}
    # A fused call provides both capabilities, but never across scene owners.
    b_draw_owners = B_MESH | B_CONTROLLERS
    for member, names in selected.items():
        if names & {"_dotr_b_mesh_emit", "_dotr_c_scene_emit"}:
            raise ValueError(f"retired packed-coordinate draw: {member}")
        # Screen-only effects author their own corners. Only the corresponding
        # scene owner may submit; world-space members still require their
        # exact projection bindings below.
        if "_dotr_effect_project_xy" in names:
            if member not in {"c500", "c513", "c557", "c601", "c603", "c604", "c605", "c612", "c613"}:
                raise ValueError(f"unexpected effect projection: {member}")
            names.remove("_dotr_effect_project_xy")
        if "_dotr_mesh_span_project" in names:
            if not names & {"_dotr_b_mesh_submit", "_dotr_c_scene_submit"}:
                raise ValueError(f"span projection without submission: {member}")
            names.remove("_dotr_mesh_span_project")
            if member in b_draw_owners:
                names.add("_dotr_b_mesh_samples")
        for prefix, owners in (("_dotr_b_mesh_", b_draw_owners), ("_dotr_c_scene_", C_SCENES)):
            if prefix+"submit" in names and member not in owners:
                raise ValueError(f"incorrect screen span owner: {member}")
            batches = {prefix+"spot", prefix+"annulus", prefix+"outline"}
            if prefix == "_dotr_b_mesh_":
                if ("_dotr_b_mesh_endpoint" in names) != ("_dotr_b_mesh_laser" in names):
                    raise ValueError(f"incomplete laser binding: {member}")
                names.discard("_dotr_b_mesh_endpoint")
                batches.update((prefix+"sword", prefix+"laser"))
            if names & batches:
                if member not in owners:
                    raise ValueError(f"incorrect effect batch owner: {member}")
                names.difference_update(batches)
                names.add(prefix+"submit")
                if prefix == "_dotr_b_mesh_":
                    names.add(prefix+"samples")
        screen = {"_dotr_b_mesh_cover", "_dotr_b_mesh_fade", "_dotr_b_mesh_gradient",
                  "_dotr_b_mesh_feedback", "_dotr_b_previous_frame"}
        for direct in (*screen, "_dotr_b_mesh_halo",
                       "_dotr_b_mesh_ray", "_dotr_b_mesh_billboard", "_dotr_b_mesh_square",
                       "_dotr_b_mesh_trail", "_dotr_b_mesh_beam", "_dotr_b_mesh_ribbon",
                       "_dotr_b_mesh_cross", "_dotr_b_mesh_bolt", "_dotr_b_mesh_star"):
            if direct in names:
                if direct not in screen and "_dotr_b_mesh_center" not in names:
                    raise ValueError(f"missing projected center: {member}")
                if member not in b_draw_owners:
                    raise ValueError(f"incorrect screen draw owner: {member}")
                names.remove(direct)
                names.add("_dotr_b_mesh_submit")
        if names & {"_dotr_mesh_project", "_dotr_b_mesh_corners", "_dotr_b_mesh_point",
                    "_dotr_b_mesh_points"}:
            raise ValueError(f"obsolete projection binding: {member}")
        if names & {"_dotr_b_mesh_window", "_dotr_b_mesh_facing"}:
            if "_dotr_b_mesh_prepare_corners" not in names:
                raise ValueError(f"screen edit without corners: {member}")
            names.difference_update(("_dotr_b_mesh_window", "_dotr_b_mesh_facing"))
        if "_dotr_b_mesh_draw_corners" in names:
            names.remove("_dotr_b_mesh_draw_corners")
            names.update(("_dotr_b_mesh_prepare_corners", "_dotr_b_mesh_submit"))
        samples = {"_dotr_b_mesh_visible", "_dotr_b_mesh_strip", "_dotr_b_mesh_anchor", "_dotr_b_mesh_center"}
        if names & samples:
            names.difference_update(samples)
            names.add("_dotr_b_mesh_samples")
        for call, emit, owners in (
            ("_dotr_b_mesh_draw", "_dotr_b_mesh_submit", b_draw_owners),
            ("_dotr_c_scene_draw", "_dotr_c_scene_submit", C_SCENES),
        ):
            if call in names:
                if member not in owners:
                    raise ValueError(f"incorrect fused draw owner: {member}")
                names.remove(call)
                names.update(("_dotr_mesh_prepare", emit))
    validate_no_draw(selected)
    for m in selected.keys() | ARC.keys():
        expected = {"_dotr_arc_" + name for name in ARC.get(m, ())}
        actual = {name for name in selected.get(m, ()) if name.startswith("_dotr_arc_")}
        if actual != expected:
            raise ValueError(f"incorrect arc selection: {m} {actual ^ expected}")
        if (m in ARC or m in B_FLARES) and ("_dotr_battle_flare_draw" in selected[m]) != (m in ARC_SHOTS | B_FLARES):
            raise ValueError(f"incorrect arc model shot: {m}")
    # Scene selection removes legacy texture registries for the entire
    # selected set, including B-family bodies outside DRAW_IMPORTS.
    for member in MEMBER_FLAGS.keys() & selected.keys():
        if selected[member] & {
            "_LkInitTex2", "_SzText_LoadRequest", "_SzText_GetItem", "_SzText_GetReadyItem",
            "_SzText_LoadMerge", "_SzText_LoadFileEx",
        }:
            raise ValueError(f"Practice effect still requests legacy textures: {member}")
    for leaf, expected in (
        ("lines", set(FOUNTAINS + BEAMS + SHOWERS) | {"b057"}),
        ("beam", set(BEAMS)),
        ("sparks", set(FOUNTAINS) - {"b489", "b545"}),
        ("history", set(BEAMS + SHOWERS) | {"b545"}),
        ("spot", (set(FOUNTAINS) - {"b489"}) | set(SHOWERS)),
        ("band", set(SHOWERS)),
        ("flash", set(SHOWERS)),
        ("trail", set(SHOWERS)),
        ("drift", set(DRIFTS)),
    ):
        if {m for m, names in selected.items() if "_dotr_fountain_" + leaf in names} != expected:
            raise ValueError(f"incorrect fountain selection: {leaf}")
    for m in FOUNTAINS + DRIFTS + BEAMS + SHOWERS + tuple(ARC):
        if selected[m] & (LEGACY | {"_dotr_overlay_projection_work", "_Ex3d_RotTransPers",
                                   "_LkAssignUVST3", "_ShFx_isClip", "_ShFx_GetDrawSize"}):
            raise ValueError(f"{m} still uses packet rendering")
    for writer in ("_dotr_battle_orbit_quad", "_dotr_battle_orbit_cloud"):
        if {m for m, names in selected.items() if writer in names} != set(ORBITS):
            raise ValueError(f"incorrect orbit selection: {writer}")
    for m in ORBITS:
        if selected[m] & (LEGACY | {"_RH2_DATA_IN2", "_dotr_overlay_projection_work",
                                    "_Ex3d_RotTransPersAuto", "_PAINT_VECTOR_4TG_SET_IN",
                                    "_GT4_Xyz_ZIN", "_OBJ_GsRGB_RGB_IN2", "_G4_IN_RGBA",
                                    "_G4_BOX_IN__", "_GT4_IN_RGBA", "_POLPAN_UVIN_",
                                    "_PAINT__G4_SET_IN", "_PAINT__GT4_SET_IN"}):
            raise ValueError(f"{m} has legacy orbit bindings")
    burst = "_dotr_battle_burst"
    if {m for m, names in selected.items() if burst in names} != set(BURSTS):
        raise ValueError("incorrect two-corner burst selection")
    for m in BURSTS:
        if selected[m] & (LEGACY | {"_dotr_overlay_projection_work", "_Ex3d_RotTransPersAuto"}):
            raise ValueError(f"{m} has legacy burst bindings")
    sprite = "_dotr_battle_sprite_record"
    if ({m for m, names in selected.items() if sprite in names} != {"b272"} or
            selected["b272"] & (LEGACY | {"_RH2_DATA_IN2", "_dotr_overlay_projection_work"})):
        raise ValueError("B272 requires the native billboard renderer")
    for member in EMITTERS:
        names = selected.get(member, set())
        if ("_dotr_battle_emitter" not in names or names & LEGACY or
                names & {"_dotr_overlay_projection_work", "_Ex3d_RotTransPers",
                         "_ShFx_isClip", "_ShFx_GetDrawSize", "_dotr_battle_particle_record"}):
            raise ValueError(f"{member} requires the native population renderer")
    for member in RIPPLES:
        names = selected.get(member, set())
        if (not RIPPLE_IMPORTS <= names or names & LEGACY or
                names & {"_GRotTransPers_4", "_dotr_overlay_projection_work",
                         "_dotr_battle_particle_record", "_dotr_battle_jitter_emit"}):
            raise ValueError(f"{member} requires both native ripple writers and no legacy renderer")
    for member in JITTER:
        names = selected.get(member, set())
        if ("_dotr_battle_jitter_emit" not in names or names & LEGACY or
                names & {"_dotr_overlay_projection_work", "_RH2_DATA_IN2", "_dotr_battle_particle_record"} or
                # Rows use the native float-to-short provider for simulation coordinates.
                ("_PV_IN_" in names and member not in ROWS)):
            raise ValueError(f"{member} requires the native jitter renderer")
    pool = selected.get("b096", set())
    if "_dotr_battle_particle_record" not in pool or pool & {
        "_ExGetMyOT", "_ExSortPrim", "_ExSortPrim_Pipe", "_SzText_LoadRequest",
        "_ShFx_SetTexFT4", "_ExAssignTexture", "_ExAssignClamp", "_ExAssignAlpha",
    }:
        raise ValueError("B096 requires the retained battle pool")
    for member, names in selected.items():
        if "_dotr_battle_emitter" in names and member not in EMITTERS:
            raise ValueError(f"unreviewed emitter binding: {member}")
        if names & RIPPLE_IMPORTS and member not in RIPPLES:
            raise ValueError(f"unreviewed ripple binding: {member}")
        if "_dotr_battle_jitter_emit" in names and member not in JITTER:
            raise ValueError(f"unreviewed battle particle binding: {member}")
        if "_dotr_effect_scratchpad" in names:
            raise ValueError(f"rebuild overlay against its bounded projection workspace: {member}")
    meshes = B_MESH | B_CONTROLLERS
    for member in meshes | selected.keys():
        names = selected.get(member, set())
        bindings = {n for n in names if n.startswith("_dotr_b_mesh_")}
        expected = {"_dotr_b_mesh_submit"} if member in meshes else set()
        if member in B_SPRITES:
            expected.update(("_dotr_b_mesh_samples", "_dotr_b_mesh_frame", "_dotr_b_mesh_tile"))
        if member in B_MODEL_SHOTS:
            expected.add("_dotr_b_mesh_shot")
        if member in B_SHOT_POST:
            expected.add("_dotr_b_mesh_post")
        if member in B_SHOT_FRAMES:
            expected.add("_dotr_b_mesh_frame")
        if member in B_SHOT_TILES:
            expected.add("_dotr_b_mesh_tile")
        if member in B_SCREEN_POINT:
            expected.add("_dotr_b_mesh_samples")
        if member in B_SCREEN_CORNERS:
            expected.add("_dotr_b_mesh_prepare_corners")
        if member in B_SCREEN_BACK:
            expected.update(("_dotr_b_mesh_group_begin", "_dotr_b_mesh_group_back"))
        if member in B_SCREEN_AT:
            expected.update(("_dotr_b_mesh_group_begin", "_dotr_b_mesh_group_at"))
        if member in B_SCREEN_BOTH or (member not in B_SCREEN_AT and member in B_ORDERED_TRAILS | B_SCREEN_ORDERED):
            expected.update(("_dotr_b_mesh_group_begin", "_dotr_b_mesh_group_end"))
        if member in B_TRACKS:
            expected.add("_dotr_b_mesh_samples")
            required = {n for n, group in B_TRACK_WRITERS.items() if member in group}
            if {n for n in names if n.startswith("_dotr_mesh_")} != required:
                raise ValueError(f"incorrect track projection/animation: {member}")
        if member=="b630":
            expected.update(("_dotr_b_mesh_samples","_dotr_b_mesh_prepare_corners"))
        if member in B_WAVES:
            expected.add("_dotr_b_mesh_wave")
        if member in B_DEPTH:
            expected.add("_dotr_b_mesh_depth")
        if member in B_CORNERS:
            expected.add("_dotr_b_mesh_prepare_corners")
        if bindings != expected:
            raise ValueError(f"incorrect B mesh binding: {member}")
        if member in meshes and ((member not in B_SPRITES | B_TRACKS and "_dotr_mesh_prepare" not in names) or names & (LEGACY | {
                "_GRotTransPers_3", "_GRotTransPers_4", "_dotr_overlay_projection_work",
                "_Ex3d_RotTransPersAuto", "_Ex3d_RotTransPers"})):
            raise ValueError(f"B mesh needs native projection and draw: {member}")
    for member in C_SCENES:
        names = selected.get(member, set())
        required = {name for name, group in C_SCENE_WRITERS.items() if member in group}
        actual = {name for name in names if name.startswith(("_dotr_c_scene_", "_dotr_mesh_"))}
        if actual != required:
            raise ValueError(f"C scene needs native draw bindings: {member}")
        if member in C_TRAILS | {"c602", "c610"} and "_dotr_duel_effect_card_session" not in names:
            raise ValueError(f"C scene lacks card session: {member}")
        if selected.get(member, set()) & (LEGACY | {"_SzDuel_DrawCard", "_SzDuel_SetupCard",
                "_SzDuel_StartCardSession", "_SzDuel_FinishCardSession"}):
            raise ValueError(f"C scene retains a legacy draw service: {member}")
    for member, leaves in DRAW_IMPORTS.items():
        writer = draw_writer(member)
        required = {f"_dotr_practice_{writer}_{leaf}" for leaf in leaves}
        if member in CELL_CLOCKS:
            required.add(CELL_CLOCKS[member])
        if member == "c540":
            required.add("_dotr_practice_flame_emit")
        if member in {"c538", "c540", "c601", "c603", "c604", "c605", "c615"}:
            required.add("_dotr_duel_effect_card_session")
        if not required <= selected.get(member, set()):
            raise ValueError(f"Practice effect needs the typed fixed member: {member}")
        if member in {"c006", "c015", "c020", "c022", "c026", "c027", "c030", "c031", "c034", "c051"} and selected[member] & (
                LEGACY | {"_dotr_overlay_projection_work", "_Ex3d_RotTransPersAuto"}):
            raise ValueError(f"Weather effect retains a legacy renderer: {member}")
        if (writer == "flame" or member == "c540") and selected[member] & {
            "_LkAssignUVST3", "_ExGetMyOT", "_ExSortPrim", "_ExSortPrim_Pipe",
            "_ExAssignAlpha", "_ExAssignClamp", "_ExAssignTexture",
        }:
            raise ValueError(f"Flame emitter retains a legacy renderer: {member}")
        if writer in {"homing","seal"} and selected[member] & {
            "_ExGetMyOT","_ExSortAnchor","_ExSetAnchor","_ExSortPrim","_ExSortPrim_Pipe",
            "_ExAssignAlpha","_ExAssignTexture","_ExAssignClamp","_LkAssignUV","_LkAssignUVST","_LkAssignUVST3",
        }:
            raise ValueError(f"{member} retains a legacy draw service")
        if writer == "field_glow" and selected[member] & {
            "_ExSortPrim", "_ExSortPrim_Pipe", "_ExGetMyOT", "_ExAssignAlpha", "_Ex3d_RotTransPers",
        }:
            raise ValueError(f"Field glow retains legacy drawing: {member}")
        if writer == "afterimage" and selected[member] & {
            "_SzDuel_DrawCard", "_SzDuel_SetupCard", "_SzDuel_StartCardSession",
            "_SzDuel_FinishCardSession", "_ExGetMyOT", "_ExSortAnchor", "_ExSetAnchor",
            "_ExSortPrim", "_ExSortPrim_Pipe",
        }:
            raise ValueError(f"Afterimage retains a legacy card or order-table service: {member}")
        if writer == "marker" and selected[member] & {
            "_Ex3d_RotTransPersAuto", "_dotr_overlay_projection_work",
            "_ExGetMyOT", "_ExSortPrim", "_ExSortPrim_Pipe", "_ExAssignAlpha", "_Ex3d_RotTransPers",
        }:
            raise ValueError(f"Marker retains a legacy renderer: {member}")
        if member == "c603" and selected[member] & {
            "_ExSortPrim", "_ExSortPrim_Pipe", "_ExAssignAlpha", "_Ex3d_RotTransPersAuto",
            "_dotr_effect_scratchpad", "_ExGetMyOT", "_SzDuel_SetupCard",
        }:
            raise ValueError("Divided card still carries a legacy packet or scratch dependency")
        if member == "c523" and "_LkAssignFrameST" in selected[member]:
            raise ValueError("C523 needs the held mote, trail and hit textures")
        if member in {"c514", "c531", "c532", "c611"} and selected[member] & {
            "_LkAssignUVST", "_ExGetMyOT", "_ExSortPrim", "_ExSortPrim_Pipe",
            "_ExAssignTexture", "_ExAssignAlpha", "_ExAssignClamp", "_Ex3d_RotTransPers",
        }:
            raise ValueError(f"Field effect retains a legacy renderer: {member}")
        if member in {"c513", "c613"} and selected[member] & {
            "_LkAssignUVST", "_ExGetMyOT", "_ExSortPrim", "_ExSortPrim_Pipe"
        }:
            raise ValueError(f"Terrain effect still imports a legacy quad or order-table service: {member}")
    for member, names in selected.items():
        if member in MEMBER_FLAGS and names & LEGACY:
            raise ValueError(f"{member} retains legacy rendering: {sorted(names & LEGACY)}")


def draw_writer(member):
    if member in {"c518","c533"}:
        return "seal"
    if member in {"c531", "c532"}:
        return "board"
    if member in {"c509", "c547"}:
        return "homing"
    if member in {"c501", "c502"}:
        return "field_glow"
    if member in {"c503", "c523", "c545"}:
        return "flame"
    if member in {"c538", "c540", "c615"}:
        return "afterimage"
    if member in {"c606", "c607", "c608", "m000"}:
        return "marker"
    return {"c601": "c604", "c613": "c513"}.get(member, member)
