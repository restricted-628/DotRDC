/* Expand the one numeric field in the game's verified folder table.
 * The directory and its length also serve the loose texture/motion paths. */
static unsigned model_folder(char *path, unsigned capacity, int kind, int number) {
    if ((unsigned)kind >= 9 || (unsigned)number >= gSzModel_awIgnore[kind]) return 0;
    const char *format = (const char *)modelFolderNames[kind];
    const char *field = __builtin_strchr(format, '%');
    if (!field || field[1] != '0' || (field[2] != '2' && field[2] != '3') ||
        field[3] != 'd' || field[4]) return 0;
    unsigned prefix = field - format, digits = field[2] - '0', stem = prefix + digits;
    if (stem + 1 > capacity || number >= (digits == 2 ? 100 : 1000)) return 0;
    __builtin_memcpy(path, format, prefix);
    for (unsigned i = stem; i > prefix; number /= 10) path[--i] = '0' + number % 10;
    path[stem] = '/';
    return stem + 1;
}

static int model_file_name(char *path, unsigned capacity, int kind, int number, int packed) {
    unsigned dir = model_folder(path, capacity, kind, number);
    if (!dir || dir * 2 + 4 > capacity) return 0;
    __builtin_memcpy(path + dir, path, dir - 1);
    __builtin_memcpy(path + 2 * dir - 1, packed ? ".pck" : ".rh0", 5);
    return 1;
}

/* A loose RH0 stores the basename inside the 16 bytes later reused for
 * pointers. Capture it before clearing the row. No EE formatter or packed
 * pointer/index: each callback receives the exact address of its own row. */
static int model_texture_rows(const u32 *body, unsigned bytes) {
    if (!body || ((u32)body & 3) || bytes < 0x54 || body[0] != 0x304852) return 0;
    unsigned at = body[14], size = body[15];
    if (!size) return 1;
    if (at < 0x54 || (at & 3) || at > bytes || size < 16 || size > bytes - at) return 0;
    return body[at / 4] <= (size - 16) / 16;
}

static void queue_model_motions(int slot, int kind, int number, unsigned count) {
    char path[64];
    unsigned dir = model_folder(path, sizeof(path), kind, number);
    if (!dir || 2 * dir + 5 > sizeof(path)) return;
    __builtin_memcpy(path + dir, path, dir - 1);
    __builtin_memcpy(path + 2 * dir, ".nab", 5);
    for (unsigned i = 0; i < count; ++i) {
        path[2 * dir - 1] = 'a' + i;
        lSzModel_LoadMotion(slot, i, (s32)path);
    }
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
