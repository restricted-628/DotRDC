#include "abbreviated_sequence.h"
#include <stdio.h>
#include <stdlib.h>
static unsigned count;
static void emit(abbreviated_event_t e,void *unused) {
 (void)unused;
 static const char *names[]={"window","load","camera","restore","sound","blur","busy","close","spawn","sleep","fade_board","fade_monster","lp","curse","popup","leader_exp"};
 static const unsigned lengths[]={1,1,4,1,2,1,2,0,4,2,1,1,3,3,4,2};
 printf("%s[\"%s\"",count++?",":"",names[e.kind]);
 const int32_t args[]={e.a,e.b,e.c,e.d};
 for(unsigned i=0;i<lengths[e.kind];++i)printf(",%d",args[i]);
 printf("]");
}
int main(int argc,char **argv) {
 assert(argc==5);abbreviated_sequence_t s;
 abbreviated_sequence_config_t c={.from=1,.to=258,.mode=atoi(argv[1]),.destroy_mask=atoi(argv[2]),.bind_mask=atoi(argv[3]),.damage=atoi(argv[4])};
 printf("{\"events\":[");abbreviated_sequence_begin(&s,c,emit,NULL);puts("],\"result\":1}");
 unsigned a,b,status,ready,loaded,aux;
 while(scanf("%u %u %u %u %u %u",&a,&b,&status,&ready,&loaded,&aux)==6) {
  abbreviated_sequence_input_t in={.impact_alive=a,.return_alive=b,.impact_status=status,.ready=ready,.loaded=loaded,.aux_alive=aux,.window_display=true};
  count=0;printf("{\"events\":[");bool result=abbreviated_sequence_step(&s,&in,emit,NULL);
  printf("],\"result\":%u}\n",result);
 }
 assert(s.done);count=0;assert(!abbreviated_sequence_step(&s,&(abbreviated_sequence_input_t){0},emit,NULL)&&!count);
}
