#ifndef DOTR_FUSION_MOTION_H
#define DOTR_FUSION_MOTION_H

#include "dotrdc_math.h"

enum {
    FUSION_FIELD_APPROACH = 20,
    FUSION_HAND_REVEAL = 15,
    FUSION_ORBIT_START = 18,
    FUSION_FLASH = 80,
    FUSION_HAND_END = 103,
    FUSION_FIELD_RETURN = 123,
    FUSION_FIELD_END = 143,
    FUSION_HAND_CENTER_TICKS = 10,
    FUSION_HAND_DEPLOY_TICKS = 30,
    FUSION_REJECTED_CONTACT = 14,
    FUSION_REJECTED_END = 28,
    FUSION_REJECTED_FIELD_END = 68,
    FUSION_EQUIP_APPLIED = 22,
    FUSION_EQUIP_EFFECT = 16,
    FUSION_EQUIP_END = 43,
    FUSION_EQUIP_FIELD_END = 83
};

typedef struct { float x, y; } fusion_screen_point_t;

enum {
    EQUIP_POWER=536, EQUIP_FORCE=537, EQUIP_SPECIAL=540,
    EQUIP_REVEAL=541, EQUIP_CLEAR=542
};

static inline unsigned fusion_equipment_effect(unsigned kind,unsigned score) {
    if(kind==0&&!score)return EQUIP_FORCE;
    if(kind==1&&score==5)return EQUIP_SPECIAL;
    if(kind==3)return EQUIP_REVEAL;
    if(kind==2)return EQUIP_CLEAR;
    return EQUIP_POWER;
}

/* SzDuel_Act 0x45 and lSzDuel_InitHandCombo. Positions are offsets
 * from the 640x448 reference viewport centre. */
static inline fusion_screen_point_t fusion_hand_target(unsigned slot,unsigned order,bool field) {
    if(!order)return (fusion_screen_point_t){(int)slot*125-250,448};
    return (fusion_screen_point_t){order==1&&!field?-125:125+16*((int)order-(field?1:2)),-8};
}

/* C600 initializes the two hand poses at (+/-125, -8). After a
 * six-update hold, they move toward the orbit centered at (-125, -8).
 * The angular delta starts at 0x100 and caps at 0x1000. */
static inline fusion_screen_point_t fusion_screen_point(unsigned tick, unsigned card) {
    if(tick<FUSION_ORBIT_START) {
        unsigned slide=tick>6?tick-6:0;
        if(slide>10)slide=10;
        return (fusion_screen_point_t){card?125.0f-15.0f*slide:-125.0f-10.0f*slide,-8};
    }
    unsigned step=tick-FUSION_ORBIT_START;
    if(step>66)step=66;
    unsigned accel=step<15?step:15;
    unsigned angle=accel*(accel+1)/2*256+(step-accel)*4096;
    shz_sincos_t orbit=shz_sincosu16((uint16_t)-angle);
    float radius=100-1.5f*step, direction=card?-1.0f:1.0f;
    return (fusion_screen_point_t){
        shz_fmaf(-direction*radius,orbit.sin,-125),
        shz_fmaf(-direction*radius,orbit.cos,-8)
    };
}

static inline unsigned fusion_flash_alpha(unsigned hand_tick) {
    if(hand_tick<FUSION_FLASH)return 0;
    unsigned fade=(hand_tick-FUSION_FLASH)*16;
    return fade<255?255-fade:0;
}

/* C538 shifts the second card into the first; the rejected card spins
 * off the upper-left edge while the survivor keeps the left anchor. */
static inline fusion_screen_point_t fusion_rejected_point(unsigned tick,unsigned card) {
    if(card) {
        unsigned slide=tick>8?tick-8:0;
        if(slide>6)slide=6;
        return (fusion_screen_point_t){125-250*(slide/6.0f),-8};
    }
    unsigned flight=tick>12?tick-12:0;
    if(flight>10)flight=10;
    return (fusion_screen_point_t){-125-225*(flight/10.0f),-8-342*(flight/10.0f)};
}

static inline unsigned fusion_equip_alpha(unsigned tick) {
    unsigned fade=tick>FUSION_EQUIP_APPLIED+1?(tick-FUSION_EQUIP_APPLIED-1)*16:0;
    return fade<128?128-fade:0;
}

#endif
