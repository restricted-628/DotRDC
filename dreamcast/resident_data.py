"""Materialize named pointer-free resident tables and shared BSS for native C."""
import re
import sys
from pathlib import Path

from effect_entries import ROOT, image_reader
from resident_graphics_data import TABLES as GRAPHICS_TABLES, emit_pointer_tables
from resident_scratch_data import BSS as LIGHT_FOG_BSS

RESIDENT_SOURCES = ("dreamcast/resident_data.py", "dreamcast/resident_graphics_data.py",
                    "dreamcast/resident_scratch_data.py", "dreamcast/graphics/tools/cook_deck_font.py")


# Window, deck and card drawers refer to particular 10-byte atlas records
# both by index and by address. These labels introduce no separate storage.
ICON_VIEWS = (31, *range(33, 48), 55, 58, 189, *range(193, 198),
              *range(202, 206), 207, 208, 211, 212, 215, 216,
              *range(225, 238), 240, 241, 242, 245, 246, *range(251, 256),
              *range(260, 264), 268, 269)

# Some menu code reaches the next string by addition to an interior label
# (e.g. D_002BEF80+2, D_002BF024+3). Preserve the original contiguous C
# strings, ending at the terminator of EDIT, not at the next aligned object.
MENU_STRING_BASE = 0x2bef79
MENU_STRING_END = 0x2bf079
MENU_STRING_VIEWS = (
    0x2bef80, 0x2bef8d, 0x2bef93, 0x2bef98, 0x2bef9d, 0x2befab, 0x2befb7,
    0x2befc3, 0x2befcb, 0x2befdb, 0x2befe7, 0x2befec, 0x2beff3, 0x2beffb,
    0x2bf000, 0x2bf002, 0x2bf00b, 0x2bf021, 0x2bf024, 0x2bf02d, 0x2bf030,
    0x2bf03a, 0x2bf040, 0x2bf047, 0x2bf04e, 0x2bf051, 0x2bf056, 0x2bf05b,
    0x2bf062, 0x2bf066, 0x2bf06e, 0x2bf074)

# Counts come from the game consumers, not alignment gaps in the ELF.
# Entries in the last column are other names for storage at that offset.
TABLES = (
    (0x28a880, 'gMain_ModelData', 84 * 48, (('D_0028AE20', 30 * 48),)),
    (0x28b840, 'D_0028B840', 4, ()),               # Main_Draw clear colour
    (0x28b850, 'D_28B850', 17 * 16, ()),           # effect profile
    (0x28b960, 'D_28B960', 9 * 16, ()),            # screen outline
    (0x28b9f0, 'D_28B9F0', 4 * 4 * 16, ()),       # unit quads
    (0x28baf0, 'D_28BAF0', 4 * 4 * 16, ()),       # screen quads
    (0x28bbf0, 'D_28BBF0', 4 * 4 * 2, ()),        # atlas rectangles
    (0x28bc10, 'g_rand_f', 4 * 32 * 3 * 4, (('D_0028BC10', 0),)),
    (0x28c220, 'D_0028C220', 16, ()),
    (0x290000, 'leaderBaseIcons', 2 * 10, ()),
    (0x290020, 'duelAttrIcons', 9 * 10, ()),
    (0x290080, 'duelIcons', 280 * 10, (
        ('duelIcons_2', 0), ('duelIcons_3', 0), ('D_00290080_1bb6d0', 0),
        ('D_00290080_1c0a30', 0), ('AttributeIconID', 10),
        *((f'D_{0x290080 + 10 * i:08X}', 10 * i) for i in ICON_VIEWS))),
    # A-Z, 0-9 and '?' in each of three fonts; exclude trailing alignment.
    (0x290b70, 'windowFontGlyphs', 3 * 37 * 10, ()),
    (0x291000, 'duelStageParams', 0xc0, (('D_0029100C',12),('D_00291020',32),
                                         ('D_002910B0',0xb0),('D_002910B8',0xb8))),
    (0x2910c0, 'D_002910C0', 16, ()),
    (0x2910d0, 'D_002910D0', 16, ()),
    *((a, f'D_{a:08X}', 4, ()) for a in range(0x2910e0,0x291110,8)),
    (0x291110, 'D_00291110', 16, ()),
    (0x291120, 'D_00291120', 16, ()),
    # CommandGuide: choices 0..20, four packed (graphic, position, text)
    # records each. FieldPiece and DualShock2 then copy their own vectors.
    (0x291180, 'D_00291180', 21 * 4 * 4, ()),
    (0x2912d0, 'D_002912D0', 16, ()),
    (0x2912e0, 'D_002912E0', 4 * 16, ()),
    (0x291320, 'D_00291320', 16, ()),
    (0x291360, 'D_00291360', 4, ()),
    (0x291368, 'D_00291368', 4, ()),
    # Init3DView copies two vec4s, a nine-vector parameter block, and a
    # three-float intensity; Act3DView and Draw3DView edit the same light.
    (0x291370, 'D_00291370', 16, ()),
    (0x291380, 'D_00291380', 9 * 16, ()),
    (0x291410, 'D_00291410', 16, ()),
    (0x291420, 'D_00291420', 12, ()),
    (0x291430, 'cardViewerLight', 48, (('cameraSPX', 16),)),
    *((a, f'D_{a:08X}', 16, ()) for a in (0x291460, 0x291470, 0x291480)),
    (0x2914a0, 'D_002914A0', 2 * 4, ()),  # LP bar colours
    # SzDuel_InitMapEdit copies both quadwords before calling the camera setters.
    (0x2914b0, 'D_002914B0', 16, ()),
    (0x2914c0, 'D_002914C0', 16, ()),
    # Map crosshair, cursor and own/other/warning colours are single RGBA
    # words (not the padding between them). The unit renderer, camera,
    # card-node and AddUnit paths copy four-word records, while the
    # leader base initializes all four homogeneous corners as one object.
    *((a, f'D_{a:08X}', 4, ()) for a in range(0x2914d0, 0x2914f1, 8)),
    *((a, f'D_{a:08X}', 16, ()) for a in range(0x291500, 0x291590, 16)),
    (0x291590, 'D_00291590', 4 * 16, ()),
    *((a, f'D_{a:08X}', 16, ()) for a in range(0x2915d0, 0x291600, 16)),
    # 1e4640 / 1e471c: the hand cursor copies eight xyzw corners and
    # a four-word rotation before applying its own angle and atlas extents.
    (0x291600, 'D_00291600', 8 * 16, ()),
    (0x291680, 'D_00291680', 16, ()),
    # Ten selectable stages plus the interpolation endpoint for stage seven.
    (0x291690, 'battleStageParams', 11 * 0xc0, ()),
    (0x291ed0, 'D_00291ED0', 20 * 32, ()),
    (0x292160, 'abLocDataMax', 4, ()),
    (0x292168, 'battleLoadedStage', 4, ()),
    (0x292170, 'stageCameraOffsets', 11 * 4, (('D_00292174',4),)),
    (0x2921a0, 'D_002921A0', 12, ()),
    (0x2921b0, 'D_002921B0', 12, ()),
    (0x2921c0, 'D_002921C0', 16, ()),
    (0x2921d0, 'D_002921D0', 16, ()),
    (0x2921e0, 'battleStageSoundOn', 1, ()),
    (0x2921f0, 'D_002921F0', 0x90, ()),
    (0x292280, 'D_00292280', 12, ()),
    (0x292290, 'D_00292290', 12, ()),
    *((a, f'D_{a:08X}', 16, ()) for a in range(0x2922a0,0x292310,16)),
    (0x292310, 'D_00292310', 4 * 16, ()),  # four corners of the sea reflection plane
    (0x292350, 'D_00292350', 12, ()),
    (0x292360, 'sTrimX', 8, ()),
    (0x292368, 'sTrimY', 8, ()),
    (0x292370, 'sFlipX', 2, ()),
    (0x292378, 'sFlipY', 2, ()),
    (0x292380, 'D_00292380', 5 * 4, ()),
    (0x2923a0, 'D_002923A0', 3 * 2 * 2 * 4 * 4, ()),
    (0x292460, 'D_00292460', 2 * 4, ()),
    # Relative byte offsets into the individual merged-file requests, not EAs.
    (0x2924b0, 'D_002924B0', 0x292a50 - 0x2924b0, ()),
    (0x292a50, 'modelFileOffsets', 82 * 4, (('D_00292A54', 4),)),
    (0x292c10, 'D_00292C10', 9 * 4, ()),
    (0x292c40, 'D_00292C40', 9 * 4, ()),
    (0x292c70, 'D_00292C70', 9 * 4, ()),
    (0x292ca0, 'D_00292CA0', 39 * 4, ()),
    (0x292d40, 'D_00292D40', 39 * 4, ()),
    (0x292de0, 'D_00292DE0', 39 * 4, ()),
    (0x292f20, 'D_00292F20', 3 * 4, ()),
    (0x292f60, 'icolF', 4, ()),
    (0x292f68, 'icolT', 4, ()),
    (0x292f70, 'wFrame', 2, ()),
    (0x292f78, 'nCameraCur', 4, ()),
    (0x292f80, 'nEffCur', 4, ()),
    *((a, f'D_{a:08X}', n, ()) for a,n in
      zip(range(0x292f90,0x292ff0,16),(16,16,12,12,16,16))),
    # Despite the old label this is the forward unit vector, not a 4x4 matrix.
    (0x293040, 'identityMatrix', 4 * 4, ()),
    (0x293070, 'gSzView_wFrame', 2, ()),
    (0x293078, 'D_00293078', 4, ()),
    (0x293080, 'D_00293080', 16, (('D_00293088', 8),)),
    (0x293d80, 'gsRegisterSets', 3 * 7 * 16, (('D_00293D80_207aa0', 0),)),
    (0x293ed0, 'D_00293ED0', 4, ()),  # Default blur tint; one packed RGBA word.
    (0x295080, 'D_00295080', 12, ()),
    # Campaign atlas, packed windows and map records use integer fields.
    # Adjacent field imports must name the same mutable storage.
    (0x2950a0, 'campaignSprites', 256 * 20, ()),
    (0x2964a0, 'te_data', 3 * 38, (('D_002964C6',38),('D_002964EC',76))),
    (0x296520, 'windowTextureTable', 11 * 256 * 2, ()),
    # PlayerWindow[16] is the first projecting window at +0xa0.
    # These tables cannot be independently aligned/garbage-collected.
    (0x297b20, 'campaignPlayerWindow', 0xa0 + 2 * 10, (
        ('D_00297B72',0x52),('D_00297B9A',0x7a),('D_00297BA4',0x84),('D_00297BCA',0xaa))),
    # Numeric 38-byte quad templates used by the player, enemy and terrain panels.
    *((a, name, count * 38, ()) for a,name,count in (
        (0x297be0,'tex_batti_data',4), (0x297c80,'starSprites',3),
        (0x297d00,'tex_batti_data2',4), (0x297da0,'tex_hosi_data2',3),
        (0x297e20,'campaignDeckSprites',3))),
    (0x297ea0, 'teki_syurui_tex_no', 2, ()),
    *((a, name, count * 38, ()) for a,name,count in (
        (0x2980a0,'teki_syurui_data',1),
        (0x2980d0,'roseSprites',2), (0x298120,'roseSprites2',2),
        (0x298170,'campaignWindowItems',4), (0x298210,'campaignCardItems',2),
        (0x298260,'campaignSystemIcons',4), (0x2982f8,'D_002982F8',1), (0x298320,'camp_window_Enemy',3),
        (0x2983a0,'campaignEnemyWindowItems',6), (0x298490,'campaignTerrainColourTop',2),
        (0x2984e0,'campaignTerrainColourBottom',2), (0x298530,'campaignTerrainParts',10),
        (0x2986b0,'campaignTerrainGauge',20), (0x298a00,'campaignTerrainGaugeFrame',3))),
    (0x298a80, 'cinemaBlackBars', 2 * 38, ()),
    (0x298ad0,'teki_a_seru',3 * 38,
        (('D_00298ADA',10),('D_00298AF6',38),('D_00298B1C',76))),
    (0x298b50,'campaignButtonIcons',2 * 38, ()),
    (0x298ba0, 'campaignPlaces', 22 * 52, tuple((f'D_{a:08X}', a - 0x298ba0) for a in (
        0x298ba0,0x298ba4,0x298ba8,0x298bb0,0x298bb2,0x298bd4,0x298c32,0x298cd0,
        0x298d0c,0x298d14,0x298d6a,0x298ddc,0x298de4,0x298dec,0x298dee,0x298e10))),
    (0x299020, 'campaignRoutes', 2 * 16 * 76, (('D_00299066',0x46),)),
    (0x2999a0, 'Name_Screen_data', 3 * 3 * 2, ()),
    (0x2999cc, 'D_002999CC', 0x299a30 - 0x2999cc, ()),  # four expressions per opponent
    (0x299a30, 'cardModelHeights', 0x2ab, ()),  # one byte per monster
    (0x299ce0, 'campaignDeckChoiceSets', 16 * 2, ()),
    (0x299d00, 'campaignDeckChoices', 17 * 12, ()),
    (0x299dd0, 'campaignTextures', 16 * 4, ()),
    (0x299e10, 'campaignState', 0x14c, (('D_00299EDA',0xca),)),
    # 3D_Poly_Init writes 16 four-vertex fans starting at +0xec, then
    # sixteen 0x34-byte records through D_0029A44C. Keep all views together.
    (0x299f60, 'campaignCoord', 0x4ec + 16 * 0x34,
        (('D_00299F90',0x30),('D_0029A000',0xa0),('D_0029A44C',0x4ec))),
    *((a, f'D_{a:08X}', 16, ()) for a in range(0x29a790,0x29a7e0,16)),
    (0x29a7e0, 'D_0029A7E0', 16, ()),
    (0x29a7f0, 'D_0029A7F0', 10 * 3 * 2, ()),
    (0x29a830, 'D_0029A830', 10, ()),
    *((a, f'D_{a:08X}', n * 38, ()) for a,n in (
        (0x29a840,6),(0x29a930,1),(0x29a960,3),(0x29a9e0,1))),
    (0x29aa08, 'D_0029AA08', 10, ()),
    *((a, f'D_{a:08X}', n * 38, ()) for a,n in (
        (0x29aa20,1),(0x29aa50,2),(0x29aaa0,1),(0x29aad0,2),(0x29ab20,1),(0x29ab50,1))),
    (0x29ab80, 'D_0029AB80', 38, ()),
    (0x29abb0, 'D_0029ABB0', 16, ()),
    *((a, f'D_{a:08X}', n * 38, ()) for a,n in (
        (0x29abc0,1), (0x29abf0,1), (0x29ac20,4), (0x29acc0,4),
        (0x29ad60,5), (0x29ae20,1), (0x29ae50,1), (0x29ae80,1))),
    (0x29aea8, 'D_0029AEA8', 4, ()),
    (0x29aeb0, 'worldMapDialogueTextXOffset', 16, ()),
    (0x29aec0, 'D_0029AEC0', 38, ()),
    (0x29af50, 'D_0029AF50', 2 * 38, ()),
    (0x29afa0, 'D_0029AFA0', 38, ()),
    (0x29afd0, 'D_0029AFD0', 38, ()),
    (0x29b000, 'D_0029B000', 16, ()),  # campaign deck leader position
    (0x29b010, 'D_0029B010', 16, ()),  # same leader's rotation
    (0x29b020, 'D_0029B020', 4 * 10, ()),
    (0x29b050, 'anOfs_ICON', 5 * 4, (('D_0029B054', 4),)),
    (0x29b100, 'D_0029B100', 14, ()),
    (0x29b1be, 'D_0029B1BE', 13, ()),
    (0x29b200, 'bgColour', 0x40, ()),
    (0x29b240, 'lightdir', 0x30, ()),
    (0x29b270, 'lightcol', 0x30, ()),
    (0x29b2a0, 'D_0029B2A0', 0x10, ()),
    (0x29b2b0, 'D_0029B2B0', 3, ()),  # SzColor_RGB2HLS byte triple

    # 683 monster rows in the equip detail page; the toon predicate reads
    # bit 1 of the seventh byte through a separately imported name.
    (0x29d580, 'equipMatchTable', 0x2ab * 7, (('D_0029D586', 6),)),
    # Fusion(), 0x249614: bounded scan of packed 10-bit ingredient/result
    # fields. The fallback value after the final record is not a record.
    (0x29e830, 'fusionTable', 0x67ac * 4, ()),

    (0x2b86e8, 'D_002B86E8', 14, ()),  # rule diagnostic format
    # TaHand_IsDestinyCondition produces 1..7; rows 0 and 8 contain
    # no-card sentinels. Three u16 reads stride together at 0x26f95c.
    (0x2b8700, 'destinyDrawTable', 9 * 6, (('D_002B8702',2),('D_002B8704',4))),
    (0x2b8740, 'slotLamps', 17, ()),
    (0x2b8760, 'D_002B8760', 6 * 4, ()),
    (0x2b8780, 'D_002B8780', 5 * 4, ()),
    (0x2b87a0, 'D_002B87A0', 84 * 20, ()),
    (0x2b8e30, 'D_002B8E30', 16, ()),
    (0x2b8e40, 'D_002B8E40', 17 * 4, ()),
    (0x2bc2a0, 'D_002BC2A0', 50, ()),  # display-mode diagnostic format
    (0x2be120, 'D_002BE120', 2 * 4, ()),  # +0/-0 for the resident fmodf
    (0x2be660, 'debugMenuItems', 29, (('D_002BE660_1a6ff0',0),)),
    (0x2be7d0, 'D_002BE7D0', 0x2be833-0x2be7d0, (
        ('D_002BE7D5',5), ('D_002BE7E5',0x15), ('D_002BE809',0x39),
        ('D_002BE809_b',0x39), ('D_002BE80F',0x3f), ('D_002BE80F_b',0x3f),
        ('D_002BE815',0x45), ('D_002BE821',0x51))),
    (0x2be840, 'sideColors', 16 * 2 * 4, (('sideColors_2', 0), ('sideColors_3', 0),
        ('D_002BE850', 0x10), ('D_002BE858', 0x18), ('D_002BE860', 0x20),
        ('D_002BE8A4', 0x64))),
    (0x2be8c0, 'fieldColors', 10 * 3 * 4, ()),
    (0x2be940, 'gSzDuel_aicolMsg', 4 * 4, (
        ('D_002BE944', 4), ('D_002BE948', 8), ('D_002BE94C', 12))),
    (0x2be950, 'windowFontSizes', 3 * 2, (('D_002BE951', 1),)),
    (0x2be9c0, 'windowFrameOffsets', 14 * 4, ()),
    (0x2be9f8, 'windowDecoOffsets', 8, ()),
    (0x2bea00, 'icolRgba', 4, ()),
    (0x2beac0, 'SzDuel_CustomDuelMenu', 2 * 2 * 5, (('D_002BEAC0_1c6170', 0),)),
    (0x2bee50, 'D_002BEE50', 0x2beec6 - 0x2bee50, ()),  # ten sort-key names
    # Seventeen contiguous dialog headings; the following YES, NO and ??
    # strings are referenced directly by the window drawer.
    (0x2beec6, 'D_002BEEC6', 0x2bef6f - 0x2beec6, (('D_002BEF67', 0xa1),)),
    (0x2bef6f, 'D_002BEF6F', 4, ()),
    (0x2bef73, 'D_002BEF73', 3, ()),
    (0x2bef76, 'D_002BEF76', 3, ()),
    (MENU_STRING_BASE, 'passwordKeyHannibal', MENU_STRING_END - MENU_STRING_BASE,
     tuple((f'D_{a:08X}', a - MENU_STRING_BASE) for a in MENU_STRING_VIEWS)),
    (0x2bf080, 'gSzDuel_CardConstInfo', 854 * 20, ()),
    # Only monsters (id < 0x2ab) carry five pairs on the leader ability page.
    (0x2c3338, 'D_002C3338', 0x2ab * 5 * 8, (('D_002C3338_1df5f0', 0),)),
    (0x2c9df0, 'D_002C9DF0', 256 * 5 * 8, (('D_002CB17C', 0x138c),)),
    (0x2cc5f0, 'D_002CC5F0', 171 * 8, ()),
    (0x2ccb48, 'gSzDuel_NameIndex0', 854 * 2, ()),
    (0x2cd1f4, 'gSzDuel_NameIndex1', 854 * 2, ()),
    # Camera/angle indexes can extend into the neighboring halfword table.
    # Preserve the original adjacency, including the GetCamDist view (854 IDs).
    (0x2bd0c0, 'D_002BD0C0', 257, (('D_002BD0C1',1),)),  # EOF then unsigned-byte classes
    (0x2cdf4c, 'gSzDuel_Camera', 0x2ce9fc + 223 * 2 - 0x2cdf4c,
        (('gSzDuel_CardDefaultCamDist', 0x558), ('D_002CE9FC', 0x2ce9fc-0x2cdf4c))),
    (0x2cebbc, 'gSzDuel_DuelData', 0x2cee5c - 0x2cebbc,
        (('gSzDuel_RingData', 10), ('gSzDuel_StageData', 12),
         ('gSzDuel_EventData', 0xfc), ('gSzDuel_FieldData', 0x28c))),
    (0x2cee5c, 'gSzDuel_MapData', 46 * 7 * 7, ()),
    (0x2cf730, 'D_002CF730', 27, (('D_002CF746',22),)),
    # SzEvent_Draw_Pipe advances 12 bytes until the second signed ID is negative.
    (0x2cf750, 'aCastleData', 37 * 12, ()),
    (0x2cf910, 'gSzModel_awIgnore', 9 * 2, ()),
    (0x2cf990, 'D_002CF990', 0x220, tuple((f'D_{addr:08X}', addr-0x2cf990)
        for addr in (0x2cf9ac,0x2cf9bc,0x2cf9dd,0x2cf9f0,
                     0x2cf9f5,0x2cfa0a,0x2cfa17,0x2cfa1d,0x2cfa2a,0x2cfa30,
                     0x2cfa3a,0x2cfa3f,0x2cfa44,0x2cfa58,0x2cfa60,0x2cfa6c,
                     0x2cfa72,0x2cfa75,0x2cfaa2,0x2cfac2,0x2cfaf2,0x2cfb16,
                     0x2cfb18,0x2cfb32,0x2cfb34,0x2cfb3a,0x2cfb3c,0x2cfb40,
                     0x2cfb45,0x2cfb4b,0x2cfb4d,0x2cfb4f,0x2cfb64,0x2cfb7d,
                     0x2cfb94)) + (('D_002CFA17_1e8bf0', 0x87),('D_002CFA17_1e90b0', 0x87))),
    (0x2cfc70, 'textAlphas', 3 * 16, ()),
    (0x2cfca0, 'textColors', 3 * 16, ()),
    (0x2cfcd0, 'textDefaultRect', 16, (('D_002CFCD0_1fe290', 0),)),
    (0x2d078c, 'gBaseOfs', 20, ()),
    (0x2d07f4, 'D_002D07F4', 6, ()),
    (0x2d07fa, 'D_002D07FA', 5, ()),
    (0x2d07ff, 'D_002D07FF', 7, ()),
    (0x2d0806, 'D_002D0806', 0x2a, ()),
    (0x2d0830, 'alphaBlendModes', 4 * 8, ()),
    (0x2d0850, 'rankExpTable', 13 * 2, (('D_002D0868', 24),)),
    (0x2d0870, 'specialCards', 16 * 6, ()),
    (0x2d08d0, 'treasureData', 22 * 4, (('D_002D08D2', 2),)),
    (0x2d0970, 'gSzData_ConstDeck', 51 * 41 * 2, ()),
    (0x2d19d0, 'D_002D19D0', 3073 * 4, (('D_002D19D0_1fdb90', 0),
        ('playerNameOffset', 8), ('D_002D19E0', 16))),
    (0x2d49d4, 'StringBlob', 74252 * 2, (('D_002D49D4_1fdb90', 0),)),
    # Every literal glyph in the retail message streams: 0..368, 22 rows
    # of eleven packed bytes. The next word-aligned object is an EE jump table.
    (0x2f8dec, 'gSzMsgImage', 369 * 242, ()),
    (0x30f0b0, 'D_0030F0B0', 0x30f11f - 0x30f0b0, tuple((f'D_{a:08X}',a-0x30f0b0)
        for a in (0x30f0bb,0x30f0c7,0x30f0d4,0x30f0e8,0x30f0f7,0x30f0fc,0x30f102,
                  0x30f107,0x30f10c,0x30f113,0x30f118))),
    (0x30f11f, 'D_0030F11F', 0x30f1e8 - 0x30f11f, ()),  # 22 map place names
    (0x30f1e8, 'D_0030F1E8', 7, ()),
    (0x30f1ef, 'D_0030F1EF', 7, ()),
    *((a, f'D_{a:08X}', n, ()) for a,n in (
        (0x30f1f6,29),(0x30f213,20),(0x30f227,29),(0x30f244,18))),
    (0x30f300, 'D_0030F300', 3 * 11, ()),  # icon filenames
    (0x30f321, 'D_0030F321', 10, ()),
    (0x30f32b, 'D_0030F32B', 5, ()),
    (0x30f330, 'D_0030F330', 27, ()),
)
BSS = (
    (0x30ff00, 'g_vec_temp', 4 * 16, (('D_0030FF00', 0),)),
    (0x30ff40, 'g_SDValue', 4, ()),
    (0x30ff48, 'g_SDBuffer', 4, ()),
    (0x317490, 'duelState', 0xd70, tuple((f'D_{a:08X}', a - 0x317490) for a in (
        0x317b30, 0x317b60, 0x317b68, 0x317b6c, 0x3180e4, 0x318110, 0x318116, 0x318118,
        0x31811a, 0x31811c, 0x318122, 0x31814e, 0x3181c6, 0x3181de, 0x3181e4, 0x3181f3, 0x3181f4))),
    # ActCardTest writes the rotation and card number through this base;
    # DrawCardTest reads the same values through separately named fields.
    (0x318200, 'cardTestState', 0x74, (('D_0031825C', 0x5c), ('D_00318270', 0x70))),
    (0x318280, 'duelUnits', 3 * 11 * 0x5c, ()),
    (0x318e60, 'boardSquares', 7 * 7 * 0x1c, ()),
    (0x3193c0, 'cardRequests', 32 * 0xa0, ()),
    (0x31a7c0, 'cardControls', 6 * 0xa0, ()),
    (0x31ab80, 'RotY', 4, ()),
    (0x31ab88, 'battleState', 12, (('D_0031AB90',8),)),
    (0x31ab98, 'chRate', 1, ()),
    (0x31aba0, 'chFlip', 1, ()),
    (0x31abb0, 'modelSlots', 84 * 4, tuple((name,0) for name in
        ('D_0031ABB0_b','D_0031ABB0_b_2','D_0031ABB0_b_3','D_0031ABB0_1e8bf0','D_0031ABB0_1e90b0'))),
    (0x31bb00, 'motionBlurMode', 4, (('D_0031BB00_1ef8a0',0),)),
    (0x31bb10, 'modelDrawCache', 4, ()),
    (0x31bb20, 'gSzModel_fRefLock', 4, ()),
    (0x31bb28, 'gSzModel_nRefLock', 4, ()),
    (0x31bb30, 'wAlphaMode', 2, ()),
    (0x31bb38, 'nBlurUse', 4, ()),
    (0x31bb40, 'nBlurCur', 4, ()),
    (0x31bb48, 'nEffCur2', 4, ()),
    (0x31beb0, 'views', 4, (('D_0031BEB0_b', 0),)),
    (0x31bec0, 'cameraRequests', 8 * 0x30, ()),
    (0x31c040, 'nCurLight', 4, ()),
    (0x31c048, 'gSzView_pCamera', 4, ()),
    (0x31c050, 'fadeSlots', 2 * 12, ()),
    (0x31c070, 'textState', 0x27c, (('D_0031C070_1fdb90', 0),
        ('D_0031C070_1fe290', 0), ('MessageArray', 0x1c), ('Msg_DefPrioZ', 0x274))),
    (0x325c80, 'debugState', 0x30, (('D_00325C80_203e20', 0),
        ('D_00325C80_2047f0', 0), ('debugFlags', 0x2c))),
    (0x325cb0, 'nSaveCount', 4, ()),
    (0x325cc0, 'viewClipPlanes', 6 * 5 * 4, ()),  # Ex3d_InitClipPlane -> Ex3d_ViewClip
    (0x325d38, 'mainDrawList', 16, ()),
    (0x32a610, 'gRhModel_mlsmSwapArea', 17 * 16, ()),
    (0x32f790, 'saveProfiles', 2 * 0xffa0, (('saveProfiles_2', 0), ('dotr_profile_bytes', 0))),
    (0x34f6d0, 'profileZeroSide', 1, ()),
    (0x34f6f0, 'campaignAct2Lock', 4, ()),
    (0x34f6f8, 'campaignHelpFlag', 1, (('D_0034F6F8_21c510',0),)),
    (0x34f700, 'practiceDuelFlag', 1, ()),
    (0x34f708, 'practiceDuelEnd', 1, ()),
    (0x34f710, 'campaignMoveDone', 1, ()),
    # Memory-card icon header: cleared as a unit, then filled by field.
    (0x34f720, 'D_0034F720', 0x3c4, tuple((f'D_{a:08X}',a-0x34f720) for a in
        (0x34f726,0x34f72c,0x34f730,0x34f770,0x34f7a0,0x34f7d0,0x34f7e0,
         0x34f824,0x34f864,0x34f8a4))),
    (0x34fae8, 'memCardTrunkData', 4, ()),
    (0x34faec, 'WhiteSaveData', 4, ()),
    (0x34faf0, 'saveFileHeader', 4, ()),
    (0x34fb00, 'D_0034FB00', 0x840, tuple((f'D_{0x34fb00+i:08X}', i) for i in
        (4,8,0xc,0x10,0x14,0x18,0x20,0x24,0x34,0x36))),
    (0x351178, 'gSh_DlgInfo', 6, ()),
    (0x351180, 'slotFlares', 3 * 0x30, ()),
    (0x351210, 'slotFlash', 20, ()),
    (0x351228, 'slotPacket', 4, ()),
    (0x351230, 'slotReelCards', 4, ()),
    (0x351240, 'slotReels', 3 * 0x3a, tuple((f'D_{0x351240+i:08X}',i)
        for i in (1,6,8,0x52))),
)


def emit_fusions(lines, data):
    """Index the original first match by larger card, then smaller card."""
    import struct
    groups = [{} for _ in range(1024)]
    for (word,) in struct.iter_unpack("<I", data):
        large, small = word & 1023, (word >> 10) & 1023
        if small > large:
            raise ValueError("unreachable fusion key")
        groups[large].setdefault(small, (word >> 20) & 1023)
    starts, entries, high = [], [], bytearray()
    for group in groups:
        starts.append(len(entries))
        for key, result in sorted(group.items()):
            # Aligned halfwords for the search; fetch the extra nibble only on hit.
            if len(entries) % 2 == 0:
                high.append(0)
            high[-1] |= (result >> 6) << (4 * (len(entries) % 2))
            entries.append(key | ((result & 63) << 10))
    starts.append(len(entries))
    for name, directive, values in (("start", "short", starts), ("entry", "short", entries),
                                    ("high", "byte", high)):
        sym = "_dotr_fusion_" + name
        lines.extend(('.section .rodata.dotr_fusion,"a",@progbits', '.balign 4',
                      f'.global {sym}', f'.type {sym},@object', f'{sym}:'))
        for i in range(0, len(values), 16):
            lines.append(f'.{directive} ' + ','.join(map(str, values[i:i+16])))
        lines.append(f'.size {sym},.-{sym}')


def emit(elf, dest, *, native=False):
    span = image_reader(elf.read_bytes())
    symbols = {}
    for name in ('symbol_addrs.txt', 'linker_syms.txt'):
        for sym, value in re.findall(r'^(\w+) = 0x([0-9a-fA-F]+);', (ROOT/'config'/name).read_text(), re.M):
            symbols[sym] = int(value, 16)
    lines = []
    for zero, rows in ((False,sorted((*TABLES,*GRAPHICS_TABLES))),
                       (True,sorted((*BSS,*LIGHT_FOG_BSS)))):
        end = 0
        for addr, sym, size, aliases in rows:
            if addr < end:
                raise ValueError(f'overlapping object {sym}')
            end = addr + size
            if sym == 'fusionTable':
                if symbols[sym] != addr or aliases:
                    raise ValueError("unexpected FusionDat layout")
                emit_fusions(lines, span(addr, size))
                continue
            if sym in ('duelState','duelUnits','boardSquares','cardRequests','cardControls',
                       'gSh_DlgInfo','slotFlash','slotReels','teki_a_seru','campaignButtonIcons',
                       'campaignSprites','campaignPlaces','campaignRoutes','campaignPlayerWindow',
                       'campaignDeckChoiceSets','campaignDeckChoices','campaignTextures','campaignState'):
                # Overlay code imports named fields inside these same arrays;
                # a separately allocated variable would silently fork the state.
                aliases = tuple(sorted(set(aliases) | {(n,v-addr) for n,v in symbols.items()
                                    if n != sym and addr <= v < end}))
            section = f'.bss.{sym},"aw",@nobits' if zero else f'.data.{sym},"aw",@progbits'
            lines.extend((f'.section {section}', '.balign 16', f'.global _{sym}', f'.type _{sym},@object', f'_{sym}:'))
            for label, offset in ((sym, 0), *aliases):
                if native and label == "GSUserAddress":
                    continue
                if label != 'dotr_profile_bytes':
                    value = int(label[2:],16) if re.fullmatch(r'D_[0-9a-fA-F]+',label) else symbols[label]
                    if value != addr + offset or not 0 <= offset < size:
                        raise ValueError(f'unexpected address for {label}')
                if label != sym:
                    lines.extend((f'.global _{label}', f'.set _{label},_{sym}+{offset}'))
            if zero:
                lines.append(f'.space {size}')
            else:
                data = span(addr,size)
                if sym in ('campaignTextures','campaignCoord') and any(data):
                    raise ValueError(f'expected zero-initialized {sym}')
                lines.extend('.byte '+','.join(map(str,data[i:i+16])) for i in range(0,size,16))
            lines.append(f'.size _{sym},{size}')
    from graphics.tools.cook_deck_font import emit as emit_deck
    emit_deck(lines, span)
    emit_pointer_tables(lines, span)
    # Native pointers to the nine model folder formats, including three
    # references to the same monster format. Never store EE addresses here.
    import struct
    # One real SH-4 relocation per merged-file descriptor. Never copy the EE
    # pointer plane (or the fixed EE destination arenas in modelGroupInfo).
    def words(addr, count):
        return struct.unpack(f'<{count}I', span(addr, 4 * count))

    # Face descriptors end each set of 8-byte rectangles, patterns and
    # animation records. Two equip-rule base labels fall *inside* this pool:
    # indexing by card ID 0x2f0 reaches the type bytes and score halfwords
    # just beyond the 22-face directory. Preserve their shared offsets while
    # relocating every EE pointer (3 per descriptor plus 22 in the directory).
    base = 0x29b308
    directory = symbols['faceSetIndex']
    heads = words(directory,22)
    lines.extend(('.section .data.dotr_faces,"aw",@progbits','.balign 8','.Lfaces:'))
    def face_bytes(addr, length):
        data = span(addr,length)
        lines.extend('.byte '+','.join(map(str,data[i:i+16])) for i in range(0,length,16))
    start = base
    for head in heads:
        rect, pat, rec, count = words(head,4)
        if (rect!=start or not rect<pat<rec<head<directory or
            (pat-rect)%8 or rec-pat!=8*count or (head-rec)%8):
            raise ValueError('unexpected portrait descriptor')
        face_bytes(start,head-start)
        lines.extend(f'.long .Lfaces+{p-base}' for p in (rect,pat,rec))
        lines.append(f'.long {count}')
        start = head+16
    if start!=directory:
        raise ValueError('unexpected portrait directory position')
    lines.extend(('.global _faceSetIndex','_faceSetIndex:'))
    lines.extend(f'.long .Lfaces+{p-base}' for p in heads)
    start = directory+4*len(heads)
    score = symbols['AnmPat_Bakura_used_for_EnchantScore']
    if start != 0x29d1f0+0x2f0 or score+2*0x2f0 != start+50:
        raise ValueError('unexpected equip metadata position')
    face_bytes(start, 50+49*2)  # 49 classes, alignment, 49 scores
    for sym, addr in (('D_0029D1F0',0x29d1f0),('AnmPat_Bakura_used_for_EnchantScore',score)):
        lines.extend((f'.global _{sym}',f'.set _{sym},.Lfaces+{addr-base}'))

    def pointer_table(name, targets):
        lines.extend((f'.section .rodata.{name},"a",@progbits', '.balign 4',
                      f'.global _{name}', f'.type _{name},@object', f'_{name}:'))
        lines.extend(f'.long _{target}' for target in targets)
        lines.append(f'.size _{name},.-_{name}')

    # DrawDialog and the trade/deck selection menus use pointers to complete
    # strings, in sequence. Reject pointers into a string or the next pool.
    for name, addr, count, base, end in (
            ('iconName', 0x29b068, 3, 0x30f300, 0x30f321),
            ('D_0029AEF0', 0x29aef0, 22, 0x30f11f, 0x30f1e8),
            ('D_00291130', 0x291130, 17, 0x2beec6, 0x2bef6f),
            ('sortKeyNames', symbols['sortKeyNames'], 10, 0x2bee50, 0x2beec6)):
        labels = span(base, end - base)
        offset = 0
        targets = []
        for ptr in words(addr, count):
            if ptr != base + offset:
                raise ValueError(f'unexpected {name} offset')
            targets.append(f'D_{base:08X}+{offset}')
            offset = labels.index(0, offset) + 1
        if offset != len(labels):
            raise ValueError(f'unexpected {name} extent')
        pointer_table(name, targets)
        if name == 'iconName':
            for n in (1,2):
                alias = f'_D_{addr + 4*n:08X}'
                lines.extend((f'.global {alias}', f'.set {alias},_iconName+{4*n}'))

    # Three column names in DrawTrade_Bag's pointer-valued local struct.
    trade_labels = words(0x291490, 3)
    if trade_labels != (0x2bef8d, 0x2bf011, 0x2bf019):
        raise ValueError('unexpected trade label pointers')
    pointer_table('D_00291490', [f'passwordKeyHannibal+{p - MENU_STRING_BASE}' for p in trade_labels])

    # The table order is not the order of definitions in szduel_builddeck.c;
    # index 4 means class, and index 10 is the card-number tiebreaker.
    comparators = [f'lSzDuel_{key}Cmp' for key in
                   ('NewComer', 'Name', 'AP', 'DP', 'Class', 'Attr', 'Level',
                    'DeckCost', 'Rank', 'CardColor', 'Number')]
    if words(symbols['sortCompareFuncs'], len(comparators)) != tuple(symbols[n] for n in comparators):
        raise ValueError('unexpected sort comparator order')
    pointer_table('sortCompareFuncs', comparators)
    lines.extend(('.section .rodata.texAnimModeNames,"a",@progbits', '.balign 4',
                  '.global _texAnimModeNames', '_texAnimModeNames:'))
    for ptr,name in zip(words(symbols['texAnimModeNames'],7),
                        (b'LOOP2',b'LOOP',b'REVERSE2',b'REVERSE',b'SHOT3',b'SHOT2',b'SHOT')):
        if not 0x2cf990 <= ptr < 0x2cfbb0-len(name) or span(ptr,len(name)+1) != name+b'\0':
            raise ValueError('unexpected texture animation mode')
        lines.append(f'.long _D_002CF990+{ptr-0x2cf990}')
    lines.extend(('.section .rodata.apLocData,"a",@progbits', '.balign 4',
                  '.global _apLocData', '_apLocData:'))
    offset = 0
    for ptr, count in zip(words(symbols['apLocData'],4), span(symbols['abLocDataMax'],4)):
        if ptr != 0x291ed0 + offset or not count:
            raise ValueError('unexpected battle object group')
        lines.append(f'.long _D_00291ED0+{offset}')
        offset += 32 * count
    if offset != 20 * 32:
        raise ValueError('unexpected battle object group extent')
    lines.extend(('.section .rodata.dotr_model_groups,"a",@progbits', '.balign 4',
                  '.global _dotr_model_groups', '_dotr_model_groups:'))
    for _, base, mask in struct.iter_unpack('<IHH', span(symbols['modelGroupInfo'], 7*8)):
        # Address zero requests an owned allocation from the native file queue.
        # Only the two numeric fields have the same meaning on both platforms.
        lines.extend(('.long 0', f'.short {base},{mask}'))
    files = words(0x292a50, 40)
    lines.extend(('.section .rodata.dotr_merge_rows,"a",@progbits', '.balign 4',
                  '.global _D_00292E80', '_D_00292E80:'))
    for i, (ptr, first, count, limit) in enumerate(zip(words(0x292e80, 39),
            words(0x292ca0, 39), words(0x292d40, 39), words(0x292de0, 39))):
        if (not 0 < limit <= count or first + count > 84 or ptr & 3 or
                not 0x2924b0 <= ptr <= 0x292a50 - limit * 4):
            raise ValueError(f'invalid merged model descriptor {i}')
        offsets = words(ptr, limit)
        if (offsets[0] or any(a >= b for a, b in zip(offsets, offsets[1:])) or
                any(off & 3 for off in offsets) or offsets[-1]+4 > files[i+1]-files[i]):
            raise ValueError(f'merged model offset outside request {i}')
        lines.append(f'.long _D_002924B0+{ptr-0x2924b0}')
    base = symbols['modelFolderNames']
    assert symbols['D_00292480_1e90b0'] == base == 0x292480
    lines.extend(('.section .data.modelFolderNames,"aw",@progbits','.balign 16',
                  '.global _modelFolderNames','_modelFolderNames:',
                  '.global _D_00292480_1e90b0','_D_00292480_1e90b0:'))
    formats = span(0x2cf990,64)
    for target in struct.unpack('<9I',span(base,36)):
        offset = target - 0x2cf990
        if not 0 <= offset < len(formats) or (offset and formats[offset-1]) or 0 not in formats[offset:]:
            raise ValueError('invalid model folder format')
        lines.append(f'.long _D_002CF990+{offset}')
    lines.extend(('.global _D_002CFA17_2','.set _D_002CFA17_2,_D_002CFA17'))
    # 32 AI choices followed by the five tutorial lessons. Preserve the
    # retail duplicates; entries are SH-4 symbol relocations, not EE PCs.
    controls = (['duelistControllerDefault'] + [f'duelistController{i:02}' for i in range(1,22)] +
                ['duelistControllerDefault']*10 + [f'TaTuto_Lesson{i}' for i in range(1,6)])
    words = struct.unpack('<40I', span(symbols['duelistControllers'],160))
    if tuple(symbols[n] for n in controls) + (0,0,0) != words:
        raise ValueError('unexpected retail duelist control table')
    lines.extend(('.section .rodata.duelistControllers,"a",@progbits','.balign 4',
                  '.global _duelistControllers','_duelistControllers:'))
    for name in controls:
        lines.append('.long _'+('dotr_duel_lesson1' if name=='TaTuto_Lesson1' else name))
    with dest.open('x') as f:
        f.write('\n'.join(lines)+'\n')


if __name__ == '__main__':
    emit(Path(sys.argv[1]), Path(sys.argv[2]))
