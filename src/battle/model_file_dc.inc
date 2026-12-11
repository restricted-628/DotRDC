/* Game-authored names (duel%02d, glass%03d, etc.) are retained in the
 * relocated folder table. Expand the stem once, never a formatted path as a
 * second printf template. Both callers supply a stack buffer; SzFile copies
 * the name or resolves the map row before returning. */
static int model_file_name(char *path, unsigned capacity, int kind, int number, int packed) {
    if ((unsigned)kind >= 9 || (unsigned)number >= gSzModel_awIgnore[kind]) return 0;
    const char *format = (const char *)modelFolderNames[kind];
    const char *field = __builtin_strchr(format, '%');
    if (!field || field[1] != '0' || (field[2] != '2' && field[2] != '3') ||
        field[3] != 'd' || field[4]) return 0;
    unsigned prefix = field - format, digits = field[2] - '0', stem = prefix + digits;
    if (2 * stem + 6 > capacity || number >= (digits == 2 ? 100 : 1000)) return 0;
    __builtin_memcpy(path, format, prefix);
    for (unsigned i = stem; i > prefix; number /= 10) path[--i] = '0' + number % 10;
    path[stem] = '/';
    __builtin_memcpy(path + stem + 1, path, stem);
    __builtin_memcpy(path + 2 * stem + 1, packed ? ".pck" : ".rh0", 5);
    return 1;
}

static int load_model_file(int slot, int kind, int number, int packed) {
    if (packed && kind >= 4 && kind <= 6) {
        int id = number == 0x2e1 ? 0x29f : SzDuel_Xax2New(number);
        if ((unsigned)id >= 0x2ab) return 0;
#ifdef DOTR_DREAMCAST_PRACTICE_ACTORS
        if (SzGame_GetMode(1) == 1) {
            int claim = dotr_practice_actor_game_claim(slot, kind, number, id);
            if (claim != -ENOENT) return claim >= 0;
        }
#endif
        return lSzModel_LoadModelPack(slot, "DATA/MONSTER.MRG", 0, 0x100000,
                                      id * 0x100000, 0x100000);
    }
    if (packed && kind == 1) {
        int group = number / 100, index = number % 100;
        if ((unsigned)group >= 2 || (unsigned)index >= 21) return 0;
        int row = (group ? 0x3c : 0x27) + index;
        int start = modelFileOffsets[row], bytes = D_00292A54[row] - start;
        return lSzModel_LoadModelPack(slot, "DATA/MODEL.MRG", 0, bytes, start, bytes);
    }
    char path[64];
    if (!model_file_name(path, sizeof(path), kind, number, packed)) return 0;
    return packed ? lSzModel_LoadModelPack(slot, path, 0, -1, 0, -1)
                  : lSzModel_LoadModel(slot, path);
}
