/* The 13 recovered sword-tail functions share the same local types and
 * loop. Reuse the right station on the following segment. The two halves
 * are contiguous inside the anchor: their average W is not a sort key
 * for the enclosing list. Leave the actual texture/anchor writers intact. */
{
#ifdef DOTR_BATTLE_NATIVE_SCENE
    dotr_mesh_span_t stations[2];
    dotr_mesh_surface(&pkt,(unsigned)o->texture,0);
    pkt.v[2].a=pkt.v[3].a=0;
    for(i=0;i<n;++i) {
        _Alignas(16) Vec4f points[3];
        func_001036E0(&o->p1[i],&o->p2[i],points);
        points[1]=o->p1[i];
        points[2]=o->p2[i];
        if(i) {
            pkt.v[0].a=i==1 ? 0 : o->col.a-(u8)((i-1)*step);
            pkt.v[1].a=i==n-1 ? 0 : o->col.a-(step+(u8)((i-1)*step));
        }
        dotr_b_mesh_sword(&stations[i&1],i ? &stations[(i-1)&1] : NULL,
                          points,cam->m,&pkt);
    }
    o->flags&=0xff0fffff;
#else
    dotr_sword_station_t stations[2];
    for(i=0;i<n-1;++i) {
        dotr_sword_station_t *left=&stations[i&1], *right=&stations[(i+1)&1];
        if(i==0) dotr_sword_station(left,o->p1,o->p2,cam->m);
        dotr_sword_station(right,&o->p1[i+1],&o->p2[i+1],cam->m);
        pkt.v[0].a=i ? o->col.a-(u8)(i*step) : 0;
        pkt.v[1].a=i==n-2 ? 0 : o->col.a-(step+(u8)(i*step));
        pkt.v[2].a=pkt.v[3].a=0;
        for(unsigned side=1;side<=2;++side) {
            o->flags|=dotr_sword_store(&left->p[0],&pkt.v[0].xyz,&d[0],0x100000);
            o->flags|=dotr_sword_store(&right->p[0],&pkt.v[1].xyz,&d[1],0x200000);
            o->flags|=dotr_sword_store(&left->p[side],&pkt.v[2].xyz,&d[2],0x400000);
            o->flags|=dotr_sword_store(&right->p[side],&pkt.v[3].xyz,&d[3],0x800000);
            if((o->flags & 0xf00000)==0xf00000) {
                func_00208700(&pkt,o->texture,0);
                func_002075F0(&pkt,0,(u32)((d[3]+(d[2]+(d[0]+d[1])))/4.0f));
            }
            o->flags&=0xff0fffff;
        }
    }
#endif
}
