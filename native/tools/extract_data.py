#!/usr/bin/env python3
"""Adapt the pinned profile subsystem; read tables through ELF program headers."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
from extract_resident import write_if_changed, function

DATA_SHA = 'ba6c69162e53033a6d4e4055cfcbc85d4ba769a07e121cd650ad607156f4f8cc'
ELF_SHA = '1df7759b68e6aee73d8deab2efd2e556ec553d952af00fe8bf0f499a57298719'
SOURCE_PINS = {
    'include/functions.h': 'd144357f4b454b79cfa734223d584ea6e67632aa38f8f3550591e3c35974a7a9',
    'src/duel/szduel_state.c': '971ca29ad5cf533562596a6fccf0708c0188a3b0395b9f3cb7951cdd1e1de909',
}


def generate(repo, executable, out):
    for path, digest in SOURCE_PINS.items():
        assert hashlib.sha256((repo/path).read_bytes()).hexdigest() == digest, path+' changed'
    raw = (repo / 'src/system/szdata.c').read_bytes()
    assert hashlib.sha256(raw).hexdigest() == DATA_SHA, 'profile source changed'
    elf = executable.read_bytes()
    assert hashlib.sha256(elf).hexdigest() == ELF_SHA, 'wrong retail executable'
    assert elf[:7] == b'\x7fELF\x01\x01\x01'
    assert struct.unpack_from('<H', elf, 18)[0] == 8, 'expected MIPS ELF'
    phoff = struct.unpack_from('<I', elf, 28)[0]
    entsize, count = struct.unpack_from('<HH', elf, 42)
    segments = [struct.unpack_from('<8I', elf, phoff + i * entsize) for i in range(count)]
    provenance = []

    def table(name, address, size):
        matches = [s for s in segments if s[0] == 1 and s[2] <= address
                   and address + size <= s[2] + s[4]]
        assert len(matches) == 1, name
        s = matches[0]
        offset = s[1] + address - s[2]
        value = elf[offset:offset+size]
        assert len(value) == size
        provenance.append(dict(name=name, address=address, elf_offset=offset,
                               bytes=size, sha256=hashlib.sha256(value).hexdigest()))
        return value

    # Native table storage has explicit 16/32-bit alignment, not packed ELF views.
    definitions = []
    for name, address, size, typ, dims in [
        ('gSzData_ConstDeck', 0x2d0970, 51*41*2, 'u16', '[51][41]'),
        ('rankExpTable', 0x2d0850, 13*2, 'u16', '[13]'),
        ('AlternateCardIds', 0x2cd8a0, 854*2, 'u16', '[854]'),
        ('gSzDuel_CardConstInfo', 0x2bf080, 854*20, 'u8', '[854*20]'),
        ('dotr_special_cards', 0x2d0870, 16*6, 'u16', '[48]'),
        ('dotr_treasures', 0x2d08d0, 22*4, 'u16', '[44]'),
    ]:
        values = table(name, address, size)
        values = list(values) if typ == 'u8' else struct.unpack('<'+'H'*(size//2), values)
        if name == 'gSzData_ConstDeck':
            initializer = ',\n'.join('{'+','.join(map(str, values[i:i+41]))+'}' for i in range(0,len(values),41))
        else:
            initializer = ',\n'.join(','.join(map(str, values[i:i+24])) for i in range(0,len(values),24))
        definitions.append(f'{typ} {name}{dims} __attribute__((aligned(8))) = {{\n{initializer}\n}};')
    write_if_changed(out/'data_tables.c', '#include "profile.h"\n'+'\n'.join(definitions)+'\n')

    text = raw.decode().replace('#include "common.h"', '#include "profile.h"\n#define GAME_H\n#define INCLUDE_ASM(...)')
    # Local decompiler views alias one object in the PS2 linker. Preserve the
    # same views on one aligned native object without conflicting C externs.
    views = []
    def bind(m):
        typ, name = m.group(1).strip(), m.group(2)
        backing = {'saveProfiles':'dotr_profiles', 'saveProfiles_2':'dotr_profiles',
                   'specialCards':'dotr_special_cards', 'treasureData':'dotr_treasures'}[name]
        views.append(dict(symbol=name, type=typ, backing=backing))
        if name.startswith('saveProfiles'):
            return ''
        return f'\n#undef {name}\n#define {name} (({typ} *){backing})'
    text = re.sub(r'extern ([\w ]+?) (saveProfiles(?:_2)?|specialCards|treasureData)\[[^]]*\];', bind, text)
    text = text.replace('extern u16 D_002D0868;', '#define D_002D0868 rankExpTable[12]')
    text = text.replace('extern u16 D_002D08D2[];', '#define D_002D08D2 (dotr_treasures + 1)')
    # Every indexed profile view has the same verified 0xffa0-byte stride.
    # Void pointers preserve assignment to the function's recovered local type.
    text = re.sub(r'&saveProfiles(?:_2)?\[([^]]+)\]', r'((void *)dotr_profiles[\1])', text)
    text = re.sub(r'\bsaveProfiles(?:_2)?\b', '((void *)dotr_profiles)', text)
    text = text.replace('(u32)((void *)dotr_profiles)', '(uintptr_t)((void *)dotr_profiles)')
    text = text.replace('(i + (u32)player)', '(i + (uintptr_t)player)')
    text = text.replace('((Slot_00215280 *)(((void *)dotr_profiles) + (var_v1 * 0xFFA0)))[deck] + 0x7D9C + 0x7FF8',
                        '(u8 *)dotr_profiles + var_v1 * 0xFFA0 + deck * 0x54 + 0xFD94')
    # Do not form an out-of-bounds table pointer before validating the index.
    text = text.replace('    deck = gSzData_ConstDeck[deckNo];\n    if (!(deckNo >= 0 && deckNo < 51)) {\n        return;\n    }',
                        '    if (!(deckNo >= 0 && deckNo < 51)) {\n        return;\n    }\n    deck = gSzData_ConstDeck[deckNo];')
    # The EE compiler permits this unaligned 64-bit view at a 76-byte stride.
    # SH-4 does not; the field occupies the same low 14 bits of a 16-bit word.
    text = text.replace('u64 rank : 14;\n    u64 flags : 2;\n    u64 rest : 48;', 'u16 rank : 14;\n    u16 flags : 2;\n    u16 experience;')
    text += '''
_Static_assert(sizeof(Save_00214290) == 0xffa0, "profile ABI");
_Static_assert(sizeof(Card_00214290) == 0x4c, "card ABI");
_Static_assert(sizeof(Slot_00214290) == 8, "trunk slot ABI");
_Static_assert(offsetof(Save_00214290, decks) == 0xfd94, "deck ABI");
_Static_assert(offsetof(Save_00214290, flags) == 0xff9c, "option ABI");
_Static_assert(sizeof(Card_00215D30) == 0x4c, "rank byte-safe ABI");

#include "campaign_deck.h"
#include "duel_api.h"
#include <string.h>

unsigned campaign_deck_active(const void *profile) {
    const u8 *bytes = profile;
    return bytes[offsetof(Save_00214290, flags)] & 3u;
}

bool campaign_deck_ready(const void *profile, unsigned slot) {
    if(slot >= CAMPAIGN_DECK_SLOTS) return false;
    const u8 *bytes = profile;
    Deck_00214290 deck;
    memcpy(&deck, bytes + offsetof(Save_00214290, decks) + slot * sizeof(deck), sizeof(deck));
    if((unsigned)deck.card >= 683 || deck.card == CARD_REJECTED) return false;
    for(unsigned i = 0; i < CAMPAIGN_DECK_CARDS; ++i) {
        if((unsigned)deck.cards[i] >= CARD_COUNT || deck.cards[i] == CARD_REJECTED) return false;
    }
    return true;
}
'''
    for typ in sorted({v['type'] for v in views if v['symbol'].startswith('saveProfiles')} - {'u8', 'unsigned char'}):
        text += f'_Static_assert(sizeof({typ}) == 0xffa0, "{typ} profile stride");\n'
    write_if_changed(out/'recovered_data.c', text)
    protos = '\n'.join(re.findall(r'^.*\bSzData_\w+\([^;]*\);$', (repo/'include/functions.h').read_text(), re.M))
    write_if_changed(out/'profile_api.h', '#pragma once\n'+protos+'\n')
    helper = function((repo/'src/duel/szduel_state.c').read_text(), 'SzDuel_Xax2New')
    helper += '\n'+function((repo/'src/duel/szduel_state.c').read_text(), 'SzDuel_New2Xax')
    write_if_changed(out/'recovered_card_ids.c', '#include "profile.h"\n'+helper+'\n')
    write_if_changed(out/'data-provenance.json', json.dumps(dict(source_sha256=DATA_SHA, supporting_sources=SOURCE_PINS,
        executable_sha256=ELF_SHA, tables=provenance, views=views,
        functions=re.findall(r'^(?:void \*|void|s32|s64|u16)\s*(SzData_\w+)\(',raw.decode(),re.M),
        adaptations=['linker aliases become typed native storage views',
                     'RollSpecial and PullDeck pointer arithmetic use uintptr_t',
                     'PushDeckLeader computes within full profile object instead of outside a small array view',
                     'SetupFromConstDeck validates deck index before forming its pointer',
                          'GetRank uses aligned 16-bit field instead of EE 64-bit view',
                          'Native checkpoint validation reads the recovered deck layout with alignment-safe copies'],
        native_providers=['PRNG for profile/card serials; no retail random-sequence claim',
                          'name buffer supplied by native profile API',
                          'text-cache invalidation epoch; no PS2 text objects exist']),indent=2)+'\n')


if __name__ == '__main__':
    p=argparse.ArgumentParser()
    p.add_argument('repository',type=Path); p.add_argument('executable',type=Path); p.add_argument('output',type=Path)
    a=p.parse_args(); a.output.mkdir(parents=True,exist_ok=True)
    generate(a.repository,a.executable,a.output)
