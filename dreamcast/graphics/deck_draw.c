#include "deck_draw.h"
#include <errno.h>
#include <string.h>

extern const uint8_t sideColors[], duelIcons[];

enum { ROW_WIDTH=304, ROW_HEIGHT=54, FIRST_Y=112, STYLE9=0x3b+9*9 };
typedef struct { uint16_t slot, u0, v0, u1, v1; } cell_t;
_Static_assert(sizeof(cell_t)==10, "window cell size");

void dotr_deck_materials(dotr_deck_materials_t *out) {
    pvr_poly_cxt_t c;
    pvr_poly_cxt_col(&c, PVR_LIST_TR_POLY);
    c.gen.culling = PVR_CULLING_NONE;
    c.gen.fog_type = PVR_FOG_DISABLE;
    c.gen.shading = PVR_SHADE_GOURAUD;
    c.depth.write = PVR_DEPTHWRITE_DISABLE;
    c.depth.comparison = PVR_DEPTHCMP_GEQUAL;
    pvr_poly_compile(&out->solid, &c);
    c.blend.src = PVR_BLEND_INVDESTCOLOR;
    c.blend.dst = PVR_BLEND_ZERO;
    pvr_poly_compile(&out->invert, &c);
    c.blend.src = PVR_BLEND_ONE;
    c.blend.dst = PVR_BLEND_ONE;
    pvr_poly_compile(&out->add, &c);
}

static bool valid(const dotr_deck_materials_t *m, const dotr_deck_frame_t *f,
                  const dotr_field_packet_buffer_t *b) {
    return m && f && f->depth <= 0xffffffu && b && b->packets &&
           b->bytes <= b->capacity && !(((uintptr_t)b->packets | b->bytes) & 31u);
}

/* Two mirrored gradients share their middle edge. All selected palette
 * entries use full opacity; their BGR bytes are already display intensities. */
static int gradient(const dotr_deck_materials_t *m, dotr_field_packet_buffer_t *b,
                    uint32_t depth, int x, int y, unsigned color, bool base) {
    const size_t bytes = sizeof(m->solid) + 6*sizeof(pvr_vertex_t);
    if(b->capacity - b->bytes < bytes)
        return -ENOSPC;
    uint8_t *dst = (uint8_t *)b->packets + b->bytes;
    memcpy(dst, &m->solid, sizeof(m->solid));
    pvr_vertex_t *v = (pvr_vertex_t *)(dst + sizeof(m->solid));
    for(unsigned i=0; i<6; ++i) {
        const int edge = i/2, corner = i&1;
        const uint8_t *p = sideColors + 8*color + (edge==1 ? 4 : 0);
        v[i] = (pvr_vertex_t){
            .flags = i==5 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x = x + (base ? edge*320 : corner*ROW_WIDTH),
            .y = y + 16 + (base ? corner*448 : edge*(ROW_HEIGHT/2)),
            .z = (depth+1)*0x1p-24f,
            .argb = 0xff000000u | (p[2]<<16) | (p[1]<<8) | p[0],
        };
    }
    b->bytes += bytes;
    return 0;
}

int dotr_deck_base_append(const dotr_deck_materials_t *m, const dotr_deck_frame_t *f,
                          dotr_field_packet_buffer_t *b) {
    return valid(m,f,b) ? gradient(m,b,f->depth,0,0,2,true) : -EINVAL;
}

int dotr_terrain_bars_append(const dotr_deck_materials_t *m,
                             const dotr_terrain_grid_t *grid, int x, int y,
                             uint32_t depth, dotr_field_packet_buffer_t *b) {
    extern const uint8_t fieldColors[];
    if (!m || !grid || depth > 0xffffffu || !b || !b->packets ||
        b->bytes > b->capacity || (((uintptr_t)b->packets | b->bytes) & 31u))
        return -EINVAL;
    unsigned bars = 0;
    for (unsigned i = 0; i < 10; ++i) {
        if (grid->width[i] > 84) return -ERANGE;
        bars += grid->width[i] != 0;
    }
    if (!bars) return 0;
    size_t bytes = sizeof(m->solid) + bars * 6 * sizeof(pvr_vertex_t);
    if (bytes > b->capacity - b->bytes) return -ENOSPC;
    uint8_t *dst = (uint8_t *)b->packets + b->bytes;
    memcpy(dst, &m->solid, sizeof(m->solid));
    pvr_vertex_t *v = (pvr_vertex_t *)(dst + sizeof(m->solid));
    for (unsigned i = 0; i < 10; ++i) {
        if (!grid->width[i]) continue;
        /* One strip per row. The lower edge isn't always the top colour. */
        for (unsigned j = 0; j < 6; ++j) {
            const uint8_t *p = fieldColors + 12*i + 4*(j/2);
            *v++ = (pvr_vertex_t){
                .flags = j == 5 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
                .x = (float)x + ((j&1) ? grid->width[i] : 0),
                .y = (float)y + 16 + i*16 + (j/2)*8,
                .z = (depth+1)*0x1p-24f,
                .argb = 0xff000000u | (p[2]<<16) | (p[1]<<8) | p[0],
            };
        }
    }
    b->bytes += bytes;
    return 0;
}

static bool visible(int x) {
    return x > -ROW_WIDTH && x < 640;
}

static int row_plate(const dotr_deck_materials_t *m, const dotr_duel_icon_materials_t *windows,
                     const dotr_deck_card_t *card, int x, int y, uint32_t depth,
                     dotr_field_packet_buffer_t *b) {
    dotr_field_packet_buffer_t next = *b;
    if(card->color != -1) {
        if(card->color<6 || card->color>11)
            return -EBADMSG;
        int rc = gradient(m,&next,depth,x,y,card->color,false);
        if(rc)
            return rc;
    }

    /* Style 9 has zero margins, no center image and eight pieces on one
     * window texture. Read potentially unaligned resident data once. */
    cell_t cells[9];
    memcpy(cells, duelIcons + STYLE9*sizeof(cell_t), sizeof(cells));
    const int widths[] = {cells[0].u1-cells[0].u0, 0, cells[2].u1-cells[2].u0};
    const int heights[] = {cells[0].v1-cells[0].v0, 0, cells[6].v1-cells[6].v0};
    unsigned last = 0;
    int top = y;
    for(int j=0; j<3; ++j) {
        const int h = j==1 ? ROW_HEIGHT-heights[0]-heights[2] : heights[j];
        int left = x;
        for(int i=0; i<3; ++i) {
            const int w = i==1 ? ROW_WIDTH-widths[0]-widths[2] : widths[i];
            if(i!=1 || j!=1) {
                const cell_t *cell = &cells[j*3+i];
                const dotr_duel_window_icon_t edge = {
                    .x=left, .y=top, .width=w, .height=h, .slot=cell->slot,
                    .u0=cell->u0*16, .v0=cell->v0*16, .u1=cell->u1*16, .v1=cell->v1*16,
                    .intensity=card->leader ? 128 : 48, .opacity=128, .depth=depth,
                };
                int rc = dotr_duel_window_edge_append(windows,&edge,next.packets,
                                                       next.capacity,&next.bytes,&last);
                if(rc)
                    return rc;
            }
            left += w;
        }
        top += h;
    }
    b->bytes = next.bytes;
    return 0;
}

int dotr_deck_row_begin(const dotr_deck_materials_t *m, const dotr_duel_icon_materials_t *windows,
                        const dotr_deck_frame_t *f, unsigned side, unsigned row,
                        dotr_field_packet_buffer_t *b) {
    if(!valid(m,f,b) || !windows || side>1 || row>=DOTR_DECK_ROWS)
        return -EINVAL;
    const dotr_deck_column_t *col = &f->columns[side];
    if(!col->visible || !visible(col->x))
        return 0;
    return row_plate(m,windows,&col->cards[row],col->x,FIRST_Y+row*ROW_HEIGHT,f->depth,b);
}

int dotr_deck_ghost_row(const dotr_deck_materials_t *m, const dotr_duel_icon_materials_t *windows,
                         const dotr_deck_text_t *text, const dotr_deck_frame_t *f,
                         unsigned index, unsigned tile, dotr_field_packet_buffer_t *b) {
    if(!valid(m,f,b) || !windows || f->ghost_count>DOTR_DECK_GHOSTS || index>=f->ghost_count ||
       tile>=DOTR_DECK_GHOSTS)
        return -EINVAL;
    const dotr_deck_card_t *card=&f->ghosts[index].card;
    if(card->dim || (card->color<6 && !card->empty)) return -EBADMSG;
    dotr_field_packet_buffer_t next=*b;
    int rc=row_plate(m,windows,card,0,0,f->depth,&next);
    if(!rc)
        rc=dotr_deck_content_append(windows,text,card,f->deck,0,0,f->depth,
                                    next.packets,next.capacity,&next.bytes);
    if(rc) return rc;
    /* This writer produces only 32-byte headers and packed vertices.
     * Remove the display inset and place the entire row in its RTT band. */
    uint8_t *data=next.packets;
    for(size_t pos=b->bytes;pos<next.bytes;pos+=32) {
        pvr_vertex_t *v=(pvr_vertex_t *)(data+pos);
        if(v->flags==PVR_CMD_VERTEX || v->flags==PVR_CMD_VERTEX_EOL)
            v->y+=(int)tile*ROW_HEIGHT-16;
    }
    b->bytes=next.bytes;
    return 0;
}

int dotr_deck_row_end(const dotr_deck_materials_t *m, const dotr_deck_frame_t *f,
                      unsigned side, unsigned row, dotr_field_packet_buffer_t *b) {
    if(!valid(m,f,b) || side>1 || row>=DOTR_DECK_ROWS)
        return -EINVAL;
    const dotr_deck_column_t *col = &f->columns[side];
    if(side || !col->visible || !visible(col->x) || !col->cards[row].dim)
        return 0;
    /* Saturated destination minus 64, including the name and counters. */
    typedef struct { pvr_poly_hdr_t header; pvr_vertex_t v[4]; } quad_t;
    if(b->capacity-b->bytes < 3*sizeof(quad_t))
        return -ENOSPC;
    quad_t *q = (quad_t *)((uint8_t *)b->packets+b->bytes);
    q[0].header = m->invert;
    for(unsigned i=0; i<4; ++i)
        q[0].v[i] = (pvr_vertex_t){
            .flags=i==3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x=col->x+((i&1) ? ROW_WIDTH : 0),
            .y=FIRST_Y+16+(row+(i>>1))*ROW_HEIGHT, .z=(f->depth+1)*0x1p-24f,
            .argb=0xffffffffu,
        };
    q[2] = q[0];
    q[1] = q[0];
    q[1].header = m->add;
    for(unsigned i=0; i<4; ++i)
        q[1].v[i].argb = 0xff404040u;
    b->bytes += 3*sizeof(quad_t);
    return 0;
}

int dotr_deck_row_append(const dotr_deck_materials_t *m, const dotr_duel_icon_materials_t *windows,
                         const dotr_deck_text_t *text, const dotr_deck_frame_t *f,
                         unsigned side, unsigned row, dotr_field_packet_buffer_t *b) {
    if(!b)
        return -EINVAL;
    dotr_field_packet_buffer_t next = *b;
    int rc = dotr_deck_row_begin(m,windows,f,side,row,&next);
    if(rc || next.bytes==b->bytes)
        return rc;
    const dotr_deck_column_t *col = &f->columns[side];
    rc = dotr_deck_content_append(windows,text,&col->cards[row],f->deck,col->x,
                                  FIRST_Y+row*ROW_HEIGHT,f->depth,next.packets,
                                  next.capacity,&next.bytes);
    if(!rc)
        rc = dotr_deck_row_end(m,f,side,row,&next);
    if(!rc)
        b->bytes = next.bytes;
    return rc;
}
