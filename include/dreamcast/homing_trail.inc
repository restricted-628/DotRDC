/* xy and w are valid only at the set bits. The four ribbons around
 * each centreline segment are consecutive members of the same group. */
dotr_practice_homing_trail_group(1);
for(int j=0;j+1<n4;++j) {
    if(((unsigned)mask>>j & 3u)!=3u) continue;
    for(int side=0;side<4;++side) {
        dotr_homing_quad_t q={.r=t->r,.g=t->g,.b=t->b};
        int clipped=0;
        for(int end=0;end<2;++end) {
            int i=j+end;
            dotr_billboard_corner_t center={xy[i].x,xy[i].y,xy[i].z,dep[i]};
            dotr_billboard_corner_t outer=center;
            float d=side&1 ? -w[i] : w[i];
            if(side<2) outer.y=(uint16_t)(int32_t)((float)center.y+d);
            else outer.x=(uint16_t)(int32_t)((float)center.x+d);
            if(!func_00101600(&outer)) { clipped=1; break; }
            q.point[end]=outer;
            q.point[end+2]=center;
            q.alpha[end+2]=j ? fade*(28-i) : 0;
        }
        if(!clipped) dotr_practice_homing_quad(DOTR_HOMING_TRAIL,0,&q);
    }
}
dotr_practice_homing_trail_group(0);
