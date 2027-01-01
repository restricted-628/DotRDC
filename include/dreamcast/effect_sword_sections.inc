/* The 13 recovered sword-tail functions share the same local types and
 * loop. Reuse the right station on the following segment. The two halves
 * are contiguous inside the anchor: their average W is not a sort key
 * for the enclosing list. Leave the actual texture/anchor writers intact. */
{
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
}
