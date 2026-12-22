"""Source sign-off for overlay drawing, independent of builds or test runs."""
import argparse
from collections import Counter
from pathlib import Path
import re


ROOT = Path(__file__).resolve().parents[2]
# This is a reviewed list, not "found a native flag/import". Add a member
# only after checking alternate draws, indirect draws and source selection.
COMPLETE = frozenset("""
b015 b066 b152 b151 b182 b217 b216 b222 b361 b296 b373 b376
b389 b424 b440 b466 b453 b457 b483 b490 b504 b511 b543 b583
b598 b612 b711 b717 b713 b705 b704 b739 b738 b723 b726 b725
b765 b766 b768 b848
b106 b123 b198 b268 b458 b617 b626 b700 b767 b101 b169 b186
b435 b542 b557 b591 b736 b752 b025 b067 b187 b298 b391 b719
b001 b000 b087 b471 b215
b098 b180 b282 b465 b482 b585 b750 b006 b012 b088 b093 b359
b456 b528 b560 b554 b592
b003 b016 b017 b092 b116 b124 b183 b202 b206 b225 b232 b252
b256 b259 b264 b287 b362 b432 b485 b491 b492 b529 b546 b550
b555 b564 b593 b611 b632 b734 b746 b747 b770 b771 b847
b009 b030 b022 b031 b167 b374 b382 b441 b488 b472 b518 b744
b754 b755 b769
b083 b398
b026 b033 b036 b037 b074 b080 b135 b165 b205 b360 b379 b388
b397 b413 b464 b467 b540 b567 b635 b648 b706 b850
b014 b054 b156 b212 b209 b153 b242 b248 b237 b291 b271 b358
b250 b352 b372 b420 b392 b442 b429 b451 b450 b502 b614 b624
b616 b625 b623 b730 b724 b846 b722 b729 b727
b249 b371 b541 b575 b630
b011 b040 b125 b132 b265 b508 b712 b758 b853
b059 b199
b010 b029 b044 b051 b070 b078 b099 b137 b172 b173 b179 b224
b229 b367 b369 b370 b381 b408 b439 b444 b449 b455 b526 b532
b553 b601 b629 b715 b716 b748
b289 b364 b385 b556 b581 b644 b742
b164 b210 b609
b127 b129 b138 b143 b146 b157 b168 b184 b185 b211 b223 b231
b234 b263 b273 b275 b378 b423 b427 b436 b438 b452 b486 b576
b607 b610 b621 b628 b634 b638 b753 b023 b126 b181 b407 b463
b761 b136 b128 b158
b062 b535 b049 b140 b147 b154 b637
b058 b060 b089 b159 b487
b007 b013 b021 b028 b039 b043 b055 b079 b105 b107 b113 b117
b118 b142 b145 b166 b174 b220 b221 b262 b277 b366 b395 b401
b409 b421 b523 b551 b613 b642 b728 b740 b741 b773 b851
b032 b097 b131 b176 b177 b196 b201 b285 b375 b649
b002 b005 b061 b063 b085 b091 b104 b114 b122 b133 b162 b200
b238 b241 b255 b299 b351 b380 b387 b404 b405 b437 b461 b462
b468 b510 b558 b561 b568 b579 b596 b603 b605 b608 b645 b710
b762 b844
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
b072 b150 b175 b188 b214 b246 b290 b295 b399
b412 b431 b446 b454 b470 b475 b507 b512 b519
b562 b563 b565 b571 b584 b602 b620 b633 b647
b008 b038 b086 b096 b276 b278 b350 b356 b515 b517 b538 b548 b595 b618 m000
b048 b204 b226 b243 b253 b474 b578 b604 b619 b622 b639
b100 b141 b197 b227 b261 b272 b514 b587 b599 b636 b643
b425 b428 b520 b547 b615 b760
b236 b396 b549 b606 b631
b269 b447 b489 b496
b057 b416 b545
b047 b102 b600
b103 b244 b274 b419
b035 b077 b090 b208 b230 b245 b254 b288 b478 b525 b772 b843
b075 b076 b171 b042 b155 b160 b473 b024 b050
b239 b251 b368 b480 b109 b240 b095 b213 b534
b110 b459 b460 b469 b586 b536 b559 b410 b497 b190
c006 c015 c017 c020 c021 c022 c024 c026 c027 c030 c031 c034 c035 c051 c056 c059 c061 c062 c063
c400 c401 c402 c403 c404 c500 c501 c502 c503 c505 c507 c508 c509 c512 c513 c514 c516 c518
c523 c525 c529 c531 c532 c533 c534 c536 c537 c538 c540 c541 c542 c543 c544 c545 c546 c547
c548 c555 c557 c560 c600 c601 c602 c603 c604 c605 c606 c607 c608 c610 c611 c612 c613 c615
c620 c621 c625
""".split())
NO_DRAW = {"b737": "immediate finish", "c000": "immediate finish", "c572": "gravity movement"}
INDIRECT = set()


def inventory():
    members = sorted(p.stem for p in (ROOT/"src/mod").glob("*.c")
                     if re.fullmatch(r"[bcm][0-9]{3}", p.stem))
    if Counter(k[0] for k in members) != {"b":683, "c":78, "m":1}:
        raise ValueError("overlay catalog changed; review denominator")
    if ((COMPLETE & NO_DRAW.keys()) or (INDIRECT & (COMPLETE | NO_DRAW.keys())) or
            (COMPLETE | NO_DRAW.keys() | INDIRECT) - set(members)):
        raise ValueError("invalid renderer source disposition")
    return {m: ("complete" if m in COMPLETE else "no-draw" if m in NO_DRAW
                else "open-indirect" if m in INDIRECT else "open") for m in members}


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--members", action="store_true", help="list every member, including partial ports")
    args = p.parse_args()
    rows = inventory()
    if args.members:
        for member, state in rows.items():
            print(member, state)
    for group in ("b","c","m",""):
        counts = Counter(state for m,state in rows.items() if m.startswith(group))
        total = sum(counts.values())
        done = counts["complete"] + counts["no-draw"]
        print(f"{group.upper() or 'ALL'}: {done}/{total} complete "
              f"({100*done/total:.2f}%); {total-done} open")
