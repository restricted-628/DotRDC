/* Temporary field mapping for members whose final submitter is still legacy.
 * Only accepted corners may replace XY/Z/W; the upper flag byte is not ours. */
for(unsigned corner=0;corner<4;++corner) {
    if(!(accepted & (1u<<corner))) continue;
    pkt.v[corner].x=projected[corner].x;
    pkt.v[corner].y=projected[corner].y;
    pkt.v[corner].z=projected[corner].depth;
    depth[corner]=projected[corner].w;
}
