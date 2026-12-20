#include "abbreviated_card.h"
#include <stdio.h>
#include <string.h>
static unsigned bits(float f){unsigned b;memcpy(&b,&f,4);return b;}
int main(void) {
    for(unsigned flip=0;flip<2;++flip)for(unsigned fast=0;fast<2;++fast) {
        abbreviated_card_pose_t start={{-83.5f,6.25f,175.75f},{.09375f,.125f},
            {0,32768,-16384},{123,-456,789}};
        abbreviated_card_pose_t end={{150,0,800},{1,1},
            {0,65536,65536},{-123,456,-789}};
        abbreviated_card_pose_t pose=flip?end:start,target=flip?start:end;
        unsigned remaining=fast?1:20;
        for(unsigned tick=0;tick<(fast?1u:20u);++tick) {
            remaining=abbreviated_card_step(&pose,&target,remaining);
            printf("[%u",remaining);
            for(unsigned i=0;i<3;++i)printf(",%u",bits(pose.position[i]));
            for(unsigned i=0;i<2;++i)printf(",%u",bits(pose.scale[i]));
            for(unsigned i=0;i<3;++i)printf(",%d",pose.rotation[i]);
            for(unsigned i=0;i<3;++i)printf(",%d",pose.look[i]);
            puts("]");
        }
        abbreviated_card_pose_t retired=pose;
        assert(abbreviated_card_step(&pose,&target,0)==0);
        assert(!memcmp(&pose,&retired,sizeof(pose)));
    }
    /* Existing card composition: full face, artwork, and bottom text. */
    for(unsigned i=0;i<=368;++i) {
        abbreviated_card_quad_t face={0,0,256,368,0,0,1,1};
        assert(abbreviated_card_clip(&face,i)==(i!=0));
        if(i)assert(face.h==i&&face.v1==i/368.0f);
        abbreviated_card_quad_t bottom={16,320,224,22,0,0,1,1};
        assert(abbreviated_card_clip(&bottom,i)==(i>320));
        if(i>320)assert(bottom.y+bottom.h<=i&&bottom.v1<=1);
        abbreviated_card_quad_t art={32,64,192,192,0,1,1,0};
        int visible=abbreviated_card_clip(&art,i);assert(visible==(i>64));
        if(visible)assert(art.v0==1&&art.v1>=0&&art.v1<=1&&art.y+art.h<=i);
    }
}
