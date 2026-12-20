/* Host asset tool: use the fork's checked lighting implementation offline. */
#include <dc/pvr_lighting.h>
#include <assert.h>
#include <stdio.h>
#include <math.h>
int main(void) {
    float direction[3];assert(fread(direction,sizeof(float),3,stdin)==3);
    float row[10];
    for(;;) {
        size_t count=fread(row,1,sizeof(row),stdin);
        if(!count)break;
        assert(count==sizeof(row));
        pvr_light_t light={.kind=PVR_LIGHT_DIRECTIONAL,
            .source.direction={.x=direction[0],.y=direction[1],.z=direction[2]},
            .color={.x=row[6],.y=row[7],.z=row[8]},.intensity=1.f};
        pvr_lighting_context_t context={.ambient={row[3],row[4],row[5]},.lights=&light,.light_count=1};
        pvr_lighting_prepared_t prepared;pvr_light_t storage;
        assert(pvr_lighting_prepare(&prepared,&storage,1,&context)==0);
        pvr_lighting_sample_t sample={.normal={.x=row[0],.y=row[1],.z=row[2]},.color={1,1,1,row[9]}};
        pvr_lighting_stream_t stream={.samples=&sample,.sample_count=1,.stride=sizeof(sample)};
        pvr_lighting_result_t result;uint32_t color;
        assert(pvr_lighting_apply_prepared(&color,1,&stream,&prepared,&result)==0&&result.shaded_samples==1);
        assert(fwrite(&color,sizeof(color),1,stdout)==1);
    }
    assert(feof(stdin)&&!ferror(stdin));return 0;
}
