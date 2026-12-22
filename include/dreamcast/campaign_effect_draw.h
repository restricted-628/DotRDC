#ifndef DOTR_CAMPAIGN_EFFECT_DRAW_H
#define DOTR_CAMPAIGN_EFFECT_DRAW_H

/* Callbacks use the archive selector. C cards retain their numeric IDs;
 * M000 must not alias C000 (or the frame's zero/no-owner sentinel). */
enum { DOTR_EFFECT_GRAVITY = 572, DOTR_EFFECT_B096 = (1u << 16) | 96u, DOTR_EFFECT_M000 = 2u << 16 };

static inline int dotr_battle_jitter_selector(unsigned selector) {
    if ((selector >> 16) != 1u) return 0;
    switch (selector & 0xffffu) {
        case 8: case 38: case 86: case 276: case 278: case 356: case 515: case 517:
        case 350: case 538: case 548: case 595: case 618: return 1;
        default: return 0;
    }
}

#ifdef DOTR_DREAMCAST_BATTLE_POOL
/* Query only. The draw pass still authenticates every occupied slot. */
enum { DOTR_POOL_CELLS = 1, DOTR_POOL_SMOKE = 2, DOTR_POOL_RIPPLE = 4, DOTR_POOL_DARK = 8,
       DOTR_POOL_RISE = 16, DOTR_POOL_RING = 32, DOTR_POOL_BILLBOARD = 64,
       DOTR_POOL_SWAY = 128, DOTR_POOL_BURST = 256, DOTR_POOL_BOLT = 512,
       DOTR_POOL_TWIN = 1024, DOTR_POOL_SWIRL = 2048 };

/* Low 12 bits are shared sheet flags. An exclusive B recipe instead
 * carries the card index and its ten-bit complement. OR-ing two different
 * recipes, or adding a sheet flag, can never select another valid recipe.
 * The scheduler still admits just one authenticated group-1 owner. */
#define DOTR_POOL_RECIPE(id) (((id) << 12u) | (((id) ^ 1023u) << 22u))
static inline unsigned dotr_b_mesh_mask(unsigned selector) {
    if((selector>>16)!=1) return 0;
    unsigned id=selector&65535u;
    switch(id) {
        case 2: case 5: case 61: case 63: case 85: case 91:
        case 104: case 114: case 122: case 133: case 162: case 200:
        case 238: case 241: case 255: case 299: case 351: case 380:
        case 387: case 404: case 405: case 437: case 461: case 462:
        case 468: case 510: case 558: case 561: case 568: case 579:
        case 596: case 603: case 605: case 608: case 645: case 710:
        case 762: case 844:
        case 32: case 97: case 131: case 176: case 177: case 196:
        case 201: case 285: case 375: case 649:
        case 7: case 13: case 21: case 28: case 39: case 43:
        case 55: case 79: case 105: case 107: case 113: case 117:
        case 118: case 142: case 145: case 166: case 174: case 220:
        case 221: case 262: case 277: case 366: case 395: case 401:
        case 409: case 421: case 523: case 551: case 613: case 642:
        case 728: case 740: case 741: case 773: case 851:
        case 58: case 60: case 89: case 159:
        case 487:
        case 62: case 535:
        case 49: case 140: case 147: case 154: case 637:
        case 127: case 129: case 138: case 143: case 146: case 157:
        case 168: case 184: case 185: case 211: case 223: case 231:
        case 234: case 263: case 273: case 275: case 378: case 423:
        case 427: case 436: case 438: case 452: case 486: case 576:
        case 607: case 610: case 621: case 628: case 634: case 638:
        case 753:
        case 23: case 126: case 181: case 407: case 463: case 761:
        case 136:
        case 128: case 158:
        case 289: case 364: case 385: case 556: case 581: case 644:
        case 742:
        case 10: case 29: case 44: case 51: case 70: case 78:
        case 99: case 137: case 172: case 173: case 179: case 224:
        case 229: case 367: case 369: case 370: case 381: case 408:
        case 439: case 444: case 449: case 455: case 526: case 532:
        case 553: case 601: case 629: case 715: case 716: case 748:
        case 59: case 199:
        case 11: case 40: case 125: case 132: case 265: case 508:
        case 712: case 758: case 853:
        case 249: case 371: case 541: case 575: case 630:
        case 14: case 54: case 153: case 156: case 209: case 212:
        case 237: case 242: case 248: case 250: case 271: case 291:
        case 352: case 358: case 372: case 392: case 420: case 429:
        case 442: case 450: case 451: case 502: case 614: case 616:
        case 623: case 624: case 625: case 722: case 724: case 727:
        case 729: case 730: case 846:
        case 26: case 33: case 36: case 37: case 74: case 80:
        case 135: case 165: case 205: case 360: case 379: case 388:
        case 397: case 413: case 464: case 467: case 540: case 567:
        case 635: case 648: case 706: case 850:
        case 83: case 398:
        case 9: case 22: case 30: case 31: case 167: case 374:
        case 382: case 441: case 472: case 488: case 518: case 744:
        case 754: case 755: case 769:
        case 3: case 16: case 17: case 92: case 116: case 124:
        case 183: case 202: case 206: case 225: case 232: case 252:
        case 256: case 259: case 264: case 287: case 362: case 432:
        case 485: case 491: case 492: case 529: case 546: case 550:
        case 555: case 564: case 593: case 611: case 632: case 734:
        case 746: case 747: case 770: case 771: case 847:
        case 6: case 12: case 88: case 93: case 98: case 180:
        case 282: case 359: case 456: case 465: case 482: case 528:
        case 554: case 560: case 585: case 592: case 750:
        case 0: case 1: case 25: case 67: case 87: case 101:
        case 106: case 123: case 169: case 186: case 187: case 198:
        case 215: case 268: case 298: case 391: case 435: case 458:
        case 471: case 542: case 557: case 591: case 617: case 626:
        case 700: case 719: case 736: case 752: case 767:
        case 15: case 66: case 152: case 151: case 182: case 217:
        case 216: case 222: case 361: case 296: case 373: case 376:
        case 389: case 424: case 440: case 466: case 453: case 457:
        case 483: case 490: case 504: case 511: case 543: case 583:
        case 598: case 612: case 711: case 717: case 713: case 705:
        case 704: case 739: case 738: case 723: case 726: case 725:
        case 765: case 766: case 768: case 848:
        case 4: case 18: case 19: case 20: case 27: case 34:
        case 41: case 45: case 46: case 52: case 53: case 56:
        case 64: case 65: case 68: case 69: case 72: case 73:
        case 81: case 82: case 84: case 94: case 108: case 111:
        case 112: case 115: case 119: case 120: case 121: case 130:
        case 134: case 139: case 144: case 148: case 149: case 150:
        case 161: case 163: case 170: case 175: case 178: case 188:
        case 189: case 191: case 192: case 193: case 194: case 195:
        case 203: case 207: case 214: case 218: case 219: case 228:
        case 233: case 235: case 246: case 247: case 257: case 258:
        case 260: case 266: case 267: case 270: case 279: case 280:
        case 281: case 283: case 284: case 286: case 290: case 292:
        case 293: case 294: case 295: case 297: case 353: case 354:
        case 355: case 357: case 363: case 377: case 383: case 384:
        case 386: case 390: case 393: case 394: case 399: case 400:
        case 402: case 403: case 406: case 411: case 412: case 414:
        case 415: case 417: case 418: case 422: case 426: case 430:
        case 431: case 433: case 434: case 443: case 445: case 446:
        case 448: case 454: case 470: case 475: case 476: case 477:
        case 479: case 481: case 484: case 493: case 494: case 495:
        case 498: case 499: case 500: case 501: case 503: case 505:
        case 506: case 507: case 509: case 512: case 513: case 516:
        case 519: case 521: case 522: case 524: case 527: case 530:
        case 531: case 533: case 537: case 539: case 544: case 552:
        case 562: case 563: case 565: case 566: case 569: case 570:
        case 571: case 572: case 573: case 574: case 577: case 580:
        case 582: case 584: case 588: case 589: case 590: case 594:
        case 597: case 602: case 620: case 627: case 633: case 640:
        case 641: case 646: case 647: case 701: case 702: case 703:
        case 707: case 708: case 709: case 714: case 718: case 721:
        case 731: case 732: case 733: case 735: case 743: case 745:
        case 749: case 751: case 756: case 757: case 759: case 763:
        case 764: case 774: case 845: case 849: case 852:
            /* 850..899 and 900..951 already encode C scenes and rain. */
            return DOTR_POOL_RECIPE(id<850 ? id : id+110u);
        default: return 0;
    }
}
/* Independent group-zero recipes below the weather IDs. */
static inline unsigned dotr_c_scene_mask(unsigned selector) {
    switch(selector) {
        case 610: return DOTR_POOL_RECIPE(850u);
        case 17: return DOTR_POOL_RECIPE(851u);
        case 21: return DOTR_POOL_RECIPE(852u);
        case 24: return DOTR_POOL_RECIPE(853u);
        case 35: return DOTR_POOL_RECIPE(854u);
        case 56: return DOTR_POOL_RECIPE(855u);
        case 59: return DOTR_POOL_RECIPE(856u);
        case 61: return DOTR_POOL_RECIPE(857u);
        case 62: return DOTR_POOL_RECIPE(858u);
        case 63: return DOTR_POOL_RECIPE(859u);
        case 505: return DOTR_POOL_RECIPE(860u);
        case 507: return DOTR_POOL_RECIPE(861u);
        case 508: return DOTR_POOL_RECIPE(862u);
        case 512: return DOTR_POOL_RECIPE(863u);
        case 516: return DOTR_POOL_RECIPE(864u);
        case 525: return DOTR_POOL_RECIPE(865u);
        case 529: return DOTR_POOL_RECIPE(866u);
        case 534: return DOTR_POOL_RECIPE(867u);
        case 536: return DOTR_POOL_RECIPE(868u);
        case 537: return DOTR_POOL_RECIPE(869u);
        case 541: return DOTR_POOL_RECIPE(870u);
        case 542: return DOTR_POOL_RECIPE(871u);
        case 543: return DOTR_POOL_RECIPE(872u);
        case 544: return DOTR_POOL_RECIPE(873u);
        case 546: return DOTR_POOL_RECIPE(874u);
        case 548: return DOTR_POOL_RECIPE(875u);
        case 555: return DOTR_POOL_RECIPE(876u);
        case 560: return DOTR_POOL_RECIPE(877u);
        case 600: return DOTR_POOL_RECIPE(878u);
        case 602: return DOTR_POOL_RECIPE(879u);
        case 620: return DOTR_POOL_RECIPE(880u);
        case 621: return DOTR_POOL_RECIPE(881u);
        case 625: return DOTR_POOL_RECIPE(882u);
        default: return 0;
    }
}
/* Reserve 900 plus the C member ID for group-zero weather. Never alias B022 etc. */
static inline unsigned dotr_battle_rain_mask(unsigned selector) {
    return (selector == 6 || selector == 15 || selector == 22 || selector == 26 || selector == 27 ||
            selector == 30 || selector == 31 || selector == 51)
        ? DOTR_POOL_RECIPE(900u + selector) : 0;
}
static inline unsigned dotr_battle_arc_mask(unsigned selector) {
    if ((selector >> 16) != 1u) return 0;
    const unsigned id = selector & 0xffffu;
    switch (id) {
        case 75: case 76: case 171: case 42: case 155: case 160:
        case 473: case 24: case 50: case 239: case 251: case 368:
        case 110: case 459: case 460: case 469: case 164: case 586:
        case 609: case 210: case 536: case 559: case 410: case 497:
        case 190:
        case 480: case 109: case 240: case 95: case 213: case 534:
        case 35: case 77: case 90: case 208: case 230: case 245:
        case 254: case 288: case 478: case 525: case 772: case 843: return DOTR_POOL_RECIPE(id);
        default: return 0;
    }
}
static inline unsigned dotr_battle_fountain_mask(unsigned selector) {
    if ((selector >> 16) != 1u) return 0;
    const unsigned id = selector & 0xffffu;
    switch (id) {
        case 57: case 269: case 416: case 447: case 489: case 496: case 545:
        case 47: case 102: case 600:
        case 103: case 244: case 274: case 419: return DOTR_POOL_RECIPE(id);
        default: return 0;
    }
}
static inline unsigned dotr_battle_orbit_mask(unsigned selector) {
    if ((selector >> 16) != 1u) return 0;
    const unsigned id = selector & 0xffffu;
    switch (id) {
        case 236: case 396: case 425: case 428: case 520: case 547:
        case 549: case 606: case 615: case 631: case 760:
            return DOTR_POOL_RECIPE(id);
        default: return 0;
    }
}
static inline unsigned dotr_battle_burst_mask(unsigned selector) {
    if ((selector >> 16) != 1u) return 0;
    switch (selector & 0xffffu) {
        case 261: case 643: return DOTR_POOL_BURST;
        case 587: return DOTR_POOL_BOLT;
        case 100: case 141: return DOTR_POOL_TWIN;
        case 599: return DOTR_POOL_SWIRL;
        default: return 0;
    }
}
static inline unsigned dotr_battle_emitter_mask(unsigned selector) {
    if ((selector >> 16) != 1u) return 0;
    switch (selector & 0xffffu) {
        case 197: return DOTR_POOL_RISE;
        case 227: case 514: return DOTR_POOL_CELLS | DOTR_POOL_RING;
        default: return 0;
    }
}
static inline int dotr_battle_ripple_selector(unsigned selector) {
    if ((selector >> 16) != 1u) return 0;
    switch (selector & 0xffffu) {
        case 48: case 204: case 226: case 243: case 253: case 474:
        case 578: case 604: case 619: case 622: case 639: return 1;
        default: return 0;
    }
}
static inline int dotr_b_model_recipe(unsigned recipe) {
    unsigned id=(recipe>>12)&1023u;
    if(recipe!=DOTR_POOL_RECIPE(id)) return 0;
    switch(id) {
        case 9: case 22: case 30: case 31: case 167: case 374:
        case 382: case 441: case 472: case 488: case 518: case 744:
        case 754: case 755: case 769:
        case 3: case 16: case 17: case 92: case 116: case 124:
        case 183: case 202: case 206: case 225: case 232: case 252:
        case 256: case 259: case 264: case 287: case 362: case 432:
        case 485: case 491: case 492: case 529: case 546: case 550:
        case 555: case 564: case 593: case 611: case 632: case 734:
        case 746: case 747: case 770: case 771: case 847:
        case 6: case 12: case 88: case 93: case 98: case 180:
        case 282: case 359: case 456: case 465: case 482: case 528:
        case 554: case 560: case 585: case 592: case 750:
        case 106: case 123: case 198: case 268: case 458: case 617:
        case 626: case 700: case 767: case 101: case 169: case 186:
        case 435: case 542: case 557: case 591: case 736: case 752:
        case 25: case 67: case 187: case 298: case 391: case 719:
        case 1: case 0: case 87: case 471: case 215:
        case 15: case 66: case 152: case 151: case 182: case 217:
        case 216: case 222: case 361: case 296: case 373: case 376:
        case 389: case 424: case 440: case 466: case 453: case 457:
        case 483: case 490: case 504: case 511: case 543: case 583:
        case 598: case 612: case 711: case 717: case 713: case 705:
        case 704: case 739: case 738: case 723: case 726: case 725:
        case 765: case 766: case 768: case 848:
            return 1;
        default: return 0;
    }
}
static inline int dotr_b_flare_recipe(unsigned recipe) {
    unsigned id=(recipe>>12)&1023u;
    if(recipe!=DOTR_POOL_RECIPE(id)) return 0;
    switch(id) {
        case 10: case 29: case 44: case 51: case 70: case 78:
        case 99: case 137: case 172: case 173: case 179: case 224:
        case 229: case 367: case 369: case 370: case 381: case 408:
        case 439: case 444: case 449: case 455: case 526: case 532:
        case 553: case 601: case 629: case 715: case 716: case 748:
        case 59: case 199: case 164: case 210: case 609: case 398: return 1;
        default: return 0;
    }
}
static inline unsigned dotr_battle_pool_mask(unsigned selector) {
#ifndef DOTR_BATTLE_FLARE_OWNER
    if((selector>>16)==1 && (dotr_b_flare_recipe(DOTR_POOL_RECIPE(selector&65535u)) ||
                            dotr_b_model_recipe(DOTR_POOL_RECIPE(selector&65535u)))) return 0;
#endif
    if(dotr_b_mesh_mask(selector)) return dotr_b_mesh_mask(selector);
    if(dotr_c_scene_mask(selector)) return dotr_c_scene_mask(selector);
    unsigned rain = dotr_battle_rain_mask(selector);
    if (rain) return rain;
    unsigned arc = dotr_battle_arc_mask(selector);
    if(arc) return arc;
    unsigned fountain = dotr_battle_fountain_mask(selector);
    if (fountain) return fountain;
    unsigned orbit = dotr_battle_orbit_mask(selector);
    if (orbit) return orbit;
    unsigned burst = dotr_battle_burst_mask(selector);
    if (burst) return burst;
    if (selector == ((1u << 16) | 272u)) return DOTR_POOL_BILLBOARD;
    if (selector == ((1u << 16) | 636u)) return DOTR_POOL_SWAY;
    unsigned emitter = dotr_battle_emitter_mask(selector);
    if (emitter) return emitter;
    if (dotr_battle_ripple_selector(selector)) return DOTR_POOL_RIPPLE;
    if (selector != DOTR_EFFECT_B096 && !dotr_battle_jitter_selector(selector)) return 0;
    const unsigned id = selector & 0xffffu;
    if (id == 350) return DOTR_POOL_CELLS | DOTR_POOL_DARK;
    return DOTR_POOL_CELLS | ((id == 38 || id == 356) ? DOTR_POOL_SMOKE : 0);
}
unsigned dotr_battle_pool_needed(void);
/* Same recipe, plus whether the active slots need the expanded ordered span. */
unsigned dotr_battle_packet_needs(int *large);
#endif

/* Native renderers must select the matching typed fixed-member packages
 * and hold their sampled assets.
 * Callbacks record packets only; they must not change the effect registry.
 * before failure opens no capture. A successful before is always paired
 * with after, even if the overlay thunk fails. The renderer discards the
 * frame on error and must not tick again to retry presenting it. */
typedef struct {
    int (*before)(void *context, unsigned slot, unsigned card);
    int (*after)(void *context, unsigned slot, unsigned card, int invoke_status);
    void *context;
} dotr_campaign_effect_capture_t;

/* Read-only admission for exactly the C400/C401 mode-11 path. */
int dotr_campaign_effects_check(void);
#ifdef DOTR_DREAMCAST_CAMPAIGN_MAP
/* Map and late-story world only. Never admit these in the opening. */
int dotr_map_effects_draw(const dotr_campaign_effect_capture_t *capture);
#endif
/* Advance the normal group-0 draw once, in the original slot order. */
int dotr_campaign_effects_draw(const dotr_campaign_effect_capture_t *capture);

#ifdef DOTR_DREAMCAST_PRACTICE_CLASH
/* Mode 1 admits one drawable C604/C605 slot, up to two C513 slots
 * with DOTR_DREAMCAST_PRACTICE_C513, up to 22 C572 moves without
 * draw callbacks in the shared window, or one C500 or C557 slot with
 * their respective profile flags. Cohorts never mix. Link and package
 * the selected profile with the matching typed draw gates. */
int dotr_practice_effects_draw(const dotr_campaign_effect_capture_t *capture);
#endif

#endif
