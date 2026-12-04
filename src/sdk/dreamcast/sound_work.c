/* SD_Init takes a single contiguous area. Keep even the legacy LPCM and
 * ambience scratch ranges valid: the highest transfer starts at buffer +
 * 0x181800 and covers 0x20000 bytes. No sound-RAM address aliases this. */
_Alignas(32) unsigned char dotr_sd_work[0x2a80 + 0x181800 + 0x20000];
